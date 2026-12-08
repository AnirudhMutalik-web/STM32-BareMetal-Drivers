#include <string.h>
#include "adc.h"
#include "stm32f103_regs.h"
#include "check.h"

static void reset(void)
{
    memset(&mock_adc1, 0, sizeof mock_adc1);
    memset(&mock_rcc,  0, sizeof mock_rcc);
}

int main(void)
{
    uint16_t val = 0u;
    uint32_t mv = 0u;

    /* --- init & clock setup --- */
    reset();
    CHECK_EQ_HEX("read before init fails", adc_read(0u, &val), ADC_ERR_NOT_INIT);
    CHECK_EQ_HEX("calibrate before init fails", adc_calibrate(), ADC_ERR_NOT_INIT);

    CHECK_EQ_HEX("adc_init OK", adc_init(), ADC_OK);
    CHECK_EQ_HEX("ADC1 clock on APB2 bit9", mock_rcc.APB2ENR & RCC_APB2ENR_ADC1EN, RCC_APB2ENR_ADC1EN);
    CHECK_EQ_HEX("ADCPRE = DIV6 (12MHz)", mock_rcc.CFGR & RCC_CFGR_ADCPRE_MASK, RCC_CFGR_ADCPRE_DIV6);
    CHECK_EQ_HEX("CR2 ADON + EXTTRIG + SWSTART", mock_adc1.CR2,
                 ADC_CR2_ADON | ADC_CR2_EXTTRIG | ADC_CR2_EXTSEL_SWSTART);

    /* --- calibration bounded wait --- */
    CHECK_EQ_HEX("stuck RSTCAL times out", adc_calibrate(), ADC_ERR_TIMEOUT);
    CHECK_EQ_HEX("RSTCAL bit was requested", (mock_adc1.CR2 & ADC_CR2_RSTCAL) != 0u, 1u);

    /* --- sample time configuration --- */
    reset();
    adc_init();
    CHECK_EQ_HEX("ch 2 -> 55.5 cycles OK", adc_set_sample_time(2u, ADC_SAMPLETIME_55_5), ADC_OK);
    CHECK_EQ_HEX("SMPR2 bits [8:6] = 5", mock_adc1.SMPR2, 5u << 6);
    CHECK_EQ_HEX("ch 16 -> 239.5 cycles OK", adc_set_sample_time(16u, ADC_SAMPLETIME_239_5), ADC_OK);
    CHECK_EQ_HEX("SMPR1 bits [20:18] = 7", mock_adc1.SMPR1, 7u << 18);
    CHECK_EQ_HEX("bad channel 18 rejected", adc_set_sample_time(18u, ADC_SAMPLETIME_1_5), ADC_ERR_PARAM);
    CHECK_EQ_HEX("bad sample time rejected", adc_set_sample_time(0u, (adc_sample_time_t)9), ADC_ERR_PARAM);

    /* --- conversion read --- */
    mock_adc1.SR = ADC_SR_EOC;
    mock_adc1.DR = 0x0ABCu;
    CHECK_EQ_HEX("read ch 5 OK", adc_read(5u, &val), ADC_OK);
    CHECK_EQ_HEX("SQR3 selects ch 5", mock_adc1.SQR3, 5u);
    CHECK_EQ_HEX("SWSTART triggered", (mock_adc1.CR2 & ADC_CR2_SWSTART) != 0u, 1u);
    CHECK_EQ_HEX("read 12-bit value", val, 0x0ABCu);

    mock_adc1.DR = 0xF123u;   /* upper bits masked to 12 bits */
    CHECK_EQ_HEX("read ch 16 enables TSVREFE", adc_read(16u, &val), ADC_OK);
    CHECK_EQ_HEX("TSVREFE set for ch 16", (mock_adc1.CR2 & ADC_CR2_TSVREFE) != 0u, 1u);
    CHECK_EQ_HEX("12-bit mask applied", val, 0x0123u);

    mock_adc1.SR = 0u;
    CHECK_EQ_HEX("EOC stuck -> timeout", adc_read(0u, &val), ADC_ERR_TIMEOUT);
    CHECK_EQ_HEX("bad channel read rejected", adc_read(18u, &val), ADC_ERR_PARAM);
    CHECK_EQ_HEX("null out read rejected", adc_read(0u, 0), ADC_ERR_PARAM);

    /* --- millivolts conversion math --- */
    CHECK_EQ_HEX("0 counts -> 0 mV", adc_to_millivolts(0u, 3300u, &mv), ADC_OK);
    CHECK_EQ_HEX("0 mV exact", mv, 0u);
    adc_to_millivolts(4095u, 3300u, &mv);
    CHECK_EQ_HEX("4095 counts -> 3300 mV", mv, 3300u);
    adc_to_millivolts(2048u, 3300u, &mv);
    CHECK_EQ_HEX("2048 counts -> 1650 mV", mv, 1650u);
    CHECK_EQ_HEX("counts > 4095 rejected", adc_to_millivolts(4096u, 3300u, &mv), ADC_ERR_PARAM);
    CHECK_EQ_HEX("null mv out rejected", adc_to_millivolts(100u, 3300u, 0), ADC_ERR_PARAM);

    /* --- boundaries and neighbouring channels (added in review) --- */
    reset();
    adc_init();
    adc_set_sample_time(9u, ADC_SAMPLETIME_28_5);
    CHECK_EQ_HEX("ch 9 -> SMPR2 bits [29:27]", mock_adc1.SMPR2, 3u << 27);
    adc_set_sample_time(10u, ADC_SAMPLETIME_7_5);
    CHECK_EQ_HEX("ch 10 -> SMPR1 bits [2:0]", mock_adc1.SMPR1, 1u);
    adc_set_sample_time(17u, ADC_SAMPLETIME_239_5);
    CHECK_EQ_HEX("ch 17 -> SMPR1 bits [23:21]", mock_adc1.SMPR1, 1u | (7u << 21));
    adc_set_sample_time(9u, ADC_SAMPLETIME_1_5);
    CHECK_EQ_HEX("changing ch 9 leaves SMPR1 alone", mock_adc1.SMPR1, 1u | (7u << 21));
    CHECK_EQ_HEX("ch 9 back to 1.5 cycles", mock_adc1.SMPR2, 0u);
    mock_adc1.SR = ADC_SR_EOC;
    mock_adc1.DR = 100u;
    adc_read(3u, &val);
    CHECK_EQ_HEX("normal channel leaves TSVREFE off", mock_adc1.CR2 & ADC_CR2_TSVREFE, 0u);
    CHECK_EQ_HEX("read ch 17 (Vrefint) OK", adc_read(17u, &val), ADC_OK);
    CHECK_EQ_HEX("SQR3 selects ch 17", mock_adc1.SQR3, 17u);
    adc_to_millivolts(1u, 3300u, &mv);
    CHECK_EQ_HEX("1 count -> 1 mV (rounded up)", mv, 1u);

    return check_summary();
}
