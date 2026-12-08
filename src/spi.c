#include "spi.h"
#include "stm32f103_regs.h"

#define SPI_WAIT_LIMIT 100000u

static SPI_TypeDef *spi_base(spi_id_t id)
{
    switch (id) {
    case SPI_1: return SPI1;
    case SPI_2: return SPI2;
    default:    return 0;
    }
}

static int wait_flag_set(const volatile uint32_t *reg, uint32_t mask)
{
    for (uint32_t i = 0u; i < SPI_WAIT_LIMIT; i++)
        if ((*reg & mask) == mask) return 1;
    return 0;
}

static int wait_flag_clear(const volatile uint32_t *reg, uint32_t mask)
{
    for (uint32_t i = 0u; i < SPI_WAIT_LIMIT; i++)
        if ((*reg & mask) == 0u) return 1;
    return 0;
}

spi_status_t spi_init(spi_id_t id, spi_mode_t mode, spi_div_t div)
{
    SPI_TypeDef *s = spi_base(id);
    if (s == 0 || mode > SPI_MODE_3 || div > SPI_DIV_256) return SPI_ERR_PARAM;

    if (id == SPI_1) RCC->APB2ENR |= RCC_APB2ENR_SPI1EN;
    else             RCC->APB1ENR |= RCC_APB1ENR_SPI2EN;

    s->CR1 = 0u;

    uint32_t cpol = (mode == SPI_MODE_2 || mode == SPI_MODE_3) ? SPI_CR1_CPOL : 0u;
    uint32_t cpha = (mode == SPI_MODE_1 || mode == SPI_MODE_3) ? SPI_CR1_CPHA : 0u;

    /* SSM + SSI keeps master NSS high internally so MODF cannot trip. */
    s->CR1 = SPI_CR1_MSTR | SPI_CR1_SSM | SPI_CR1_SSI
           | ((uint32_t)div << SPI_CR1_BR_SHIFT) | cpol | cpha | SPI_CR1_SPE;
    return SPI_OK;
}

spi_status_t spi_transfer_byte(spi_id_t id, uint8_t tx, uint8_t *rx)
{
    SPI_TypeDef *s = spi_base(id);
    if (s == 0) return SPI_ERR_PARAM;

    if (!wait_flag_set(&s->SR, SPI_SR_TXE))  return SPI_ERR_TIMEOUT;
    s->DR = tx;

    if (!wait_flag_set(&s->SR, SPI_SR_RXNE)) return SPI_ERR_TIMEOUT;
    uint8_t val = (uint8_t)s->DR;

    if (!wait_flag_clear(&s->SR, SPI_SR_BSY)) return SPI_ERR_TIMEOUT;
    if (rx != 0) *rx = val;
    return SPI_OK;
}

spi_status_t spi_transfer(spi_id_t id, const uint8_t *tx, uint8_t *rx, size_t len)
{
    if (spi_base(id) == 0 || (len > 0u && tx == 0 && rx == 0)) return SPI_ERR_PARAM;

    for (size_t i = 0u; i < len; i++) {
        uint8_t out_b = (tx != 0) ? tx[i] : 0xFFu;
        uint8_t in_b  = 0u;
        spi_status_t st = spi_transfer_byte(id, out_b, (rx != 0) ? &in_b : 0);
        if (st != SPI_OK) return st;
        if (rx != 0) rx[i] = in_b;
    }
    return SPI_OK;
}
