#include "i2c.h"
#include "stm32f103_regs.h"

#define I2C_WAIT_LIMIT 100000u

static I2C_TypeDef *i2c_base(i2c_id_t id)
{
    switch (id) {
    case I2C_1: return I2C1;
    case I2C_2: return I2C2;
    default:    return 0;
    }
}

static int wait_clear(const volatile uint32_t *reg, uint32_t mask)
{
    for (uint32_t i = 0u; i < I2C_WAIT_LIMIT; i++)
        if ((*reg & mask) == 0u) return 1;
    return 0;
}

static int wait_set(const volatile uint32_t *reg, uint32_t mask)
{
    for (uint32_t i = 0u; i < I2C_WAIT_LIMIT; i++)
        if ((*reg & mask) == mask) return 1;
    return 0;
}

static i2c_status_t wait_event_or_nack(I2C_TypeDef *dev, uint32_t event_mask)
{
    for (uint32_t i = 0u; i < I2C_WAIT_LIMIT; i++) {
        uint32_t sr1 = dev->SR1;
        if (sr1 & I2C_SR1_AF) {
            dev->SR1 &= ~I2C_SR1_AF;
            dev->CR1 |= I2C_CR1_STOP;
            return I2C_ERR_NACK;
        }
        if ((sr1 & event_mask) == event_mask) return I2C_OK;
    }
    dev->CR1 |= I2C_CR1_STOP;
    return I2C_ERR_TIMEOUT;
}

static i2c_status_t abort_timeout(I2C_TypeDef *dev)
{
    dev->CR1 &= ~I2C_CR1_POS;
    dev->CR1 |= I2C_CR1_STOP;          /* never leave the bus held after a failure */
    return I2C_ERR_TIMEOUT;
}

i2c_status_t i2c_calc_timing(uint32_t pclk1_hz, uint32_t speed_hz,
                             uint16_t *freq_mhz, uint16_t *ccr, uint16_t *trise)
{
    if (speed_hz == 0u || speed_hz > 400000u || freq_mhz == 0 || ccr == 0 || trise == 0)
        return I2C_ERR_PARAM;

    uint32_t mhz = pclk1_hz / 1000000u;
    if (mhz < 2u || mhz > 36u) return I2C_ERR_PARAM;
    if (speed_hz > 100000u && mhz < 4u) return I2C_ERR_PARAM;   /* RM0008: fast mode needs PCLK1 >= 4 MHz */

    if (speed_hz <= 100000u) {
        uint32_t ccr_val = pclk1_hz / (2u * speed_hz);
        if (ccr_val < 4u) ccr_val = 4u;
        if (ccr_val > 0x0FFFu) return I2C_ERR_PARAM;
        *ccr = (uint16_t)ccr_val;
        *trise = (uint16_t)(mhz + 1u);
    } else {
        uint32_t ccr_val = pclk1_hz / (3u * speed_hz);
        if (ccr_val < 1u) ccr_val = 1u;
        if (ccr_val > 0x0FFFu) return I2C_ERR_PARAM;
        *ccr = (uint16_t)(ccr_val | I2C_CCR_FS);
        *trise = (uint16_t)(((mhz * 300u) / 1000u) + 1u);
    }
    *freq_mhz = (uint16_t)mhz;
    return I2C_OK;
}

i2c_status_t i2c_init(i2c_id_t id, uint32_t pclk1_hz, uint32_t speed_hz)
{
    I2C_TypeDef *dev = i2c_base(id);
    uint16_t freq_mhz = 0u, ccr = 0u, trise = 0u;
    if (dev == 0) return I2C_ERR_PARAM;
    if (i2c_calc_timing(pclk1_hz, speed_hz, &freq_mhz, &ccr, &trise) != I2C_OK)
        return I2C_ERR_PARAM;

    RCC->APB1ENR |= (id == I2C_1) ? RCC_APB1ENR_I2C1EN : RCC_APB1ENR_I2C2EN;

    /* Reset peripheral state (clears stuck BUSY bit on STM32F1) before configuring. */
    dev->CR1   = I2C_CR1_SWRST;
    dev->CR1   = 0u;
    dev->CR2   = (dev->CR2 & ~I2C_CR2_FREQ_MASK) | freq_mhz;
    dev->CCR   = ccr;
    dev->TRISE = trise;
    dev->CR1   = I2C_CR1_PE;
    return I2C_OK;
}

