#ifndef I2C_H
#define I2C_H

#include <stdint.h>
#include <stddef.h>

typedef enum { I2C_1 = 0, I2C_2, I2C_COUNT } i2c_id_t;

typedef enum {
    I2C_OK = 0,
    I2C_ERR_PARAM,
    I2C_ERR_BUSY,
    I2C_ERR_NACK,
    I2C_ERR_TIMEOUT
} i2c_status_t;

/* Pure timing maths, exposed for host tests: computes CR2.FREQ, CCR, and TRISE
 * for standard mode (<= 100 kHz) and fast mode (<= 400 kHz, 2:1 duty). */
i2c_status_t i2c_calc_timing(uint32_t pclk1_hz, uint32_t speed_hz,
                             uint16_t *freq_mhz, uint16_t *ccr, uint16_t *trise);

/* Initializes I2C1 or I2C2 (APB1, e.g. 36 MHz) in 7-bit addressing master mode. */
i2c_status_t i2c_init(i2c_id_t id, uint32_t pclk1_hz, uint32_t speed_hz);

/* Polled master write / read with bounded waits and NACK (AF) detection. */
i2c_status_t i2c_write(i2c_id_t id, uint8_t addr7, const uint8_t *data, size_t len);
i2c_status_t i2c_read(i2c_id_t id, uint8_t addr7, uint8_t *data, size_t len);

#endif
