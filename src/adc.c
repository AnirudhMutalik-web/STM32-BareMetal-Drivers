#include "adc.h"
#include "stm32f103_regs.h"

#define ADC_CHANNEL_MAX 17u
#define ADC_MAX_COUNTS  4095u
#define ADC_WAIT_LIMIT  100000u
#define ADC_STAB_DELAY  100u      /* >= tSTAB (~1 us) at 72 MHz */

static int wait_clear(const volatile uint32_t *reg, uint32_t mask)
{
    for (uint32_t i = 0u; i < ADC_WAIT_LIMIT; i++)
        if ((*reg & mask) == 0u) return 1;
    return 0;
}

static int wait_set(const volatile uint32_t *reg, uint32_t mask)
{
    for (uint32_t i = 0u; i < ADC_WAIT_LIMIT; i++)
        if ((*reg & mask) == mask) return 1;
    return 0;
}

adc_status_t adc_init(void)
{
    RCC->APB2ENR |= RCC_APB2ENR_ADC1EN;
    RCC->CFGR = (RCC->CFGR & ~RCC_CFGR_ADCPRE_MASK) | RCC_CFGR_ADCPRE_DIV6;

    ADC1->SQR1 = 0u;
    ADC1->CR2  = ADC_CR2_EXTTRIG | ADC_CR2_EXTSEL_SWSTART | ADC_CR2_ADON;

    /* RM0008: the ADC must stay powered for a short time before calibration may start. */
    for (volatile uint32_t i = 0u; i < ADC_STAB_DELAY; i++) { }
    return ADC_OK;
}

adc_status_t adc_calibrate(void)
{
    if ((ADC1->CR2 & ADC_CR2_ADON) == 0u) return ADC_ERR_NOT_INIT;

    ADC1->CR2 |= ADC_CR2_RSTCAL;
    if (!wait_clear(&ADC1->CR2, ADC_CR2_RSTCAL)) return ADC_ERR_TIMEOUT;

    ADC1->CR2 |= ADC_CR2_CAL;
    if (!wait_clear(&ADC1->CR2, ADC_CR2_CAL)) return ADC_ERR_TIMEOUT;

    return ADC_OK;
}

adc_status_t adc_set_sample_time(uint8_t channel, adc_sample_time_t st)
{
    if (channel > ADC_CHANNEL_MAX || st > ADC_SAMPLETIME_239_5) return ADC_ERR_PARAM;

    if (channel < 10u) {
        uint32_t shift = (uint32_t)channel * 3u;
        ADC1->SMPR2 = (ADC1->SMPR2 & ~(0x7u << shift)) | ((uint32_t)st << shift);
    } else {
        uint32_t shift = (uint32_t)(channel - 10u) * 3u;
        ADC1->SMPR1 = (ADC1->SMPR1 & ~(0x7u << shift)) | ((uint32_t)st << shift);
    }
    return ADC_OK;
}

adc_status_t adc_read(uint8_t channel, uint16_t *out)
{
    if (channel > ADC_CHANNEL_MAX || out == 0) return ADC_ERR_PARAM;
    if ((ADC1->CR2 & ADC_CR2_ADON) == 0u) return ADC_ERR_NOT_INIT;

    if (channel >= 16u) ADC1->CR2 |= ADC_CR2_TSVREFE;

    ADC1->SQR1 = 0u;
    ADC1->SQR3 = (uint32_t)channel;

    /* Reading DR clears any leftover EOC on target hardware before starting conversion. */
    (void)ADC1->DR;
    ADC1->CR2 |= ADC_CR2_SWSTART;

    if (!wait_set(&ADC1->SR, ADC_SR_EOC)) return ADC_ERR_TIMEOUT;

    *out = (uint16_t)(ADC1->DR & 0x0FFFu);
    return ADC_OK;
}

adc_status_t adc_to_millivolts(uint16_t raw_counts, uint32_t vref_mv, uint32_t *out_mv)
{
    if (raw_counts > ADC_MAX_COUNTS || out_mv == 0) return ADC_ERR_PARAM;
    *out_mv = ((uint32_t)raw_counts * vref_mv + (ADC_MAX_COUNTS / 2u)) / ADC_MAX_COUNTS;
    return ADC_OK;
}
