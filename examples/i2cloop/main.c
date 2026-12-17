/* Hardware test: I2C loopback on one Blue Pill (STM32F103). I2C1 is the master under test (the driver),
 * I2C2 is set up as a slave at address 0x42 and answers from an interrupt handler. Both sit on the same
 * two wires, so the real I2C signalling, ACK/NACK and the 1, 2 and 3+ byte read sequences are exercised.
 *
 * Wiring (breadboard, with the two pull-ups already there):
 *   PB6 (I2C1 SCL) and PB10 (I2C2 SCL) on the same breadboard row, with one 4.7 k to 10 k pull-up to 3.3 V
 *   PB7 (I2C1 SDA) and PB11 (I2C2 SDA) on the same breadboard row, with the other pull-up to 3.3 V
 *
 * Slave behaviour: bytes written to it are stored; when read, it returns 0xA0, 0xA1, 0xA2, ...
 * Console: USART1 at 115200 on PA9/PA10. Type r to run again.
 *
 * Note: this is a loopback test. The slave is this program's own code, not an independent device, so it
 * proves the master driver against real signalling but is not the same as reading a real sensor. */
#include <stdint.h>
#include <stddef.h>
#include "rcc.h"
#include "systick.h"
#include "gpio.h"
#include "uart.h"
#include "i2c.h"
#include "stm32f103_regs.h"

#define SLAVE_ADDR      0x42u
#define OTHER_ADDR      0x43u
#define SR1_STOPF       (1u << 4)
#define SR2_TRA         (1u << 2)
#define CR2_ITEVTEN     (1u << 9)
#define CR2_ITBUFEN     (1u << 10)
#define OAR1_BIT14      (1u << 14)      /* must be kept at 1 (RM0008) */
#define I2C2_EV_IRQN    33u
#define RX_MAX          8u

static volatile uint8_t  s_rx[RX_MAX];
static volatile uint32_t s_rx_count;
static volatile uint32_t s_tx_idx;
static volatile uint8_t  s_is_tx;
static volatile uint8_t  s_done;

/* I2C2 slave: runs in interrupt context, so the master's polled code can run while the slave answers. */
void I2C2_EV_IRQHandler(void)
{
    uint32_t sr1 = I2C2->SR1;

    if (sr1 & I2C_SR1_ADDR) {
        uint32_t sr2 = I2C2->SR2;               /* reading SR1 then SR2 clears ADDR */
        s_is_tx = (sr2 & SR2_TRA) ? 1u : 0u;
        s_tx_idx = 0u;
        if (!s_is_tx) s_rx_count = 0u;
        s_done = 0u;
        I2C2->CR2 |= CR2_ITBUFEN;
        sr1 = I2C2->SR1;
    }
    if (sr1 & I2C_SR1_RXNE) {
        uint8_t d = (uint8_t)I2C2->DR;
        if (s_rx_count < RX_MAX) s_rx[s_rx_count] = d;
        s_rx_count++;
    } else if ((sr1 & I2C_SR1_TXE) && s_is_tx && !(sr1 & I2C_SR1_AF)) {
        I2C2->DR = (uint8_t)(0xA0u + s_tx_idx);
        s_tx_idx++;
    }
    if (sr1 & SR1_STOPF) {                      /* master finished writing to us */
        (void)I2C2->SR1;
        I2C2->CR1 |= I2C_CR1_PE;                /* write to CR1 clears STOPF */
        I2C2->CR2 &= ~CR2_ITBUFEN;
        s_done = 1u;
    }
    if (sr1 & I2C_SR1_AF) {                     /* master NACKed our last byte: read is over */
        I2C2->SR1 &= ~I2C_SR1_AF;
        I2C2->CR2 &= ~CR2_ITBUFEN;
        s_done = 1u;
    }
}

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

