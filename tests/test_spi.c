#include <string.h>
#include "spi.h"
#include "stm32f103_regs.h"
#include "check.h"

static void reset(void)
{
    memset(&mock_spi1, 0, sizeof mock_spi1);
    memset(&mock_spi2, 0, sizeof mock_spi2);
    memset(&mock_rcc,  0, sizeof mock_rcc);
}

int main(void)
{
    uint8_t rx = 0u;

    /* --- init & mode / baud programming --- */
    reset();
    CHECK_EQ_HEX("SPI1 mode 0 div 8 OK", spi_init(SPI_1, SPI_MODE_0, SPI_DIV_8), SPI_OK);
    CHECK_EQ_HEX("SPI1 clock APB2 bit12", mock_rcc.APB2ENR, RCC_APB2ENR_SPI1EN);
    CHECK_EQ_HEX("SPI1 CR1 MSTR|SSM|SSI|DIV8|SPE", mock_spi1.CR1,
                 SPI_CR1_MSTR | SPI_CR1_SSM | SPI_CR1_SSI | (2u << SPI_CR1_BR_SHIFT) | SPI_CR1_SPE);

    CHECK_EQ_HEX("SPI2 mode 3 div 32 OK", spi_init(SPI_2, SPI_MODE_3, SPI_DIV_32), SPI_OK);
    CHECK_EQ_HEX("SPI2 clock APB1 bit14", mock_rcc.APB1ENR, RCC_APB1ENR_SPI2EN);
    CHECK_EQ_HEX("SPI2 CPOL|CPHA|DIV32", mock_spi2.CR1,
                 SPI_CR1_MSTR | SPI_CR1_SSM | SPI_CR1_SSI | (4u << SPI_CR1_BR_SHIFT)
                 | SPI_CR1_CPOL | SPI_CR1_CPHA | SPI_CR1_SPE);

    spi_init(SPI_1, SPI_MODE_1, SPI_DIV_2);
    CHECK_EQ_HEX("mode 1 CPHA only", mock_spi1.CR1 & (SPI_CR1_CPOL | SPI_CR1_CPHA), SPI_CR1_CPHA);
    spi_init(SPI_1, SPI_MODE_2, SPI_DIV_2);
    CHECK_EQ_HEX("mode 2 CPOL only", mock_spi1.CR1 & (SPI_CR1_CPOL | SPI_CR1_CPHA), SPI_CR1_CPOL);

    CHECK_EQ_HEX("bad id rejected", spi_init(SPI_COUNT, SPI_MODE_0, SPI_DIV_2), SPI_ERR_PARAM);
    CHECK_EQ_HEX("bad mode rejected", spi_init(SPI_1, (spi_mode_t)9, SPI_DIV_2), SPI_ERR_PARAM);
    CHECK_EQ_HEX("bad div rejected", spi_init(SPI_1, SPI_MODE_0, (spi_div_t)9), SPI_ERR_PARAM);

    /* --- byte & buffer transfers --- */
    reset();
    spi_init(SPI_1, SPI_MODE_0, SPI_DIV_4);
    mock_spi1.SR = SPI_SR_TXE | SPI_SR_RXNE;
    mock_spi1.DR = 0x5Au;
    CHECK_EQ_HEX("transfer_byte OK", spi_transfer_byte(SPI_1, 0xA5u, &rx), SPI_OK);
    CHECK_EQ_HEX("tx written to DR", mock_spi1.DR, 0xA5u);

    mock_spi1.DR = 0x3Cu;
    const uint8_t tx_buf[3] = { 0x11u, 0x22u, 0x33u };
    uint8_t rx_buf[3] = { 0 };
    CHECK_EQ_HEX("tx-only transfer OK", spi_transfer(SPI_1, tx_buf, 0, 3u), SPI_OK);
    CHECK_EQ_HEX("last tx byte in DR", mock_spi1.DR, 0x33u);

    mock_spi1.DR = 0x7Eu;
    CHECK_EQ_HEX("rx-only sends 0xFF dummy", spi_transfer(SPI_1, 0, rx_buf, 2u), SPI_OK);
    CHECK_EQ_HEX("dummy 0xFF in DR", mock_spi1.DR, 0xFFu);
    CHECK_EQ_HEX("rx_buf[0] captured", rx_buf[0], 0xFFu);
    CHECK_EQ_HEX("zero-len transfer OK", spi_transfer(SPI_1, 0, 0, 0u), SPI_OK);
    CHECK_EQ_HEX("null tx+rx rejected", spi_transfer(SPI_1, 0, 0, 3u), SPI_ERR_PARAM);

    /* --- timeouts --- */
    mock_spi1.SR = 0u;
    CHECK_EQ_HEX("TXE stuck -> timeout", spi_transfer_byte(SPI_1, 0x01u, &rx), SPI_ERR_TIMEOUT);
    mock_spi1.SR = SPI_SR_TXE;
    CHECK_EQ_HEX("RXNE stuck -> timeout", spi_transfer_byte(SPI_1, 0x01u, &rx), SPI_ERR_TIMEOUT);
    mock_spi1.SR = SPI_SR_TXE | SPI_SR_RXNE | SPI_SR_BSY;
    CHECK_EQ_HEX("BSY stuck -> timeout", spi_transfer_byte(SPI_1, 0x01u, &rx), SPI_ERR_TIMEOUT);

    return check_summary();
}
