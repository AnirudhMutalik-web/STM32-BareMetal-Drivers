#ifndef PWM_H
#define PWM_H
#include <stdint.h>

typedef enum { PWM_TIM2 = 0, PWM_TIM3, PWM_TIM4, PWM_TIM_COUNT } pwm_timer_t;

typedef enum {
    PWM_OK = 0,
    PWM_ERR_PARAM,
    PWM_ERR_CONFLICT,   /* timer already running at a different frequency */
    PWM_ERR_NOT_INIT    /* channel was never started */
} pwm_status_t;

/* Pure maths, exposed so it can be tested on the host: picks PSC/ARR so that
 * timer_clk / ((psc+1) * (arr+1)) is as close to freq_hz as the 16-bit registers allow. */
pwm_status_t pwm_calc_period(uint32_t timer_clk_hz, uint32_t freq_hz, uint16_t *psc, uint16_t *arr);

/* Channels 1..4. All channels of one timer share one frequency.
 * timer_clk_hz = 72000000 when APB1 runs at 36 MHz (the timers get 2x PCLK1).
 * The caller sets the pin to alternate-function push-pull with the GPIO driver
 * (e.g. TIM3 CH1 = PA6, CH2 = PA7, CH3 = PB0, CH4 = PB1; TIM2 CH1 = PA0). Starts at 0% duty. */
pwm_status_t pwm_init(pwm_timer_t timer, uint8_t channel, uint32_t freq_hz, uint32_t timer_clk_hz);

/* Duty in permille: 0 = always low, 500 = 50%, 1000 = always high. */
pwm_status_t pwm_set_duty(pwm_timer_t timer, uint8_t channel, uint16_t duty_permille);
pwm_status_t pwm_stop(pwm_timer_t timer, uint8_t channel);
#endif
