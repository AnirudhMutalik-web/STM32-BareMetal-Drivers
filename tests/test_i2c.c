#include <string.h>
#include "i2c.h"
#include "stm32f103_regs.h"
#include "check.h"

static void reset(void)
{
    memset(&mock_i2c1, 0, sizeof mock_i2c1);
    memset(&mock_i2c2, 0, sizeof mock_i2c2);
    memset(&mock_rcc,  0, sizeof mock_rcc);
}

int main(void)
{
    uint16_t freq = 0u, ccr = 0u, trise = 0u;
    uint8_t rx[4] = { 0 };
    const uint8_t tx[2] = { 0x10u, 0x20u };

    /* --- timing calculations (36 MHz APB1) --- */
    CHECK_EQ_HEX("100 kHz Sm calc OK", i2c_calc_timing(36000000u, 100000u, &freq, &ccr, &trise), I2C_OK);
    CHECK_EQ_HEX("FREQ = 36 MHz", freq, 36u);
    CHECK_EQ_HEX("100 kHz CCR = 180", ccr, 180u);
    CHECK_EQ_HEX("100 kHz TRISE = 37", trise, 37u);

    CHECK_EQ_HEX("400 kHz Fm calc OK", i2c_calc_timing(36000000u, 400000u, &freq, &ccr, &trise), I2C_OK);
    CHECK_EQ_HEX("400 kHz CCR = 30 | FS", ccr, (uint16_t)(30u | I2C_CCR_FS));
    CHECK_EQ_HEX("400 kHz TRISE = 11", trise, 11u);

    CHECK_EQ_HEX("speed 0 rejected", i2c_calc_timing(36000000u, 0u, &freq, &ccr, &trise), I2C_ERR_PARAM);
    CHECK_EQ_HEX("speed > 400k rejected", i2c_calc_timing(36000000u, 500000u, &freq, &ccr, &trise), I2C_ERR_PARAM);
    CHECK_EQ_HEX("pclk < 2MHz rejected", i2c_calc_timing(1000000u, 100000u, &freq, &ccr, &trise), I2C_ERR_PARAM);
    CHECK_EQ_HEX("pclk > 36MHz rejected", i2c_calc_timing(72000000u, 100000u, &freq, &ccr, &trise), I2C_ERR_PARAM);
    CHECK_EQ_HEX("fast mode needs >= 4 MHz", i2c_calc_timing(2000000u, 400000u, &freq, &ccr, &trise), I2C_ERR_PARAM);
    CHECK_EQ_HEX("standard mode OK at 2 MHz", i2c_calc_timing(2000000u, 100000u, &freq, &ccr, &trise), I2C_OK);

    /* --- init --- */
    reset();
    CHECK_EQ_HEX("I2C1 init OK", i2c_init(I2C_1, 36000000u, 100000u), I2C_OK);
    CHECK_EQ_HEX("I2C1 APB1 bit21", mock_rcc.APB1ENR, RCC_APB1ENR_I2C1EN);
    CHECK_EQ_HEX("CR2 FREQ = 36", mock_i2c1.CR2, 36u);
    CHECK_EQ_HEX("CCR = 180", mock_i2c1.CCR, 180u);
    CHECK_EQ_HEX("TRISE = 37", mock_i2c1.TRISE, 37u);
    CHECK_EQ_HEX("PE enabled", mock_i2c1.CR1, I2C_CR1_PE);

    CHECK_EQ_HEX("I2C2 init OK", i2c_init(I2C_2, 36000000u, 400000u), I2C_OK);
    CHECK_EQ_HEX("I2C2 APB1 bit22 added", mock_rcc.APB1ENR, RCC_APB1ENR_I2C1EN | RCC_APB1ENR_I2C2EN);
    CHECK_EQ_HEX("bad id rejected", i2c_init(I2C_COUNT, 36000000u, 100000u), I2C_ERR_PARAM);

    /* --- write + NACK + busy --- */
    reset();
    i2c_init(I2C_1, 36000000u, 100000u);
    mock_i2c1.SR1 = I2C_SR1_SB | I2C_SR1_ADDR | I2C_SR1_TXE | I2C_SR1_BTF;
    CHECK_EQ_HEX("write 2 bytes OK", i2c_write(I2C_1, 0x50u, tx, 2u), I2C_OK);
    CHECK_EQ_HEX("last byte in DR", mock_i2c1.DR, 0x20u);
    CHECK_EQ_HEX("START+STOP set", mock_i2c1.CR1 & (I2C_CR1_START | I2C_CR1_STOP), I2C_CR1_START | I2C_CR1_STOP);

    mock_i2c1.CR1 = I2C_CR1_PE;
    mock_i2c1.SR1 = I2C_SR1_SB | I2C_SR1_AF;
    CHECK_EQ_HEX("NACK returns I2C_ERR_NACK", i2c_write(I2C_1, 0x50u, tx, 2u), I2C_ERR_NACK);
    CHECK_EQ_HEX("AF cleared on NACK", mock_i2c1.SR1 & I2C_SR1_AF, 0u);
    CHECK_EQ_HEX("STOP emitted on NACK", (mock_i2c1.CR1 & I2C_CR1_STOP) != 0u, 1u);

    mock_i2c1.SR2 = I2C_SR2_BUSY;
    CHECK_EQ_HEX("bus busy detected", i2c_write(I2C_1, 0x50u, tx, 1u), I2C_ERR_BUSY);

    /* --- read: RM0008 sequences for 1, 2 and 3+ bytes --- */
    /* The mock has ONE data register, so what "arrives" is whatever was last written to DR:
     * the address byte (0x68 << 1 | 1 = 0xD1). Real hardware has separate TX and RX registers. */
    reset();
    i2c_init(I2C_1, 36000000u, 100000u);
    mock_i2c1.SR1 = I2C_SR1_SB | I2C_SR1_ADDR | I2C_SR1_RXNE | I2C_SR1_BTF;
    CHECK_EQ_HEX("read 1 byte OK", i2c_read(I2C_1, 0x68u, rx, 1u), I2C_OK);
    CHECK_EQ_HEX("1-byte value read back from DR", rx[0], 0xD1u);
    CHECK_EQ_HEX("1-byte STOP emitted", (mock_i2c1.CR1 & I2C_CR1_STOP) != 0u, 1u);
    CHECK_EQ_HEX("1-byte ACK cleared", mock_i2c1.CR1 & I2C_CR1_ACK, 0u);
    CHECK_EQ_HEX("1-byte POS clear", mock_i2c1.CR1 & I2C_CR1_POS, 0u);

    CHECK_EQ_HEX("read 2 bytes OK", i2c_read(I2C_1, 0x68u, rx, 2u), I2C_OK);
    CHECK_EQ_HEX("2-byte values", ((uint32_t)rx[0] << 8) | rx[1], 0xD1D1u);
    CHECK_EQ_HEX("2-byte ACK cleared", mock_i2c1.CR1 & I2C_CR1_ACK, 0u);
    CHECK_EQ_HEX("2-byte STOP emitted", (mock_i2c1.CR1 & I2C_CR1_STOP) != 0u, 1u);
    CHECK_EQ_HEX("2-byte POS cleared afterwards", mock_i2c1.CR1 & I2C_CR1_POS, 0u);

    memset(rx, 0, sizeof rx);
    CHECK_EQ_HEX("read 4 bytes OK", i2c_read(I2C_1, 0x68u, rx, 4u), I2C_OK);
    CHECK_EQ_HEX("4 bytes all captured", (uint32_t)rx[0] + rx[1] + rx[2] + rx[3], 4u * 0xD1u);
    CHECK_EQ_HEX("4-byte ACK cleared", mock_i2c1.CR1 & I2C_CR1_ACK, 0u);
    CHECK_EQ_HEX("4-byte STOP emitted", (mock_i2c1.CR1 & I2C_CR1_STOP) != 0u, 1u);
    CHECK_EQ_HEX("3-byte read OK", i2c_read(I2C_1, 0x68u, rx, 3u), I2C_OK);

    mock_i2c1.CR1 = I2C_CR1_PE;
    mock_i2c1.SR1 = I2C_SR1_SB | I2C_SR1_ADDR | I2C_SR1_RXNE;     /* BTF never arrives */
    CHECK_EQ_HEX("2-byte read without BTF times out", i2c_read(I2C_1, 0x68u, rx, 2u), I2C_ERR_TIMEOUT);
    CHECK_EQ_HEX("timeout emits STOP", (mock_i2c1.CR1 & I2C_CR1_STOP) != 0u, 1u);
    CHECK_EQ_HEX("timeout clears POS", mock_i2c1.CR1 & I2C_CR1_POS, 0u);

    mock_i2c1.CR1 = I2C_CR1_PE;
    mock_i2c1.SR1 = I2C_SR1_SB | I2C_SR1_AF;
    CHECK_EQ_HEX("NACK on 2-byte read", i2c_read(I2C_1, 0x68u, rx, 2u), I2C_ERR_NACK);
    CHECK_EQ_HEX("NACK clears POS", mock_i2c1.CR1 & I2C_CR1_POS, 0u);

    CHECK_EQ_HEX("zero-len read OK", i2c_read(I2C_1, 0x68u, 0, 0u), I2C_OK);
    CHECK_EQ_HEX("bad 7-bit addr rejected", i2c_write(I2C_1, 0x80u, tx, 1u), I2C_ERR_PARAM);
    CHECK_EQ_HEX("null data rejected", i2c_read(I2C_1, 0x50u, 0, 2u), I2C_ERR_PARAM);

    return check_summary();
}
