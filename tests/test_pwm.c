#include <string.h>
#include "pwm.h"
#include "stm32f103_regs.h"
#include "check.h"

static void reset(void)
{
    memset(&mock_tim2, 0, sizeof mock_tim2);
    memset(&mock_tim3, 0, sizeof mock_tim3);
    memset(&mock_tim4, 0, sizeof mock_tim4);
    memset(&mock_rcc,  0, sizeof mock_rcc);
}

int main(void)
{
    uint16_t psc = 0, arr = 0;

    /* --- frequency maths (vectors checked independently) --- */
    CHECK_EQ_HEX("1 kHz calc OK",      pwm_calc_period(72000000u, 1000u, &psc, &arr), PWM_OK);
    CHECK_EQ_HEX("1 kHz PSC = 1",      psc, 1u);
    CHECK_EQ_HEX("1 kHz ARR = 35999",  arr, 35999u);
    pwm_calc_period(72000000u, 20000u, &psc, &arr);
    CHECK_EQ_HEX("20 kHz PSC = 0",     psc, 0u);
    CHECK_EQ_HEX("20 kHz ARR = 3599",  arr, 3599u);
    pwm_calc_period(72000000u, 50u, &psc, &arr);
    CHECK_EQ_HEX("50 Hz (servo) PSC = 21",  psc, 21u);
    CHECK_EQ_HEX("50 Hz (servo) ARR = 65453", arr, 65453u);
    pwm_calc_period(72000000u, 1u, &psc, &arr);
    CHECK_EQ_HEX("1 Hz PSC = 1098",    psc, 1098u);
    CHECK_EQ_HEX("1 Hz ARR = 65513",   arr, 65513u);
    CHECK_EQ_HEX("freq 0 rejected",    pwm_calc_period(72000000u, 0u, &psc, &arr), PWM_ERR_PARAM);
    CHECK_EQ_HEX("clock 0 rejected",   pwm_calc_period(0u, 1000u, &psc, &arr), PWM_ERR_PARAM);
    CHECK_EQ_HEX("freq = clock rejected", pwm_calc_period(72000000u, 72000000u, &psc, &arr), PWM_ERR_PARAM);
    CHECK_EQ_HEX("null out rejected",  pwm_calc_period(72000000u, 1000u, 0, &arr), PWM_ERR_PARAM);

    /* --- channel setup --- */
    reset();
    CHECK_EQ_HEX("TIM3 CH1 init OK",   pwm_init(PWM_TIM3, 1, 1000u, 72000000u), PWM_OK);
    CHECK_EQ_HEX("TIM3 clock on APB1 bit1", mock_rcc.APB1ENR, 1u << 1);
    CHECK_EQ_HEX("PSC programmed",     mock_tim3.PSC, 1u);
    CHECK_EQ_HEX("ARR programmed",     mock_tim3.ARR, 35999u);
    CHECK_EQ_HEX("CH1 = PWM1 + preload", mock_tim3.CCMR1, 0x68u);
    CHECK_EQ_HEX("CH1 output enabled", mock_tim3.CCER, 0x1u);
    CHECK_EQ_HEX("update event forced", mock_tim3.EGR, TIM_EGR_UG);
    CHECK_EQ_HEX("ARPE + CEN set",     mock_tim3.CR1, TIM_CR1_ARPE | TIM_CR1_CEN);
    CHECK_EQ_HEX("starts at 0% duty",  mock_tim3.CCR[0], 0u);

    CHECK_EQ_HEX("CH2 same freq OK",   pwm_init(PWM_TIM3, 2, 1000u, 72000000u), PWM_OK);
    CHECK_EQ_HEX("CH2 in CCMR1 high byte, CH1 kept", mock_tim3.CCMR1, 0x6868u);
    CHECK_EQ_HEX("CH1+CH2 enabled",    mock_tim3.CCER, 0x11u);
    pwm_init(PWM_TIM3, 3, 1000u, 72000000u);
    pwm_init(PWM_TIM3, 4, 1000u, 72000000u);
    CHECK_EQ_HEX("CH3/CH4 use CCMR2",  mock_tim3.CCMR2, 0x6868u);
    CHECK_EQ_HEX("all four enabled",   mock_tim3.CCER, 0x1111u);

    CHECK_EQ_HEX("different freq conflicts", pwm_init(PWM_TIM3, 1, 2000u, 72000000u), PWM_ERR_CONFLICT);
    CHECK_EQ_HEX("conflict leaves ARR alone", mock_tim3.ARR, 35999u);

    reset();
    pwm_init(PWM_TIM2, 1, 20000u, 72000000u);
    CHECK_EQ_HEX("TIM2 clock on APB1 bit0", mock_rcc.APB1ENR, 1u << 0);
    pwm_init(PWM_TIM4, 1, 20000u, 72000000u);
    CHECK_EQ_HEX("TIM4 clock added bit2",   mock_rcc.APB1ENR, (1u << 0) | (1u << 2));

    CHECK_EQ_HEX("bad channel 0 rejected", pwm_init(PWM_TIM3, 0, 1000u, 72000000u), PWM_ERR_PARAM);
    CHECK_EQ_HEX("bad channel 5 rejected", pwm_init(PWM_TIM3, 5, 1000u, 72000000u), PWM_ERR_PARAM);
    CHECK_EQ_HEX("bad timer rejected",     pwm_init(PWM_TIM_COUNT, 1, 1000u, 72000000u), PWM_ERR_PARAM);
    CHECK_EQ_HEX("bad freq rejected",      pwm_init(PWM_TIM3, 1, 0u, 72000000u), PWM_ERR_PARAM);

    /* --- duty cycle --- */
    reset();
    pwm_init(PWM_TIM3, 1, 1000u, 72000000u);
    CHECK_EQ_HEX("50% -> CCR 18000",  pwm_set_duty(PWM_TIM3, 1, 500u), PWM_OK);
    CHECK_EQ_HEX("CCR1 = 18000",      mock_tim3.CCR[0], 18000u);
    pwm_set_duty(PWM_TIM3, 1, 0u);
    CHECK_EQ_HEX("0% -> CCR 0",       mock_tim3.CCR[0], 0u);
    pwm_set_duty(PWM_TIM3, 1, 1000u);
    CHECK_EQ_HEX("100% -> CCR > ARR (always high)", mock_tim3.CCR[0], 36000u);
    CHECK_EQ_HEX("duty 1001 rejected", pwm_set_duty(PWM_TIM3, 1, 1001u), PWM_ERR_PARAM);
    CHECK_EQ_HEX("uninitialised channel", pwm_set_duty(PWM_TIM3, 2, 500u), PWM_ERR_NOT_INIT);

    /* --- stop --- */
    pwm_init(PWM_TIM3, 2, 1000u, 72000000u);
    pwm_stop(PWM_TIM3, 1);
    CHECK_EQ_HEX("CH1 off, CH2 on",   mock_tim3.CCER, 0x10u);
    CHECK_EQ_HEX("timer still running", mock_tim3.CR1 & TIM_CR1_CEN, TIM_CR1_CEN);
    pwm_stop(PWM_TIM3, 2);
    CHECK_EQ_HEX("last channel stops timer", mock_tim3.CR1 & TIM_CR1_CEN, 0u);
    return check_summary();
}