static i2c_status_t slave_init(uint32_t pclk1)
{
    uint16_t f = 0u, c = 0u, t = 0u;
    if (i2c_calc_timing(pclk1, 100000u, &f, &c, &t) != I2C_OK) return I2C_ERR_PARAM;
    RCC->APB1ENR |= RCC_APB1ENR_I2C2EN;
    I2C2->CR1   = I2C_CR1_SWRST;
    I2C2->CR1   = 0u;
    I2C2->CR2   = (uint32_t)f | CR2_ITEVTEN;
    I2C2->CCR   = c;
    I2C2->TRISE = t;
    I2C2->OAR1  = (SLAVE_ADDR << 1) | OAR1_BIT14;
    I2C2->CR1   = I2C_CR1_PE | I2C_CR1_ACK;
    NVIC->ISER[I2C2_EV_IRQN >> 5] = 1u << (I2C2_EV_IRQN & 31u);
    return I2C_OK;
}

static void wait_done(void)
{
    uint32_t start = systick_ticks();
    while (!s_done && systick_elapsed(start) < 50u) { }
}

static void put_hex4(uint32_t v)
{
    static const char digits[] = "0123456789ABCDEF";
    char b[5];
    b[0] = digits[(v >> 12) & 0xFu]; b[1] = digits[(v >> 8) & 0xFu];
    b[2] = digits[(v >> 4) & 0xFu];  b[3] = digits[v & 0xFu];
    b[4] = '\0';
    put(b);
}

/* Raw status registers, printed after a failed check to show which side is stuck. */
static void dump_regs(void)
{
    put("         I2C1 SR1="); put_hex4(I2C1->SR1); put(" SR2="); put_hex4(I2C1->SR2);
    put("  I2C2 SR1="); put_hex4(I2C2->SR1); put(" SR2="); put_hex4(I2C2->SR2);
    put("  slave sent="); put_uint(s_tx_idx); put(" got="); put_uint(s_rx_count);
    put("\r\n");
}

/* Fresh start for both peripherals, so one failed check cannot make the next ones fail too. */
static int setup_pair(uint32_t pclk1)
{
    s_rx_count = 0u; s_tx_idx = 0u; s_is_tx = 0u; s_done = 0u;
    return (slave_init(pclk1) == I2C_OK && i2c_init(I2C_1, pclk1, 100000u) == I2C_OK) ? 1 : 0;
}

static uint32_t g_pass, g_fail;

static void report(const char *name, int ok, i2c_status_t st)
{
    put(ok ? "  [ok]   " : "  [FAIL] ");
    put(name);
    if (!ok) { put(" (driver status "); put_uint((uint32_t)st); put(")"); }
    put("\r\n");
    if (!ok) dump_regs();
    if (ok) g_pass++; else g_fail++;
}

static int rx_equals(const uint8_t *exp, uint32_t n)
{
    if (s_rx_count != n) return 0;
    for (uint32_t i = 0u; i < n; i++) if (s_rx[i] != exp[i]) return 0;
    return 1;
}

static int pattern_ok(const uint8_t *got, uint32_t n)
{
    for (uint32_t i = 0u; i < n; i++) if (got[i] != (uint8_t)(0xA0u + i)) return 0;
    return 1;
}

