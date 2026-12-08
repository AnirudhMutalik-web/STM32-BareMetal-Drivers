#include <string.h>
#include "exti.h"
#include "stm32f103_regs.h"
#include "check.h"

static int calls;
static uint8_t last_pin;
static uint8_t order[8];
static void cb(uint8_t pin) { last_pin = pin; if (calls < 8) order[calls] = pin; calls++; }

static void reset(void)
{
    for (uint8_t p = 0; p < 16; p++) { mock_exti.IMR |= 1u << p; exti_disable(p); }  /* clear driver state */
    memset(&mock_exti, 0, sizeof mock_exti);
    memset(&mock_afio, 0, sizeof mock_afio);
    memset(&mock_rcc,  0, sizeof mock_rcc);
    memset(&mock_nvic, 0, sizeof mock_nvic);
    calls = 0; last_pin = 0xFF; memset(order, 0xFF, sizeof order);
}

int main(void)
{
    /* --- routing and edge selection --- */
    reset();
    CHECK_EQ_HEX("PA0 rising OK",        exti_init(GPIO_PORT_A, 0, EXTI_RISING, cb), EXTI_OK);
    CHECK_EQ_HEX("AFIO clock enabled",   mock_rcc.APB2ENR, RCC_APB2ENR_AFIOEN);
    CHECK_EQ_HEX("line 0 -> port A",     mock_afio.EXTICR[0] & 0xFu, 0u);
    CHECK_EQ_HEX("rising bit set",       mock_exti.RTSR, 1u);
    CHECK_EQ_HEX("falling bit clear",    mock_exti.FTSR, 0u);
    CHECK_EQ_HEX("line 0 unmasked",      mock_exti.IMR, 1u);
    CHECK_EQ_HEX("NVIC IRQ6 enabled",    mock_nvic.ISER[0], 1u << 6);

    reset();
    exti_init(GPIO_PORT_B, 5, EXTI_FALLING, cb);
    CHECK_EQ_HEX("line 5 -> port B (EXTICR1 nibble 1)", mock_afio.EXTICR[1], 0x10u);
    CHECK_EQ_HEX("PB5 falling only",     (mock_exti.FTSR << 1) | mock_exti.RTSR, 1u << 6);
    CHECK_EQ_HEX("NVIC IRQ23 (EXTI9_5)", mock_nvic.ISER[0], 1u << 23);

    reset();
    exti_init(GPIO_PORT_C, 13, EXTI_BOTH, cb);
    CHECK_EQ_HEX("line 13 -> port C (EXTICR3 nibble 1)", mock_afio.EXTICR[3], 0x20u);
    CHECK_EQ_HEX("both edges: RTSR",     mock_exti.RTSR, 1u << 13);
    CHECK_EQ_HEX("both edges: FTSR",     mock_exti.FTSR, 1u << 13);
    CHECK_EQ_HEX("NVIC IRQ40 (EXTI15_10)", mock_nvic.ISER[1], 1u << 8);

    reset();
    mock_afio.EXTICR[0] = 0x4321u;
    exti_init(GPIO_PORT_C, 2, EXTI_RISING, cb);
    CHECK_EQ_HEX("other EXTICR nibbles kept", mock_afio.EXTICR[0], 0x4221u);

    reset();
    mock_exti.RTSR = 1u << 4;                    /* switching edge from rising to falling must clear the old bit */
    exti_init(GPIO_PORT_A, 4, EXTI_FALLING, cb);
    CHECK_EQ_HEX("old rising bit cleared", mock_exti.RTSR & (1u << 4), 0u);

    /* --- one port per line --- */
    reset();
    exti_init(GPIO_PORT_A, 0, EXTI_RISING, cb);
    CHECK_EQ_HEX("PB0 refused while PA0 owns line 0", exti_init(GPIO_PORT_B, 0, EXTI_RISING, cb), EXTI_ERR_BUSY);
    CHECK_EQ_HEX("route unchanged after refusal", mock_afio.EXTICR[0] & 0xFu, 0u);
    exti_disable(0);
    CHECK_EQ_HEX("line 0 masked after disable", mock_exti.IMR & 1u, 0u);
    CHECK_EQ_HEX("PB0 accepted after disable", exti_init(GPIO_PORT_B, 0, EXTI_RISING, cb), EXTI_OK);
    CHECK_EQ_HEX("line 0 -> port B now", mock_afio.EXTICR[0] & 0xFu, 1u);

    CHECK_EQ_HEX("pin 16 rejected",   exti_init(GPIO_PORT_A, 16, EXTI_RISING, cb), EXTI_ERR_PARAM);
    CHECK_EQ_HEX("bad port rejected", exti_init(GPIO_PORT_COUNT, 1, EXTI_RISING, cb), EXTI_ERR_PARAM);
    CHECK_EQ_HEX("null callback rejected", exti_init(GPIO_PORT_A, 1, EXTI_RISING, 0), EXTI_ERR_PARAM);
    CHECK_EQ_HEX("bad edge rejected", exti_init(GPIO_PORT_A, 1, (exti_edge_t)9, cb), EXTI_ERR_PARAM);
    CHECK_EQ_HEX("disable bad pin rejected", exti_disable(16), EXTI_ERR_PARAM);

    /* --- interrupt dispatch --- */
    reset();
    exti_init(GPIO_PORT_A, 0, EXTI_RISING, cb);
    mock_exti.PR = 1u << 0;
    EXTI0_IRQHandler();
    CHECK_EQ_HEX("callback ran once",   calls, 1);
    CHECK_EQ_HEX("callback got pin 0",  last_pin, 0u);
    CHECK_EQ_HEX("pending cleared by writing 1", mock_exti.PR, 1u << 0);

    reset();
    mock_exti.PR = 1u << 1;                       /* pending, but line 1 never enabled */
    EXTI1_IRQHandler();
    CHECK_EQ_HEX("masked line ignored", calls, 0);

    reset();
    exti_init(GPIO_PORT_A, 5, EXTI_RISING, cb);
    exti_init(GPIO_PORT_A, 7, EXTI_RISING, cb);
    exti_init(GPIO_PORT_A, 10, EXTI_RISING, cb);
    mock_exti.PR = (1u << 5) | (1u << 7) | (1u << 10);
    EXTI9_5_IRQHandler();
    CHECK_EQ_HEX("shared vector served 2 lines", calls, 2);
    CHECK_EQ_HEX("served in order: 5", order[0], 5u);
    CHECK_EQ_HEX("served in order: 7", order[1], 7u);
    CHECK_EQ_HEX("line 10 left for its own vector", calls, 2);
    mock_exti.PR = 1u << 10;                      /* real PR is write-1-to-clear, so line 10 would still be pending */
    EXTI15_10_IRQHandler();
    CHECK_EQ_HEX("EXTI15_10 serves line 10", order[2], 10u);

    /* --- software trigger --- */
    reset();
    CHECK_EQ_HEX("software trigger OK", exti_software_trigger(3), EXTI_OK);
    CHECK_EQ_HEX("SWIER bit 3 set",     mock_exti.SWIER, 1u << 3);
    CHECK_EQ_HEX("trigger bad pin rejected", exti_software_trigger(16), EXTI_ERR_PARAM);
    return check_summary();
}
