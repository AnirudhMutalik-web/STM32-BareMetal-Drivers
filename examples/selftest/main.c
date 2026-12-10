/* Hardware self-test for the driver framework (STM32F103 Blue Pill, USART1 console at 115200).
 *
 * Wires needed (jumper wires between header pins):
 *   PB15 -> PB14   SPI2 loopback  (MOSI to MISO)
 *   PA2  -> PA3    USART2 loopback (TX to RX)
 *   PA6  -> PA7    PWM output into an EXTI input
 * ADC needs no wire (internal temperature sensor and Vrefint).
 *
 * Each test prints PASS or FAIL with the measured values. Type 'r' in the terminal to run them again.
 * The PC13 LED blinks slowly when everything passed and fast when something failed. */
#include <stdint.h>
#include <stddef.h>
#include "rcc.h"
#include "systick.h"
#include "gpio.h"
#include "pwm.h"
#include "uart.h"
#include "exti.h"
#include "adc.h"
#define VREFINT_MV 1070u  /* this board; ST typical 1200, assumes VDDA = 3.3 V */
#include "spi.h"

static uint32_t g_hz;
static int g_pass, g_fail;
static volatile uint32_t g_edges;

/* ---- tiny console helpers ---- */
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

static void put_tenths(int32_t v)          /* prints v / 10 with one decimal, e.g. 253 -> 25.3 */
{
    if (v < 0) { put("-"); v = -v; }
    put_uint((uint32_t)v / 10u);
    put(".");
    put_uint((uint32_t)v % 10u);
}

static void report(const char *name, int ok)
{
    put(ok ? "[PASS] " : "[FAIL] ");
    put(name);
    if (ok) g_pass++; else g_fail++;
}

/* ---- tests ---- */
static void test_adc(void)
{
    uint16_t v = 0u;
    int ok = (adc_init() == ADC_OK) && (adc_calibrate() == ADC_OK);
    ok = ok && (adc_set_sample_time(16u, ADC_SAMPLETIME_239_5) == ADC_OK)
            && (adc_set_sample_time(17u, ADC_SAMPLETIME_239_5) == ADC_OK);
    uint32_t sum_ref = 0u, sum_t = 0u;
    if (ok) {
        (void)adc_read(17u, &v);                      /* first read wakes the sensor; discard it */
        systick_delay(2u);
        for (int i = 0; i < 16; i++) {
            ok = ok && (adc_read(17u, &v) == ADC_OK); sum_ref += v;
            ok = ok && (adc_read(16u, &v) == ADC_OK); sum_t   += v;
        }
    }
    uint32_t ref = sum_ref / 16u, t = sum_t / 16u;
    if (!ok || ref == 0u) { report("ADC", 0); put(" - conversion or calibration error\r\n"); return; }

    uint32_t vdda_mv  = (VREFINT_MV * 4095u) / ref;                    /* VREFINT_MV set above for this board */
    uint32_t vsense   = (t * vdda_mv) / 4095u;
    int32_t  temp_x10 = 250 + ((1430 - (int32_t)vsense) * 100) / 43;   /* 25 C at 1.43 V, 4.3 mV per C */

    int plausible = (vdda_mv >= 2900u && vdda_mv <= 3600u) && (temp_x10 > -100 && temp_x10 < 850);
    report("ADC", plausible);
    put(" - VDDA "); put_uint(vdda_mv); put(" mV, chip temperature "); put_tenths(temp_x10); put(" C\r\n");
}

static void test_spi_loopback(void)
{
    (void)gpio_init(GPIO_PORT_B, 13, GPIO_MODE_AF_PP, GPIO_SPEED_50MHZ);              /* SCK  */
    (void)gpio_init(GPIO_PORT_B, 14, GPIO_MODE_INPUT_PULLDOWN, GPIO_SPEED_2MHZ);       /* MISO */
    (void)gpio_init(GPIO_PORT_B, 15, GPIO_MODE_AF_PP, GPIO_SPEED_50MHZ);              /* MOSI */
    (void)spi_init(SPI_2, SPI_MODE_0, SPI_DIV_64);

    const uint8_t tx[8] = { 0x00u, 0xFFu, 0xA5u, 0x5Au, 0x01u, 0x80u, 0x3Cu, 0xC3u };
    uint8_t rx[8] = { 0u };
    int ok = (spi_transfer(SPI_2, tx, rx, 8u) == SPI_OK);
    uint32_t bad = 0u;
    for (size_t i = 0u; i < 8u; i++) if (rx[i] != tx[i]) bad++;
    ok = ok && (bad == 0u);
    report("SPI2 loopback", ok);
    if (ok) put(" - 8/8 bytes matched\r\n");
    else  { put(" - "); put_uint(bad); put(" of 8 bytes wrong (is PB15 wired to PB14?)\r\n"); }
}

