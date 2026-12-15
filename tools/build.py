#!/usr/bin/env python3
"""Build PillOS for ATmega328P (Arduino Uno) without make.

Finds avr-gcc on PATH or in the usual winget install location
(ZakKemble.avr-gcc), compiles firmware/, and writes
build/PillOS.{elf,hex}. Usage: python tools/build.py [--clean] [--werror]
"""
import argparse
import glob
import os
import shutil
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FIRMWARE = os.path.join(ROOT, "firmware")
BUILD = os.path.join(ROOT, "build")
TARGET = "PillOS"
MCU_FLAGS = ["-mmcu=atmega328p", "-DF_CPU=16000000UL"]


def find_toolchain():
    if shutil.which("avr-gcc"):
        return ""
    patterns = [
        os.path.expanduser(r"~\AppData\Local\Microsoft\WinGet\Packages\ZakKemble.avr-gcc*\*\bin"),
        os.path.expanduser(r"~\AppData\Local\Microsoft\WinGet\Links"),
        r"C:\Program Files (x86)\avr-gcc*\bin",
        r"C:\Program Files\avr-gcc*\bin",
    ]
    for pat in patterns:
        for bin_dir in sorted(glob.glob(pat), reverse=True):
            if os.path.exists(os.path.join(bin_dir, "avr-gcc.exe")) or \
               os.path.exists(os.path.join(bin_dir, "avr-gcc")):
                print(f"[build] toolchain in {bin_dir}")
                return os.path.join(bin_dir, "avr-")
    return None


def run(cmd):
    print("[build] " + " ".join(str(c) for c in cmd))
    result = subprocess.run([str(c) for c in cmd])
    if result.returncode != 0:
        sys.exit(result.returncode)


def main():
    parser = argparse.ArgumentParser(description="Build PillOS for ATmega328P")
    parser.add_argument("--clean", action="store_true")
    parser.add_argument("--werror", action="store_true")
    args = parser.parse_args()

    if args.clean and os.path.isdir(BUILD):
        shutil.rmtree(BUILD)
    os.makedirs(BUILD, exist_ok=True)

    prefix = find_toolchain()
    if prefix is None:
        print("error: avr-gcc not found.\n"
              "Windows: winget install ZakKemble.avr-gcc\n"
              "Linux: sudo apt install gcc-avr avr-libc",
              file=sys.stderr)
        sys.exit(1)

    cc = prefix + "gcc"
    objcopy = prefix + "objcopy"
    size = prefix + "size"

    cflags = [cc] + MCU_FLAGS + [
        "-std=c11", "-O2", "-g3", "-Wall", "-Wextra",
        "-ffunction-sections", "-fdata-sections",
        "-I", FIRMWARE,
    ]
    if args.werror:
        cflags.append("-Werror")

    objects = []
    for src in sorted(glob.glob(os.path.join(FIRMWARE, "*.c"))):
        obj = os.path.join(BUILD, os.path.splitext(os.path.basename(src))[0] + ".o")
        objects.append(obj)
        run(cflags + ["-c", src, "-o", obj])

    elf = os.path.join(BUILD, TARGET + ".elf")
    run([cc] + objects + MCU_FLAGS + [
        "-Wl,--gc-sections",
        "-Wl,--print-memory-usage",
        "-Wl,-Map," + os.path.join(BUILD, TARGET + ".map"),
        "-o", elf,
    ])
    run([objcopy, "-O", "ihex", "-R", ".eeprom", elf,
         os.path.join(BUILD, TARGET + ".hex")])
    print()
    run([size, elf])
    print(f"\n[build] done: {elf}")


if __name__ == "__main__":
    main()
