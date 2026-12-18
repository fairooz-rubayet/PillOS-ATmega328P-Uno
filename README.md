# PillOS for ATmega328P (Arduino Uno)

![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)
![Platform: ATmega328P](https://img.shields.io/badge/Platform-ATmega328P%20(Uno)-blue.svg)
![Language: C11](https://img.shields.io/badge/Language-C11-orange.svg)
![Kernel: preemptive round-robin](https://img.shields.io/badge/Kernel-preemptive%20round--robin-green.svg)

**PillOS on the ATmega328P — the Arduino Uno's 8-bit AVR.**
No PendSV here: a Timer0 compare tick drives a naked-ISR context switch
(r0–r31 + SREG) between tasks, with the same round-robin policy, shell,
and commands as the ARM ports. 2 KiB of RAM total, and it fits — barely,
honestly, and on purpose. One port in the
[PillOS family](https://github.com/fairooz-rubayet/PillOS). See
[`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md).

```
[boot] PillOS 1.0.0 starting
[boot] core clock: 16 MHz
[boot] UART1 console ready (115200 baud, 8N1)
[boot] kernel ready (1 ms tick, 10 ms time slice)
[boot] shell task created
[boot] led task created (PB5 LED, blinking)
[boot] 3 tasks ready - starting scheduler

   ____  _ _ _    ___  ____   ___
  |  _ \ (_) | |  / _ \/ ___| / _ \
  | |_) | | | | | | | \___ \| | | |
  |  __/ | | | |_| |_| |___) | |_| |
  |_|    |_|_|_|  \___/|____/ \___/

PillOS 1.0.0 - tiny OS for ATmega328P (Arduino Uno) (AVR 8-bit @ 16 MHz)
Type 'help' for commands.

pill>
```

## Features

- **Preemptive round-robin kernel for AVR**: Timer0 CTC 1 ms tick,
  naked-ISR switch saving all registers + SREG on each task's stack,
  blocking delays (yield forces an immediate tick via TIFR0), idle
  `sleep`. Same `kernel.h` API and policy as the Cortex-M ports.
- **Interactive shell** over the Uno's USB serial (115200 8N1): Tab
  completion, arrow history, backspace; `help about version info tasks
  mem uptime led echo calc clear reboot`.
- **Heartbeat LED** on PB5/D13 (`led on|off|blink`).
- **Fits 2 KiB RAM by design**: format strings in flash (`printf_P`),
  640 B static stack pool with paint-based high-water marks, 2-entry
  shell history, 64 B RX ring. 90% static RAM — see `tasks`/`mem`.
- **Host-tested portable modules** (calc + ring buffer): 52 checks.

### Size (measured reference build)

| Region | Used | Total | |
|---|---|---|---|
| Program flash | 13,626 B | 32 KiB | 42% |
| SRAM (static) | 1,853 B | 2 KiB | 90% |

## Hardware & wiring

| Part | Notes |
|---|---|
| Arduino Uno (ATmega328P @ 16 MHz) | factory fuses assumed (ext. crystal) |
| ICSP programmer | USBasp clone / Arduino-as-ISP / Atmel-ICE (flashing) |
| SSD1306 OLED (optional, off by default) | PC5/PC4 — see RAM note below |

**Console:** no wiring needed — open the Arduino Serial Monitor (or any
terminal) on the Uno's USB port at **115200 8N1**. The ATmega16U2 bridge
talks to USART0 (PD0/PD1) exactly like Arduino sketches.

**LED:** onboard D13 (PB5) blinks out of the box.

**OLED (optional, OFF by default):** the SSD1306 framebuffer is 1 KiB —
half the chip's RAM. It is compiled out by default
(`CONFIG_OLED_ENABLED 0`). To experiment: enable it and shrink
`CONFIG_STACK_POOL_WORDS`/history until the link fits; it's tight.

## Flashing (read this part)

PillOS links at flash `0x0`, so it is flashed over **ICSP** with a
hardware programmer — this **erases the Optiboot bootloader**:

```sh
avrdude -c usbasp -p m328p -U flash:w:build/PillOS.hex:i
# or: powershell .\tools\flash.ps1
```

Restore Optiboot anytime via Arduino IDE → Tools → **Burn Bootloader**
(with a programmer attached). Fuses are never touched by PillOS tooling:
factory Uno fuses (16 MHz crystal, BOD 2.7 V) are what it expects.

## Quick start

1. Toolchain: `winget install ZakKemble.avr-gcc` (Windows; bundles
   avr-gcc + avrdude) or `apt install gcc-avr avr-libc avrdude` (Linux).
   Or grab `PillOS.hex` from the [latest GitHub Release](../../releases).
2. Build: `python tools/build.py` | `make` |
   `cmake -S . -B build && cmake --build build` → `build/PillOS.hex`.
3. Flash over ICSP: `powershell .\tools\flash.ps1` (see above).
4. Open Serial Monitor at **115200 8N1**, reset, type `help`.

Try: `calc (2+3)*4-10/3`, `led blink 200`, `tasks`, `info`, `mem`.

## Configuration

All tunables in [`firmware/config.h`](firmware/config.h) — RAM-sized for
2 KiB: pool 160 words (640 B), shell stack 80 words (320 B) in `main.c`,
history 2, RX ring 64 B, OLED off. UART pins are the fixed PD0/PD1;
LED is PB5 in `board.c`; I2C bit-bang pins PC5/PC4 in `i2c_bitbang.c`.

## Project structure

```
firmware/
├── config.h            tunables (RAM-budgeted) + chip identity
├── main.c              boot: LED/sleep → USART → tasks → scheduler
├── kernel.h            shared kernel API (same across all ports)
├── kernel.c            AVR scheduling policy + painted stack pool
├── port.c/.h           Timer0 tick + naked-ISR context switch
├── board.c/.h          PB5 LED, sleep enable, soft reset (jmp 0)
├── uart.c/.h           USART0 (U2X 115200), RX ring, fdev stdout
├── shell.c/.h          interactive shell + commands (printf_P)
├── calc.c/.h ringbuf.h portable, host-tested modules
├── apps.c/.h           LED task (+ OLED task stub when compiled out)
├── oled.c/.h           SSD1306 driver + 3×5 font (off by default)
├── i2c_bitbang.c/.h    software I2C on PC5/PC4 (direction OD)
└── (no startup/linker files: avr-libc crt1 + default ld script)
tests/host_test.c       PC tests (52 checks)
docs/ARCHITECTURE.md    how it works + how to extend
```

## Limitations (honest list)

- **2 KiB RAM is genuinely tight** (90% static). Bigger user tasks mean
  smaller everything-else; the linker will tell you when you cross it.
- OLED dashboard compiled out by default (1 KiB framebuffer).
- Yield/delay switch on the next tick boundary via forced TIFR0 match
  (sub-ms, effectively immediate, but it is still an ISR-mediated switch).
- ICSP-only flashing at 0x0 (Optiboot replaced; restorable as above).
- Tasks that return park forever (static kernel simplification).
  Details in [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md).

## Testing

```sh
gcc -std=c11 -Wall -Wextra -I firmware tests/host_test.c firmware/calc.c -o host_test
./host_test
```

## License

MIT — see [LICENSE](LICENSE).
