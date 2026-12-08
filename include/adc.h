#ifndef ADC_H
#define ADC_H

#include <stdint.h>

typedef enum {
    ADC_OK = 0,
    ADC_ERR_PARAM,
    ADC_ERR_NOT_INIT,
    ADC_ERR_TIMEOUT
} adc_status_t;

typedef enum {
    ADC_SAMPLETIME_1_5 = 0,
    ADC_SAMPLETIME_7_5,
    ADC_SAMPLETIME_13_5,
    ADC_SAMPLETIME_28_5,
    ADC_SAMPLETIME_41_5,
    ADC_SAMPLETIME_55_5,
    ADC_SAMPLETIME_71_5,
    ADC_SAMPLETIME_239_5
} adc_sample_time_t;

/* Enables ADC1 clock, sets ADCPRE = PCLK2/6 (12 MHz @ 72 MHz, under the 14 MHz limit),
 * configures SWSTART external trigger, and powers up ADC1.
 * The caller configures analog GPIO pins with GPIO_MODE_ANALOG. */
adc_status_t adc_init(void);

/* Runs hardware reset-calibration and self-calibration with bounded waits. */
adc_status_t adc_calibrate(void);

/* Configures sampling time for channels 0..17 (16 = temp sensor, 17 = Vrefint). */
adc_status_t adc_set_sample_time(uint8_t channel, adc_sample_time_t st);

/* Triggers one single-channel conversion and returns the 12-bit value (0..4095). */
adc_status_t adc_read(uint8_t channel, uint16_t *out);

/* Pure maths helper: converts 12-bit ADC counts to millivolts (rounded). */
adc_status_t adc_to_millivolts(uint16_t raw_counts, uint32_t vref_mv, uint32_t *out_mv);

#endif
