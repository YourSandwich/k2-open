/* cfs0 app: SPI by pin writes, in each of its four modes: the bus of the measuring wheel's encoder. */
#include "app_l3up.h"

enum { LINE_CLOCK, LINE_OUT, LINE_IN };

#define PIN_AS_OUTPUT 1
#define PIN_AS_INPUT 0
#define IDLE_BYTE 0xff

/* Bit 0 of a mode is the clock's phase, bit 1 the level it idles at; any other mode counts as 3. */
void soft_spi_init(struct soft_spi *spi, const struct soft_spi_pins *pins, int mode)
{
    spi->pins = pins;
    spi->mode = mode == 0 ? 0 : mode == 1 ? 1 : mode == 2 ? 2 : 3;
    spi->pins->direction(LINE_CLOCK, PIN_AS_OUTPUT);
    spi->pins->direction(LINE_OUT, PIN_AS_OUTPUT);
    spi->pins->direction(LINE_IN, PIN_AS_INPUT);
    spi->pins->write(LINE_CLOCK, spi->mode >> 1 & 1);
}

static uint8_t bit_read(const struct soft_spi *spi, uint8_t byte)
{
    uint8_t shifted = (uint8_t)(byte << 1);

    return spi->pins->read(LINE_IN) | shifted;
}

static uint8_t byte_exchange(const struct soft_spi *spi, uint8_t byte)
{
    uint8_t i;

    switch (spi->mode) {
    case 0:
        for (i = 0; i < 8; i++) {
            spi->pins->write(LINE_OUT, byte >> 7);
            spi->pins->write(LINE_CLOCK, 1);
            byte = bit_read(spi, byte);
            spi->pins->write(LINE_CLOCK, 0);
        }
        break;
    case 1:
        for (i = 0; i < 8; i++) {
            spi->pins->write(LINE_CLOCK, 1);
            spi->pins->write(LINE_OUT, byte >> 7);
            spi->pins->write(LINE_CLOCK, 0);
            byte = bit_read(spi, byte);
        }
        break;
    case 2:
        for (i = 0; i < 8; i++) {
            spi->pins->write(LINE_OUT, byte >> 7);
            spi->pins->write(LINE_CLOCK, 0);
            byte = bit_read(spi, byte);
            spi->pins->write(LINE_CLOCK, 1);
        }
        break;
    case 3:
        for (i = 0; i < 8; i++) {
            spi->pins->write(LINE_CLOCK, 0);
            spi->pins->write(LINE_OUT, byte >> 7);
            spi->pins->write(LINE_CLOCK, 1);
            byte = bit_read(spi, byte);
        }
        break;
    }
    return byte;
}

/* out or in may be NULL: 0xff goes out then, or what comes in is dropped. */
void soft_spi_transfer(const struct soft_spi *spi, const uint8_t *out, uint8_t *in, uint32_t len)
{
    for (uint32_t i = 0; i < len; i++) {
        uint8_t byte = byte_exchange(spi, out ? out[i] : IDLE_BYTE);
        if (in)
            in[i] = byte;
    }
}
