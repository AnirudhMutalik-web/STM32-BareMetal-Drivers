#include "pwm.h"
#include "stm32f103_regs.h"

#define CCER_ALL_ENABLE_BITS 0x1111u

static TIM_TypeDef *tim_base(pwm_timer_t t)
{
    switch (t) {
    case PWM_TIM2: return TIM2;
    case PWM_TIM3: return TIM3;
    case PWM_TIM4: return TIM4;
    default:       return 0;
    }
}

pwm_status_t pwm_calc_period(uint32_t timer_clk_hz, uint32_t freq_hz, uint16_t *psc, uint16_t *arr)
{
    if (timer_clk_hz == 0u || freq_hz == 0u || psc == 0 || arr == 0) return PWM_ERR_PARAM;

    uint32_t ticks = (timer_clk_hz + freq_hz / 2u) / freq_hz;     /* timer counts per PWM period */
    if (ticks < 2u) return PWM_ERR_PARAM;                         /* frequency too high to divide */

    uint32_t div = (ticks + 65535u) / 65536u;                     /* smallest prescaler that fits ARR in 16 bits */
    *psc = (uint16_t)(div - 1u);
    *arr = (uint16_t)(ticks / div - 1u);
    return PWM_OK;
}

pwm_status_t pwm_init(pwm_timer_t timer, uint8_t channel, uint32_t freq_hz, uint32_t timer_clk_hz)
{
    TIM_TypeDef *t = tim_base(timer);
    uint16_t psc, arr;
    if (t == 0 || channel < 1u || channel > 4u) return PWM_ERR_PARAM;
    if (pwm_calc_period(timer_clk_hz, freq_hz, &psc, &arr) != PWM_OK) return PWM_ERR_PARAM;

    RCC->APB1ENR |= RCC_APB1ENR_TIM2EN << (uint32_t)timer;

    if (t->CR1 & TIM_CR1_CEN) {                                   /* another channel already uses this timer */
        if (t->PSC != psc || t->ARR != arr) return PWM_ERR_CONFLICT;
    } else {
        t->PSC = psc;
        t->ARR = arr;
    }

    uint32_t idx = (uint32_t)channel - 1u;
    volatile uint32_t *ccmr = (idx < 2u) ? &t->CCMR1 : &t->CCMR2;
    uint32_t pos = (idx & 1u) * 8u;
    *ccmr = (*ccmr & ~(0xFFu << pos)) | (TIM_CCMR_PWM1_PRELOAD << pos);

    t->CCR[idx] = 0u;
    t->CCER |= 1u << (4u * idx);
    t->CR1  |= TIM_CR1_ARPE;
    t->EGR   = TIM_EGR_UG;                                        /* latch PSC/ARR now */
    t->CR1  |= TIM_CR1_CEN;
    return PWM_OK;
}

pwm_status_t pwm_set_duty(pwm_timer_t timer, uint8_t channel, uint16_t duty_permille)
{
    TIM_TypeDef *t = tim_base(timer);
    if (t == 0 || channel < 1u || channel > 4u || duty_permille > 1000u) return PWM_ERR_PARAM;

    uint32_t idx = (uint32_t)channel - 1u;
    if ((t->CCER & (1u << (4u * idx))) == 0u) return PWM_ERR_NOT_INIT;

    /* CCR > ARR keeps the output high for the whole period, so 1000 = 100%. */
    t->CCR[idx] = ((t->ARR + 1u) * (uint32_t)duty_permille) / 1000u;
    return PWM_OK;
}

pwm_status_t pwm_stop(pwm_timer_t timer, uint8_t channel)
{
    TIM_TypeDef *t = tim_base(timer);
    if (t == 0 || channel < 1u || channel > 4u) return PWM_ERR_PARAM;

    t->CCER &= ~(1u << (4u * ((uint32_t)channel - 1u)));
    if ((t->CCER & CCER_ALL_ENABLE_BITS) == 0u) t->CR1 &= ~TIM_CR1_CEN;
    return PWM_OK;
}
