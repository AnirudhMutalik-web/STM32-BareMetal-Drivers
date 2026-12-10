/* Hardware smoke test for the driver framework on a Blue Pill (STM32F103C8).
 *   PC13 (onboard LED, active low)  toggles every 500 ms (one blink per second)
 *   PA6  (TIM3 CH1)                 PWM LED, fades up and down   (LED + 330 ohm to GND)
 *   PA9  (USART1 TX) / PA10 (RX)    prints a line every second, echoes bytes back
 * Exercises: rcc, systick, gpio, pwm, uart. */
#include <stdint.h>
#include <stddef.h>
#include "rcc.h"
#include "systick.h"
#include "gpio.h"
#include "pwm.h"
#include "uart.h"

static void print(const char *s)
{
    size_t n = 0;
    while (s[n] != '\0') n++;
    (void)uart_write(UART_1, (const uint8_t *)s, n);
}

int main(void)
{
    /* If the crystal does not start, rcc_init_72mhz() leaves the chip on the internal 8 MHz clock. */
    uint32_t hz = (rcc_init_72mhz() == RCC_OK) ? SYSCLK_HZ : 8000000u;
    (void)systick_init(hz, 1000u);

    /* Start the USART before switching its TX pin to the alternate function, so the line never glitches. */
    (void)uart_init(UART_1, 115200u, hz);       /* USART1 sits on APB2 = SYSCLK */
    (void)gpio_init(GPIO_PORT_C, 13, GPIO_MODE_OUTPUT_PP, GPIO_SPEED_2MHZ);
    (void)gpio_init(GPIO_PORT_A, 6,  GPIO_MODE_AF_PP,     GPIO_SPEED_50MHZ);
    (void)gpio_init(GPIO_PORT_A, 9,  GPIO_MODE_AF_PP,     GPIO_SPEED_50MHZ);
    (void)gpio_init(GPIO_PORT_A, 10, GPIO_MODE_INPUT_FLOATING, GPIO_SPEED_2MHZ);

    (void)pwm_init(PWM_TIM3, 1, 1000u, hz);     /* 1 kHz; timer clock equals SYSCLK with APB1 at /2 */

    print(hz == SYSCLK_HZ ? "boot: 72 MHz clock OK\r\n" : "boot: crystal failed, running at 8 MHz\r\n");

    uint32_t t_led = systick_ticks(), t_fade = t_led, t_msg = t_led;
    uint16_t duty = 0u;
    int dir = 1;
    uint32_t seconds = 0u;

    for (;;) {
        if (systick_elapsed(t_led) >= 500u) { t_led += 500u; (void)gpio_toggle(GPIO_PORT_C, 13); }

        if (systick_elapsed(t_fade) >= 10u) {
            t_fade += 10u;
            if (dir > 0) { duty += 10u; if (duty >= 1000u) { duty = 1000u; dir = -1; } }
            else         { duty = (duty >= 10u) ? (uint16_t)(duty - 10u) : 0u; if (duty == 0u) dir = 1; }
            (void)pwm_set_duty(PWM_TIM3, 1, duty);
        }

        if (systick_elapsed(t_msg) >= 1000u) {
            t_msg += 1000u;
            seconds++;
            char line[] = "alive 0000 s\r\n";
            line[6] = (char)('0' + (seconds / 1000u) % 10u);
            line[7] = (char)('0' + (seconds / 100u) % 10u);
            line[8] = (char)('0' + (seconds / 10u) % 10u);
            line[9] = (char)('0' + seconds % 10u);
            print(line);
        }

        uint8_t b;
        while (uart_read_byte(UART_1, &b) == UART_OK) (void)uart_write_byte(UART_1, b);   /* echo */
    }
}