static void run_tests(uint32_t pclk1)
{
    uint8_t scl = 0u, sda = 0u, scl2 = 0u, sda2 = 0u;
    g_pass = 0u; g_fail = 0u;

    (void)gpio_init(GPIO_PORT_B, 6,  GPIO_MODE_INPUT_FLOATING, GPIO_SPEED_2MHZ);
    (void)gpio_init(GPIO_PORT_B, 7,  GPIO_MODE_INPUT_FLOATING, GPIO_SPEED_2MHZ);
    (void)gpio_init(GPIO_PORT_B, 10, GPIO_MODE_INPUT_FLOATING, GPIO_SPEED_2MHZ);
    (void)gpio_init(GPIO_PORT_B, 11, GPIO_MODE_INPUT_FLOATING, GPIO_SPEED_2MHZ);
    for (volatile uint32_t d = 0u; d < 100000u; d++) { }
    (void)gpio_read(GPIO_PORT_B, 6, &scl);  (void)gpio_read(GPIO_PORT_B, 7, &sda);
    (void)gpio_read(GPIO_PORT_B, 10, &scl2); (void)gpio_read(GPIO_PORT_B, 11, &sda2);
    put("idle levels: PB6="); put_uint(scl); put(" PB7="); put_uint(sda);
    put(" PB10="); put_uint(scl2); put(" PB11="); put_uint(sda2);
    put((scl && sda && scl2 && sda2) ? " (all high, pull-ups OK)\r\n"
                                     : " (a line is low: check pull-ups and the PB6-PB10, PB7-PB11 links)\r\n");

    (void)gpio_init(GPIO_PORT_B, 6,  GPIO_MODE_AF_OD, GPIO_SPEED_50MHZ);
    (void)gpio_init(GPIO_PORT_B, 7,  GPIO_MODE_AF_OD, GPIO_SPEED_50MHZ);
    (void)gpio_init(GPIO_PORT_B, 10, GPIO_MODE_AF_OD, GPIO_SPEED_50MHZ);
    (void)gpio_init(GPIO_PORT_B, 11, GPIO_MODE_AF_OD, GPIO_SPEED_50MHZ);

    put("driver status: 0 ok, 1 param, 2 bus busy, 3 NACK, 4 timeout\r\n");

    i2c_status_t st;
    uint8_t buf[8];

    static const uint8_t w3[3] = { 0x11u, 0x22u, 0x33u };
    static const uint8_t w1[1] = { 0x5Au };

    (void)setup_pair(pclk1);
    st = i2c_write(I2C_1, (uint8_t)SLAVE_ADDR, w3, 3u);
    wait_done();
    report("write 3 bytes, slave received 11 22 33", st == I2C_OK && rx_equals(w3, 3u), st);

    (void)setup_pair(pclk1);
    st = i2c_write(I2C_1, (uint8_t)SLAVE_ADDR, w1, 1u);
    wait_done();
    report("write 1 byte, slave received 5A", st == I2C_OK && rx_equals(w1, 1u), st);

    (void)setup_pair(pclk1);
    st = i2c_write(I2C_1, (uint8_t)SLAVE_ADDR, 0, 0u);
    wait_done();
    report("zero-length write (address probe) is ACKed", st == I2C_OK, st);

    static const uint32_t lens[4] = { 2u, 3u, 6u, 1u };
    static const char *names[4] = { "read 2 bytes = A0 A1", "read 3 bytes = A0 A1 A2",
                                    "read 6 bytes = A0 .. A5", "read 1 byte = A0" };
    for (uint32_t k = 0u; k < 4u; k++) {
        for (uint32_t i = 0u; i < 8u; i++) buf[i] = 0u;
        (void)setup_pair(pclk1);
        st = i2c_read(I2C_1, (uint8_t)SLAVE_ADDR, buf, lens[k]);
        wait_done();
        report(names[k], st == I2C_OK && pattern_ok(buf, lens[k]), st);
    }

    (void)setup_pair(pclk1);
    st = i2c_write(I2C_1, (uint8_t)OTHER_ADDR, w1, 1u);
    report("write to wrong address 0x43 gives NACK", st == I2C_ERR_NACK, st);

    st = i2c_write(I2C_1, (uint8_t)SLAVE_ADDR, w1, 1u);
    report("bus still works after the NACK", st == I2C_OK, st);

    put(g_fail == 0u ? "[PASS] " : "[FAIL] ");
    put_uint(g_pass); put(" checks passed, "); put_uint(g_fail); put(" failed\r\n");
    put("Type r to run again.\r\n");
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
    put("I2C loopback: master I2C1 (PB6/PB7) to slave I2C2 (PB10/PB11) at 0x42\r\n");
    run_tests(pclk1);

    for (;;) {
        uint8_t b;
        if (uart_read_byte(UART_1, &b) == UART_OK && (b == 'r' || b == 'R')) {
            put("\r\n");
            run_tests(pclk1);
        }
    }
}