i2c_status_t i2c_write(i2c_id_t id, uint8_t addr7, const uint8_t *data, size_t len)
{
    I2C_TypeDef *dev = i2c_base(id);
    if (dev == 0 || addr7 > 0x7Fu || (len > 0u && data == 0)) return I2C_ERR_PARAM;
    if (!wait_clear(&dev->SR2, I2C_SR2_BUSY)) return I2C_ERR_BUSY;

    dev->CR1 |= I2C_CR1_START;
    if (!wait_set(&dev->SR1, I2C_SR1_SB)) return abort_timeout(dev);

    dev->DR = (uint32_t)addr7 << 1;
    i2c_status_t st = wait_event_or_nack(dev, I2C_SR1_ADDR);
    if (st != I2C_OK) return st;

    (void)dev->SR1;
    (void)dev->SR2;

    for (size_t i = 0u; i < len; i++) {
        st = wait_event_or_nack(dev, I2C_SR1_TXE);
        if (st != I2C_OK) return st;
        dev->DR = data[i];
    }

    if (len > 0u) {
        st = wait_event_or_nack(dev, I2C_SR1_BTF);
        if (st != I2C_OK) return st;
    }
    dev->CR1 |= I2C_CR1_STOP;
    return I2C_OK;
}

i2c_status_t i2c_read(i2c_id_t id, uint8_t addr7, uint8_t *data, size_t len)
{
    I2C_TypeDef *dev = i2c_base(id);
    if (dev == 0 || addr7 > 0x7Fu || (len > 0u && data == 0)) return I2C_ERR_PARAM;
    if (len == 0u) return I2C_OK;
    if (!wait_clear(&dev->SR2, I2C_SR2_BUSY)) return I2C_ERR_BUSY;

    /* ACK on for multi-byte reads. For exactly 2 bytes, POS makes the ACK bit control the NEXT
     * byte, which is what lets the final byte be NACKed in time (RM0008 "master receiver"). */
    dev->CR1 &= ~(I2C_CR1_ACK | I2C_CR1_POS);
    if (len > 1u)  dev->CR1 |= I2C_CR1_ACK;
    if (len == 2u) dev->CR1 |= I2C_CR1_POS;

    dev->CR1 |= I2C_CR1_START;
    if (!wait_set(&dev->SR1, I2C_SR1_SB)) return abort_timeout(dev);

    dev->DR = ((uint32_t)addr7 << 1) | 1u;
    i2c_status_t st = wait_event_or_nack(dev, I2C_SR1_ADDR);
    if (st != I2C_OK) {
        dev->CR1 &= ~I2C_CR1_POS;
        return st;
    }

    if (len == 1u) {
        dev->CR1 &= ~I2C_CR1_ACK;              /* NACK the only byte ... */
        (void)dev->SR1;                        /* ... then clear ADDR ... */
        (void)dev->SR2;
        dev->CR1 |= I2C_CR1_STOP;              /* ... then STOP */
        if (!wait_set(&dev->SR1, I2C_SR1_RXNE)) return abort_timeout(dev);
        data[0] = (uint8_t)dev->DR;
    } else if (len == 2u) {
        (void)dev->SR1;
        (void)dev->SR2;
        dev->CR1 &= ~I2C_CR1_ACK;              /* with POS set, this NACKs byte 2 */
        if (!wait_set(&dev->SR1, I2C_SR1_BTF)) return abort_timeout(dev);
        dev->CR1 |= I2C_CR1_STOP;
        data[0] = (uint8_t)dev->DR;
        data[1] = (uint8_t)dev->DR;
        dev->CR1 &= ~I2C_CR1_POS;
    } else {
        (void)dev->SR1;
        (void)dev->SR2;
        for (size_t i = 0u; i < len - 3u; i++) {
            if (!wait_set(&dev->SR1, I2C_SR1_RXNE)) return abort_timeout(dev);
            data[i] = (uint8_t)dev->DR;
        }
        /* Last three bytes: BTF means byte N-2 is in DR and N-1 is fully in the shift register
         * with SCL held low, so NACK-ing now hits only the final byte. */
        if (!wait_set(&dev->SR1, I2C_SR1_BTF)) return abort_timeout(dev);
        dev->CR1 &= ~I2C_CR1_ACK;
        data[len - 3u] = (uint8_t)dev->DR;
        dev->CR1 |= I2C_CR1_STOP;
        data[len - 2u] = (uint8_t)dev->DR;
        if (!wait_set(&dev->SR1, I2C_SR1_RXNE)) return abort_timeout(dev);
        data[len - 1u] = (uint8_t)dev->DR;
    }
    return I2C_OK;
}
