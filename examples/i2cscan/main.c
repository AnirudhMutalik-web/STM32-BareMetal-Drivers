/* Hardware test: I2C1 bus scan (STM32F103 Blue Pill).
 *
 * Wiring: PB6 = SCL, PB7 = SDA. One 4.7 k to 10 k resistor from PB6 to 3.3 V and another from PB7 to 3.3 V.
 * With nothing else on the bus, every address should answer "no" (NACK). If a module is connected
 * (SCL to PB6, SDA to PB7, VCC to 3.3 V, GND to GND), its address is listed as found.
 * Console: USART1 at 115200 on PA9/PA10. Type r to scan again.
 *
 * PASS means all 112 addresses (0x08 to 0x77) finished with either an answer or a NACK, so the start
 * condition, address byte, NACK detection, STOP and the timeouts all worked on real hardware.
 * Any address that ends in a timeout or "bus busy" counts as an error and gives FAIL. */
#include <stdint.h>
#include <stddef.h>
#include "rcc.h"
#include "systick.h"
#include "gpio.h"
#include "uart.h"
#include "i2c.h"

#define ADDR_FIRST  0x08u
#define ADDR_LAST   0x77u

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

static void put_hex2(uint32_t v)
{
    static const char digits[] = "0123456789ABCDEF";
    char b[5];
    b[0] = '0'; b[1] = 'x';
    b[2] = digits[(v >> 4) & 0xFu];
    b[3] = digits[v & 0xFu];
    b[4] = '\0';
    put(b);
}

static void scan(uint32_t pclk1)
{
    uint8_t scl = 0u, sda = 0u;

    /* Idle levels first: with pull-ups fitted both lines must read 1. */
    (void)gpio_init(GPIO_PORT_B, 6, GPIO_MODE_INPUT_FLOATING, GPIO_SPEED_2MHZ);
    (void)gpio_init(GPIO_PORT_B, 7, GPIO_MODE_INPUT_FLOATING, GPIO_SPEED_2MHZ);
    for (volatile uint32_t d = 0u; d < 100000u; d++) { }
    (void)gpio_read(GPIO_PORT_B, 6, &scl);
    (void)gpio_read(GPIO_PORT_B, 7, &sda);
    put("idle levels: SCL=");  put_uint(scl);
    put(", SDA=");             put_uint(sda);
    put(scl && sda ? " (pull-ups OK)\r\n" : " (a line is low: check the pull-up resistors and wiring)\r\n");

    (void)gpio_init(GPIO_PORT_B, 6, GPIO_MODE_AF_OD, GPIO_SPEED_50MHZ);
    (void)gpio_init(GPIO_PORT_B, 7, GPIO_MODE_AF_OD, GPIO_SPEED_50MHZ);
    if (i2c_init(I2C_1, pclk1, 100000u) != I2C_OK) {
        put("[FAIL] i2c_init rejected the clock settings\r\n");
        return;
    }

    uint32_t found = 0u, nack = 0u, errors = 0u;
    put("scanning 0x08 to 0x77 ...\r\n");
    for (uint32_t a = ADDR_FIRST; a <= ADDR_LAST; a++) {
        i2c_status_t st = i2c_write(I2C_1, (uint8_t)a, 0, 0u);
        if (st == I2C_OK) {
            found++;
            put("  found device at "); put_hex2(a); put("\r\n");
        } else if (st == I2C_ERR_NACK) {
            nack++;
        } else {
            errors++;
            put("  error at "); put_hex2(a);
            put(st == I2C_ERR_BUSY ? " (bus busy)\r\n" : " (timeout)\r\n");
        }
    }

    put(errors == 0u ? "[PASS] " : "[FAIL] ");
    put("112 addresses probed: "); put_uint(found); put(" answered, ");
    put_uint(nack); put(" NACK, "); put_uint(errors); put(" errors\r\n");
    put("Type r to scan again.\r\n");
}

int main(void)
{
    uint32_t hz = (rcc_init_72mhz() == RCC_OK) ? SYSCLK_HZ : 8000000u;
    (void)systick_init(hz, 1000u);
    uint32_t pclk1 = (hz == SYSCLK_HZ) ? 36000000u : 8000000u;

    /* Start the USART before switching its TX pin to the alternate function, so the line never glitches. */
    (void)uart_init(UART_1, 115200u, hz);
    (void)gpio_init(GPIO_PORT_A, 9,  GPIO_MODE_AF_PP, GPIO_SPEED_50MHZ);
    (void)gpio_init(GPIO_PORT_A, 10, GPIO_MODE_INPUT_FLOATING, GPIO_SPEED_2MHZ);

    put(hz == SYSCLK_HZ ? "\r\nboot: 72 MHz clock OK\r\n" : "\r\nboot: crystal failed, 8 MHz\r\n");
    put("I2C1 bus scan: SCL = PB6, SDA = PB7, pull-ups to 3.3 V\r\n");
    scan(pclk1);

    for (;;) {
        uint8_t b;
        if (uart_read_byte(UART_1, &b) == UART_OK && (b == 'r' || b == 'R')) {
            put("\r\n");
            scan(pclk1);
        }
    }
}
