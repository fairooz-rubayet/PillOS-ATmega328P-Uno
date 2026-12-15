/*
 * PillOS bit-banged I2C (ATmega328P) - PC5 = SCL, PC4 = SDA
 * (Arduino Uno A5/A4, the standard Wire pins.)
 *
 * AVR GPIO has no open-drain mode, so drive low = output enabled with
 * PORT bit 0; release = input direction with the internal pull-up
 * enabled (PORT bit 1 while input). ACK reads back through PINC.
 * Change pins here if your OLED is wired elsewhere.
 */
#include "i2c_bitbang.h"

#include <avr/io.h>

#define SCL_BIT PC5
#define SDA_BIT PC4

static void scl_low(void)
{
    PORTC &= ~(1u << SCL_BIT);
    DDRC |= (1u << SCL_BIT);
}
static void scl_high(void) { DDRC &= ~(1u << SCL_BIT); }
static void sda_low(void)
{
    PORTC &= ~(1u << SDA_BIT);
    DDRC |= (1u << SDA_BIT);
}
static void sda_high(void) { DDRC &= ~(1u << SDA_BIT); }

static void i2c_delay(void)
{
    volatile uint16_t n = 8u;
    while (n > 0u) {
        n--;
    }
}

void i2c_init(void)
{
    /* Pull-ups on (PORT bit set while DDR=0), lines released. */
    PORTC |= (1u << SCL_BIT) | (1u << SDA_BIT);
    DDRC &= ~((1u << SCL_BIT) | (1u << SDA_BIT));
    i2c_delay();
}

void i2c_start(void)
{
    sda_high();
    scl_high();
    i2c_delay();
    sda_low();
    i2c_delay();
    scl_low();
}

void i2c_stop(void)
{
    sda_low();
    scl_high();
    i2c_delay();
    sda_high();
    i2c_delay();
}

/* Clock out one byte MSB-first, then read the ACK bit. 1 = ACKed. */
int i2c_write_byte(uint8_t byte)
{
    for (int i = 7; i >= 0; i--) {
        if ((byte & (uint8_t)(1u << (uint32_t)i)) != 0u) {
            sda_high();
        } else {
            sda_low();
        }
        i2c_delay();
        scl_high();
        i2c_delay();
        scl_low();
    }
    sda_high();
    i2c_delay();
    scl_high();
    i2c_delay();
    int ack = ((PINC & (1u << SDA_BIT)) == 0u) ? 1 : 0;
    scl_low();
    return ack;
}

int i2c_write(const uint8_t *data, uint32_t len)
{
    i2c_start();
    int ok = 1;
    for (uint32_t i = 0; i < len; i++) {
        if (!i2c_write_byte(data[i])) {
            ok = 0;
            break;
        }
    }
    i2c_stop();
    return ok;
}
