#include "exti.h"
#include "stm32f103_regs.h"

#define LINE_COUNT 16u

static exti_callback_t callbacks[LINE_COUNT];

/* NVIC vector number for each EXTI line (RM0008 table 63) */
static uint32_t line_irqn(uint8_t pin)
{
    if (pin <= 4u) return 6u + pin;       /* EXTI0..EXTI4  = 6..10 */
    if (pin <= 9u) return 23u;            /* EXTI9_5       = 23    */
    return 40u;                           /* EXTI15_10     = 40    */
}

exti_status_t exti_init(gpio_port_t port, uint8_t pin, exti_edge_t edge, exti_callback_t callback)
{
    if (port >= GPIO_PORT_COUNT || pin >= LINE_COUNT || callback == 0 || edge > EXTI_BOTH)
        return EXTI_ERR_PARAM;

    uint32_t bit = 1u << pin;
    if (EXTI->IMR & bit) return EXTI_ERR_BUSY;

    RCC->APB2ENR |= RCC_APB2ENR_AFIOEN;

    uint32_t shift = (uint32_t)(pin & 3u) * 4u;
    uint32_t idx   = (uint32_t)pin >> 2;
    AFIO->EXTICR[idx] = (AFIO->EXTICR[idx] & ~(0xFu << shift)) | ((uint32_t)port << shift);

    if (edge == EXTI_RISING  || edge == EXTI_BOTH) EXTI->RTSR |= bit; else EXTI->RTSR &= ~bit;
    if (edge == EXTI_FALLING || edge == EXTI_BOTH) EXTI->FTSR |= bit; else EXTI->FTSR &= ~bit;

    EXTI->PR = bit;                       /* drop any stale pending edge before unmasking */
    callbacks[pin] = callback;
    EXTI->IMR |= bit;

    uint32_t irqn = line_irqn(pin);
    NVIC->ISER[irqn >> 5] = 1u << (irqn & 31u);
    return EXTI_OK;
}

exti_status_t exti_disable(uint8_t pin)
{
    if (pin >= LINE_COUNT) return EXTI_ERR_PARAM;
    uint32_t bit = 1u << pin;
    EXTI->IMR &= ~bit;
    EXTI->PR = bit;
    callbacks[pin] = 0;
    return EXTI_OK;
}

exti_status_t exti_software_trigger(uint8_t pin)
{
    if (pin >= LINE_COUNT) return EXTI_ERR_PARAM;
    EXTI->SWIER |= 1u << pin;
    return EXTI_OK;
}

static void dispatch(uint8_t first, uint8_t last)
{
    uint32_t pending = EXTI->PR & EXTI->IMR;
    for (uint8_t pin = first; pin <= last; pin++) {
        uint32_t bit = 1u << pin;
        if (pending & bit) {
            EXTI->PR = bit;               /* write 1 to clear, BEFORE the callback so a new edge is not lost */
            if (callbacks[pin] != 0) callbacks[pin](pin);
        }
    }
}

void EXTI0_IRQHandler(void)     { dispatch(0u, 0u); }
void EXTI1_IRQHandler(void)     { dispatch(1u, 1u); }
void EXTI2_IRQHandler(void)     { dispatch(2u, 2u); }
void EXTI3_IRQHandler(void)     { dispatch(3u, 3u); }
void EXTI4_IRQHandler(void)     { dispatch(4u, 4u); }
void EXTI9_5_IRQHandler(void)   { dispatch(5u, 9u); }
void EXTI15_10_IRQHandler(void) { dispatch(10u, 15u); }
