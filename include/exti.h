#ifndef EXTI_H
#define EXTI_H
#include <stdint.h>
#include "gpio.h"

typedef enum { EXTI_RISING = 0, EXTI_FALLING, EXTI_BOTH } exti_edge_t;

typedef enum {
    EXTI_OK = 0,
    EXTI_ERR_PARAM,
    EXTI_ERR_BUSY      /* this EXTI line is already in use (one port per pin number) */
} exti_status_t;

typedef void (*exti_callback_t)(uint8_t pin);

/* Routes pin <pin> of <port> to EXTI line <pin> and enables its interrupt.
 * The pin itself must be configured as an input with the GPIO driver first.
 * Only ONE port can drive a given line number: PA0 and PB0 both need line 0, so the
 * second request gets EXTI_ERR_BUSY. Callbacks run in interrupt context: keep them short. */
exti_status_t exti_init(gpio_port_t port, uint8_t pin, exti_edge_t edge, exti_callback_t callback);
exti_status_t exti_disable(uint8_t pin);
exti_status_t exti_software_trigger(uint8_t pin);   /* fire the line from software (self-test) */

void EXTI0_IRQHandler(void);
void EXTI1_IRQHandler(void);
void EXTI2_IRQHandler(void);
void EXTI3_IRQHandler(void);
void EXTI4_IRQHandler(void);
void EXTI9_5_IRQHandler(void);     /* lines 5..9 share one vector */
void EXTI15_10_IRQHandler(void);   /* lines 10..15 share one vector */
#endif
