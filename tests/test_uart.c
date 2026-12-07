#include <string.h>
#include "uart.h"
#include "stm32f103_regs.h"
#include "check.h"

static void reset(void)
{
    memset(&mock_usart1, 0, sizeof mock_usart1);
    memset(&mock_usart2, 0, sizeof mock_usart2);
    memset(&mock_usart3, 0, sizeof mock_usart3);
    memset(&mock_rcc,    0, sizeof mock_rcc);
    memset(&mock_nvic,   0, sizeof mock_nvic);
}

static void rx_byte(USART_TypeDef *u, uint8_t b, uint32_t extra_flags)
{
    u->DR = b;
    u->SR = USART_SR_RXNE | extra_flags;
}

int main(void)
{
    uint8_t b = 0;
    uart_stats_t st;

    /* --- init and baud-rate maths --- */
    reset();
    CHECK_EQ_HEX("USART1 115200 @72MHz OK", uart_init(UART_1, 115200u, 72000000u), UART_OK);
    CHECK_EQ_HEX("BRR = 625 (exact)",       mock_usart1.BRR, 625u);
    CHECK_EQ_HEX("CR1 = UE|TE|RE|RXNEIE",   mock_usart1.CR1, 0x202Cu);
    CHECK_EQ_HEX("USART1 clock on APB2 bit14", mock_rcc.APB2ENR, 1u << 14);
    CHECK_EQ_HEX("NVIC IRQ37 enabled",      mock_nvic.ISER[1], 1u << 5);

    CHECK_EQ_HEX("USART2 115200 @36MHz OK", uart_init(UART_2, 115200u, 36000000u), UART_OK);
    CHECK_EQ_HEX("BRR = 313 (rounded 312.5)", mock_usart2.BRR, 313u);
    CHECK_EQ_HEX("USART2 clock on APB1 bit17", mock_rcc.APB1ENR, 1u << 17);
    /* ISER is write-1-to-set on real hardware, so the driver writes only its own bit */
    CHECK_EQ_HEX("NVIC IRQ38 written (only its bit)", mock_nvic.ISER[1], 1u << 6);
    uart_init(UART_3, 9600u, 36000000u);
    CHECK_EQ_HEX("USART3 clock on APB1 bit18", mock_rcc.APB1ENR & (1u << 18), 1u << 18);
    CHECK_EQ_HEX("9600 @36MHz BRR = 3750",  mock_usart3.BRR, 3750u);

    CHECK_EQ_HEX("baud 0 rejected",    uart_init(UART_1, 0u, 72000000u), UART_ERR_PARAM);
    CHECK_EQ_HEX("pclk 0 rejected",    uart_init(UART_1, 9600u, 0u), UART_ERR_PARAM);
    CHECK_EQ_HEX("baud too high rejected", uart_init(UART_1, 5000000u, 72000000u), UART_ERR_PARAM);
    CHECK_EQ_HEX("baud too low rejected",  uart_init(UART_1, 1u, 72000000u), UART_ERR_PARAM);
    CHECK_EQ_HEX("bad id rejected",    uart_init(UART_COUNT, 9600u, 72000000u), UART_ERR_PARAM);

    /* --- TX --- */
    reset();
    uart_init(UART_1, 115200u, 72000000u);
    mock_usart1.SR = USART_SR_TXE;
    CHECK_EQ_HEX("write byte OK",       uart_write_byte(UART_1, 0x5A), UART_OK);
    CHECK_EQ_HEX("byte reached DR",     mock_usart1.DR, 0x5Au);
    mock_usart1.SR = 0;
    mock_usart1.DR = 0;
    CHECK_EQ_HEX("TX stuck -> timeout", uart_write_byte(UART_1, 0x77), UART_ERR_TIMEOUT);
    CHECK_EQ_HEX("DR untouched on timeout", mock_usart1.DR, 0u);
    mock_usart1.SR = USART_SR_TXE;
    const uint8_t msg[] = { 1, 2, 3 };
    CHECK_EQ_HEX("write buffer OK",     uart_write(UART_1, msg, 3), UART_OK);
    CHECK_EQ_HEX("last byte in DR",     mock_usart1.DR, 3u);
    CHECK_EQ_HEX("zero-length write OK", uart_write(UART_1, 0, 0), UART_OK);
    CHECK_EQ_HEX("null data rejected",  uart_write(UART_1, 0, 4), UART_ERR_PARAM);

    /* --- RX through the ISR --- */
    reset();
    uart_init(UART_1, 115200u, 72000000u);
    CHECK_EQ_HEX("read when empty",     uart_read_byte(UART_1, &b), UART_ERR_EMPTY);
    rx_byte(&mock_usart1, 0x41, 0); uart_irq_handler(UART_1);
    rx_byte(&mock_usart1, 0x42, 0); uart_irq_handler(UART_1);
    CHECK_EQ_HEX("2 bytes available",   uart_available(UART_1), 2u);
    uart_read_byte(UART_1, &b); CHECK_EQ_HEX("first byte 0x41", b, 0x41u);
    uart_read_byte(UART_1, &b); CHECK_EQ_HEX("second byte 0x42", b, 0x42u);
    mock_usart1.SR = 0;
    uart_irq_handler(UART_1);
    CHECK_EQ_HEX("spurious IRQ ignored", uart_available(UART_1), 0u);

    /* --- software buffer overflow is counted, not silent --- */
    for (int i = 0; i < 130; i++) { rx_byte(&mock_usart1, (uint8_t)i, 0); uart_irq_handler(UART_1); }
    uart_get_stats(UART_1, &st);
    CHECK_EQ_HEX("ring holds 128",      uart_available(UART_1), 128u);
    CHECK_EQ_HEX("2 overflow counted",  st.rx_overflow, 2u);
    uart_read_byte(UART_1, &b);
    CHECK_EQ_HEX("oldest byte kept (0)", b, 0u);

    /* --- hardware error flags: counted, byte discarded --- */
    reset();
    uart_init(UART_2, 115200u, 36000000u);
    rx_byte(&mock_usart2, 0x11, USART_SR_FE);  uart_irq_handler(UART_2);
    rx_byte(&mock_usart2, 0x22, USART_SR_NE);  uart_irq_handler(UART_2);
    rx_byte(&mock_usart2, 0x33, USART_SR_PE);  uart_irq_handler(UART_2);
    mock_usart2.DR = 0x44; mock_usart2.SR = USART_SR_ORE; uart_irq_handler(UART_2);
    uart_get_stats(UART_2, &st);
    CHECK_EQ_HEX("framing counted",  st.framing, 1u);
    CHECK_EQ_HEX("noise counted",    st.noise, 1u);
    CHECK_EQ_HEX("parity counted",   st.parity, 1u);
    CHECK_EQ_HEX("overrun counted",  st.overrun, 1u);
    CHECK_EQ_HEX("errored bytes dropped", uart_available(UART_2), 0u);

    /* --- re-init clears state --- */
    uart_init(UART_2, 115200u, 36000000u);
    uart_get_stats(UART_2, &st);
    CHECK_EQ_HEX("init clears stats", st.framing + st.noise + st.parity + st.overrun, 0u);

    CHECK_EQ_HEX("null stats rejected", uart_get_stats(UART_1, 0), UART_ERR_PARAM);
    CHECK_EQ_HEX("null byte rejected",  uart_read_byte(UART_1, 0), UART_ERR_PARAM);
    return check_summary();
}
