/* Hardware test: GPIO button read (polling) and debounced EXTI interrupt (STM32F103 Blue Pill).
 *
 * Wiring: a push button between PA0 and GND. No external resistor: PA0 uses the internal pull-up,
 * so the pin reads 1 when open and 0 when pressed. Without a button, touch a wire from PA0 to GND.
 * Console: USART1 at 115200 on PA9/PA10. The PC13 LED lights while the button is held.
 *
 * Two independent counters, both expected to reach the same number:
 *   polling   samples PA0 every 1 ms; a level change counts only after it has held for 20 ms
 *   interrupt EXTI0 fires on both edges and timestamps them; the new state is accepted only after the
 *             line has been quiet for 20 ms, then the pin level decides press or release
 * "raw edges" counts every edge the interrupt saw, so it shows how much the contacts bounce.
 * After 10 presses it prints PASS if both counters are exactly 10. Type r to run again. */
#include <stdint.h>
#include <stddef.h>
#include "rcc.h"
#include "systick.h"
#include "gpio.h"
#include "uart.h"
#include "exti.h"

#define TARGET_PRESSES  10u
#define DEBOUNCE_MS     20u
#define QUIET_MS        100u    /* wait this long after the last edge before reporting */

static volatile uint32_t g_raw_edges;
static volatile uint32_t g_irq_presses;
static volatile uint32_t g_last_edge;
static volatile uint8_t  g_irq_pressed;
static volatile uint8_t  g_edge_pending;

static void put(const char *s)
{
    size_t n = 0u;
    while (s[n] != '\0') n++;
    (void)uart_write(UART_1, (const uint8_t *)s, n);
}

static void put_uint(uint32_t v)
{
    char b[11];
    uint32_t i = 10u;
    b[i] = '\0';
    do { i--; b[i] = (char)('0' + (v % 10u)); v /= 10u; } while (v != 0u);
    put(&b[i]);
}

/* Runs in interrupt context on every rising and falling edge of PA0: just timestamp it. */
static void on_button_edge(uint8_t pin)
{
    (void)pin;
    g_last_edge = systick_ticks();
    g_raw_edges++;
    g_edge_pending = 1u;
}

static void reset_counters(void)
{
    g_raw_edges = 0u;
    g_irq_presses = 0u;
    g_irq_pressed = 0u;
    g_edge_pending = 0u;
    g_last_edge = systick_ticks();
}

int main(void)
{
    uint32_t hz = (rcc_init_72mhz() == RCC_OK) ? SYSCLK_HZ : 8000000u;
    (void)systick_init(hz, 1000u);

    /* Start the USART before switching its TX pin to the alternate function, so the line never glitches. */
    (void)uart_init(UART_1, 115200u, hz);
    (void)gpio_init(GPIO_PORT_A, 9,  GPIO_MODE_AF_PP, GPIO_SPEED_50MHZ);
    (void)gpio_init(GPIO_PORT_A, 10, GPIO_MODE_INPUT_FLOATING, GPIO_SPEED_2MHZ);
    (void)gpio_init(GPIO_PORT_C, 13, GPIO_MODE_OUTPUT_PP, GPIO_SPEED_2MHZ);
    (void)gpio_write(GPIO_PORT_C, 13, 1);       /* LED off (active low) */
    (void)gpio_init(GPIO_PORT_A, 0,  GPIO_MODE_INPUT_PULLUP, GPIO_SPEED_2MHZ);

    put(hz == SYSCLK_HZ ? "\r\nboot: 72 MHz clock OK\r\n" : "\r\nboot: crystal failed, 8 MHz\r\n");
    put("button test: PA0 to GND, press 10 times (type r to restart)\r\n");

    reset_counters();
    if (exti_init(GPIO_PORT_A, 0, EXTI_BOTH, on_button_edge) != EXTI_OK) {
        put("[FAIL] could not set up EXTI0\r\n");
        for (;;) { }
    }

    uint32_t poll_presses = 0u;
    uint8_t  stable = 1u;                       /* debounced level, 1 = released */
    uint8_t  candidate = 1u;
    uint32_t held = 0u;                         /* consecutive samples equal to candidate */
    uint32_t t_sample = systick_ticks();
    int done = 0;

    for (;;) {
        uint8_t b;
        while (uart_read_byte(UART_1, &b) == UART_OK) {
            if (b == 'r' || b == 'R') {
                poll_presses = 0u; done = 0; reset_counters();
                put("\r\nrestarted, press 10 times\r\n");
            }
        }

        if (systick_elapsed(t_sample) < 1u) continue;
        t_sample += 1u;

        uint8_t level = 1u;
        (void)gpio_read(GPIO_PORT_A, 0, &level);
        if (level == candidate) {
            if (held < DEBOUNCE_MS) held++;
            if (held >= DEBOUNCE_MS && stable != candidate) {
                stable = candidate;
                (void)gpio_write(GPIO_PORT_C, 13, stable);   /* 0 = LED on while held */
                if (stable == 0u && !done) {
                    poll_presses++;
                    put("press "); put_uint(poll_presses); put("\r\n");
                }
            }
        } else {
            candidate = level;
            held = 0u;
        }

        /* Interrupt path: once the line has been quiet for DEBOUNCE_MS after the last edge, read the level. */
        if (g_edge_pending && systick_elapsed(g_last_edge) >= DEBOUNCE_MS) {
            g_edge_pending = 0u;
            uint8_t pin_level = 1u;
            (void)gpio_read(GPIO_PORT_A, 0, &pin_level);
            uint8_t pressed = (pin_level == 0u) ? 1u : 0u;      /* pull-up: low means pressed */
            if (pressed && !g_irq_pressed) g_irq_presses++;
            g_irq_pressed = pressed;
        }

        /* Report once enough presses were seen, the button is released and the line has been quiet. */
        if (!done && poll_presses >= TARGET_PRESSES && stable == 1u
            && systick_elapsed(g_last_edge) >= QUIET_MS) {
            done = 1;
            uint32_t raw = g_raw_edges, irq = g_irq_presses;
            int ok = (poll_presses == TARGET_PRESSES) && (irq == TARGET_PRESSES);
            put(ok ? "[PASS] " : "[FAIL] ");
            put("polling counted "); put_uint(poll_presses);
            put(", interrupt counted "); put_uint(irq);
            put(" (expected 10), raw edges "); put_uint(raw);
            put(" (a clean button gives 20)\r\nType r to run again.\r\n");
        }
    }
}
