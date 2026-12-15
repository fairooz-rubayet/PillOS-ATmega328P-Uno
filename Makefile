# PillOS for ATmega328P (Arduino Uno) - Makefile
#   make        build build/PillOS.elf/.hex
#   make flash  flash via ICSP (USBasp default; edit PROGRAMMER)
# No make? Use `python tools/build.py` (same result, finds avr-gcc).

TARGET    := PillOS
BUILD_DIR := build
FIRMWARE  := firmware
PROGRAMMER ?= usbasp

CC      := avr-gcc
OBJCOPY := avr-objcopy
SIZE    := avr-size

MCU_FLAGS := -mmcu=atmega328p -DF_CPU=16000000UL

CFLAGS := $(MCU_FLAGS) -std=c11 -O2 -g3 -Wall -Wextra \
          -ffunction-sections -fdata-sections -I$(FIRMWARE)

LDFLAGS := $(MCU_FLAGS) -Wl,--gc-sections \
           -Wl,-Map=$(BUILD_DIR)/$(TARGET).map

SRCS := $(wildcard $(FIRMWARE)/*.c)
OBJS := $(patsubst $(FIRMWARE)/%.c,$(BUILD_DIR)/%.o,$(SRCS))

ELF := $(BUILD_DIR)/$(TARGET).elf
HEX := $(BUILD_DIR)/$(TARGET).hex

all: $(ELF) $(HEX)
	@$(SIZE) $(ELF)

$(BUILD_DIR)/%.o: $(FIRMWARE)/%.c | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(ELF): $(OBJS)
	$(CC) $(OBJS) $(LDFLAGS) -o $@

$(HEX): $(ELF)
	$(OBJCOPY) -O ihex -R .eeprom $< $@

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

# ICSP flashing at address 0x0 (erases Optiboot if present - see README).
flash: $(HEX)
	avrdude -c $(PROGRAMMER) -p m328p -U flash:w:$(HEX):i

clean:
	rm -rf $(BUILD_DIR)

.PHONY: all clean flash
