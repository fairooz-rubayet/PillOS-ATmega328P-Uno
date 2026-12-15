<#
.SYNOPSIS
    Flash PillOS to an ATmega328P (Arduino Uno) over ICSP.

.DESCRIPTION
    PillOS links at flash 0x0, so it is flashed with a hardware
    programmer (USBasp clone, Arduino-as-ISP, Atmel-ICE...) via avrdude.
    This ERASES the Uno's Optiboot bootloader (recoverable later with
    "Burn Bootloader" in the Arduino IDE). Fuses are left untouched:
    factory Uno fuses (ext crystal 16 MHz, BOD 2.7 V) are what PillOS
    expects. If avrdude is absent, exact manual steps are printed.

.EXAMPLE
    .\tools\flash.ps1
    .\tools\flash.ps1 -Programmer arduino -Port COM5
#>
param(
    [string]$Programmer = "usbasp",
    [string]$Port = ""
)

$ErrorActionPreference = "Stop"
$root = Split-Path $PSScriptRoot -Parent
$hex  = Join-Path $root "build\PillOS.hex"

if (-not (Test-Path $hex)) {
    Write-Host "[flash] build/PillOS.hex not found - building first..."
    python (Join-Path $root "tools\build.py")
    if ($LASTEXITCODE -ne 0) { exit 1 }
}

$avrdude = Get-Command avrdude -ErrorAction SilentlyContinue
if (-not $avrdude) {
    # winget ZakKemble.avr-gcc bundles avrdude next to avr-gcc
    $cand = Get-ChildItem "$env:LOCALAPPDATA\Microsoft\WinGet\Packages\ZakKemble.avr-gcc*\*\bin\avrdude.exe" -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($cand) { $avrdude = $cand }
}
if ($avrdude) {
    $exe = if ($avrdude.Source) { $avrdude.Source } else { $avrdude.FullName }
    Write-Host "[flash] avrdude via ICSP ($Programmer): $hex"
    $args = @("-c", $Programmer, "-p", "m328p")
    if ($Port) { $args += @("-P", $Port) }
    $args += @("-U", "flash:w:$hex`:i")
    & $exe @args
    if ($LASTEXITCODE -eq 0) {
        Write-Host "[flash] done. Serial console: D1 (TX) / D0 (RX) come from the Uno USB chip at 115200 8N1."
        exit 0
    }
    exit 1
}

Write-Host @"
[flash] avrdude not found. Install it (winget install ZakKemble.avr-gcc
bundles avrdude, or: winget install AVRDudes.AVRDUDE), wire your
programmer to the ICSP header (SCK/MISO/MOSI/RESET/5V/GND), then:

  avrdude -c usbasp -p m328p -U flash:w:build/PillOS.hex:i

Note: ICSP flashing at 0x0 erases the Optiboot bootloader. Restore it
anytime via Arduino IDE > Tools > Burn Bootloader with a programmer.
"@
exit 1