static void test_uart2_loopback(void)
{
    (void)gpio_init(GPIO_PORT_A, 2, GPIO_MODE_AF_PP, GPIO_SPEED_50MHZ);
    (void)gpio_init(GPIO_PORT_A, 3, GPIO_MODE_INPUT_PULLUP, GPIO_SPEED_2MHZ);
    (void)uart_init(UART_2, 115200u, g_hz / 2u);                      /* USART2 is on APB1 = SYSCLK / 2 */

    uint8_t b;
    while (uart_read_byte(UART_2, &b) == UART_OK) { }                 /* drop anything stale */

    const uint8_t msg[8] = { 'S', 'E', 'L', 'F', 'T', 'E', 'S', 'T' };
    int ok = (uart_write(UART_2, msg, 8u) == UART_OK);
    uint32_t t0 = systick_ticks();
    while (uart_available(UART_2) < 8u && systick_elapsed(t0) < 100u) { }

    uint32_t bad = 0u, got = uart_available(UART_2);
    for (size_t i = 0u; i < 8u; i++) {
        if (uart_read_byte(UART_2, &b) != UART_OK || b != msg[i]) bad++;
    }
    uart_stats_t st;
    (void)uart_get_stats(UART_2, &st);
    ok = ok && (got >= 8u) && (bad == 0u) && (st.overrun + st.framing + st.noise + st.parity == 0u);
    report("USART2 loopback", ok);
    if (ok) put(" - 8/8 bytes matched, no line errors\r\n");
    else  { put(" - received "); put_uint(got); put(" of 8 bytes (is PA2 wired to PA3?)\r\n"); }
}

static void on_edge(uint8_t pin) { (void)pin; g_edges++; }

static void test_pwm_exti(void)
{
    (void)gpio_init(GPIO_PORT_A, 6, GPIO_MODE_AF_PP, GPIO_SPEED_50MHZ);
    (void)gpio_init(GPIO_PORT_A, 7, GPIO_MODE_INPUT_PULLDOWN, GPIO_SPEED_2MHZ);

    (void)exti_disable(7u);
    g_edges = 0u;
    int ok = (exti_init(GPIO_PORT_A, 7, EXTI_RISING, on_edge) == EXTI_OK)
          && (pwm_init(PWM_TIM3, 1, 1000u, g_hz) == PWM_OK)
          && (pwm_set_duty(PWM_TIM3, 1, 500u) == PWM_OK);
    systick_delay(50u);                                               /* let the output settle */
    g_edges = 0u;
    systick_delay(1000u);
    uint32_t edges = g_edges;
    (void)exti_disable(7u);
    (void)pwm_stop(PWM_TIM3, 1);

    ok = ok && (edges >= 990u && edges <= 1010u);
    report("PWM -> EXTI", ok);
    put(" - counted "); put_uint(edges); put(" rising edges in 1000 ms (expected 1000)");
    if (!ok && edges == 0u) put(" - is PA6 wired to PA7?");
    put("\r\n");
}

static void run_all(void)
{
    g_pass = 0; g_fail = 0;
    put("\r\n--- self-test start ---\r\n");
    test_adc();
    test_spi_loopback();
    test_uart2_loopback();
    test_pwm_exti();
    put("--- result: "); put_uint((uint32_t)g_pass); put(" passed, "); put_uint((uint32_t)g_fail);
    put(" failed ---\r\nType r to run again.\r\n");
}

int main(void)
{
    int clock_ok = (rcc_init_72mhz() == RCC_OK);
    g_hz = clock_ok ? SYSCLK_HZ : 8000000u;
    (void)systick_init(g_hz, 1000u);

    /* Start the USART before switching the TX pin to its alternate function, so the line never glitches. */
    (void)uart_init(UART_1, 115200u, g_hz);
    (void)gpio_init(GPIO_PORT_A, 9,  GPIO_MODE_AF_PP, GPIO_SPEED_50MHZ);
    (void)gpio_init(GPIO_PORT_A, 10, GPIO_MODE_INPUT_FLOATING, GPIO_SPEED_2MHZ);
    (void)gpio_init(GPIO_PORT_C, 13, GPIO_MODE_OUTPUT_PP, GPIO_SPEED_2MHZ);

    put(clock_ok ? "\r\nboot: 72 MHz clock OK\r\n" : "\r\nboot: crystal failed, 8 MHz - results unreliable\r\n");
    put("wires: PB15-PB14 (SPI2), PA2-PA3 (USART2), PA6-PA7 (PWM to EXTI)\r\n");
    run_all();

    uint32_t t = systick_ticks();
    for (;;) {
        uint32_t half = (g_fail == 0) ? 500u : 100u;
        if (systick_elapsed(t) >= half) { t += half; (void)gpio_toggle(GPIO_PORT_C, 13); }
        uint8_t b;
        while (uart_read_byte(UART_1, &b) == UART_OK) { if (b == 'r' || b == 'R') run_all(); }
    }
}
