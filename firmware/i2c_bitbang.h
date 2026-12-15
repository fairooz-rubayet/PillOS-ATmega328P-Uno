/*
 * PillOS bit-banged I2C (PB6 = SCL, PB7 = SDA)
 *
 * Software I2C on purpose: the STM32F1 hardware I2C peripheral has
 * notorious errata, and bit-banging 2 pins is bulletproof and portable
 * to any GPIOs. Speed is roughly 50-100 kHz - plenty for an OLED.
 * Configure pins differently? Edit i2c_bitbang.c (one place).
 */
#ifndef PILLOS_I2C_BITBANG_H
#define PILLOS_I2C_BITBANG_H

#include <stdint.h>

/* Configure PB6/PB7 as open-drain outputs and idle the bus high. */
void i2c_init(void);

/* Send start condition, write addr byte (already shifted, bit0 = R/W).
 * Returns 1 if the slave ACKed, 0 on NACK/timeout. */
int i2c_write_byte(uint8_t byte);

/* Full transaction helper: start, addr byte, data bytes, stop.
 * Returns 1 if every byte was ACKed. */
int i2c_write(const uint8_t *data, uint32_t len);

void i2c_start(void);
void i2c_stop(void);

#endif /* PILLOS_I2C_BITBANG_H */
