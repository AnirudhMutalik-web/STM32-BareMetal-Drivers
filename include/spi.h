#ifndef SPI_H
#define SPI_H

#include <stdint.h>
#include <stddef.h>

typedef enum { SPI_1 = 0, SPI_2, SPI_COUNT } spi_id_t;

typedef enum {
    SPI_MODE_0 = 0,   /* CPOL=0, CPHA=0 */
    SPI_MODE_1,       /* CPOL=0, CPHA=1 */
    SPI_MODE_2,       /* CPOL=1, CPHA=0 */
    SPI_MODE_3        /* CPOL=1, CPHA=1 */
} spi_mode_t;

typedef enum {
    SPI_DIV_2 = 0,
    SPI_DIV_4,
    SPI_DIV_8,
    SPI_DIV_16,
    SPI_DIV_32,
    SPI_DIV_64,
    SPI_DIV_128,
    SPI_DIV_256
} spi_div_t;

typedef enum {
    SPI_OK = 0,
    SPI_ERR_PARAM,
    SPI_ERR_TIMEOUT
} spi_status_t;

/* Initializes SPI1 (APB2) or SPI2 (APB1) as 8-bit master with software NSS (SSM|SSI).
 * The caller configures SCK/MOSI/MISO/CS pins via the GPIO driver. */
spi_status_t spi_init(spi_id_t id, spi_mode_t mode, spi_div_t div);

/* Full-duplex single byte exchange with bounded waits on TXE, RXNE, and BSY. */
spi_status_t spi_transfer_byte(spi_id_t id, uint8_t tx, uint8_t *rx);

/* Transfers len bytes: tx may be NULL (sends 0xFF dummy bytes) or rx may be NULL (discards RX). */
spi_status_t spi_transfer(spi_id_t id, const uint8_t *tx, uint8_t *rx, size_t len);

#endif
