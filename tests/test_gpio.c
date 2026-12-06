#include <stdio.h>
#include <string.h>
#include "gpio.h"
#include "stm32f103_regs.h"
#include "check.h"

static void reset_mocks(void)
{
    memset(&mock_gpioa, 0, sizeof mock_gpioa);
    memset(&mock_gpiob, 0, sizeof mock_gpiob);
    memset(&mock_gpioc, 0, sizeof mock_gpioc);
    memset(&mock_rcc,   0, sizeof mock_rcc);
    mock_gpioa.CRL = mock_gpioa.CRH = 0x44444444u;   /* hardware reset value */
    mock_gpioc.CRL = mock_gpioc.CRH = 0x44444444u;
}

int main(void)
{
    uint8_t lvl = 9;

    reset_mocks();
    CHECK_EQ_HEX("PC13 output PP 2MHz ret", gpio_init(GPIO_PORT_C, 13, GPIO_MODE_OUTPUT_PP, GPIO_SPEED_2MHZ), GPIO_OK);
    CHECK_EQ_HEX("PC13 CRH nibble, others kept", mock_gpioc.CRH, 0x44244444u);
    CHECK_EQ_HEX("GPIOC clock enabled", mock_rcc.APB2ENR, 1u << 4);

    reset_mocks();
    gpio_init(GPIO_PORT_A, 0, GPIO_MODE_OUTPUT_PP, GPIO_SPEED_50MHZ);
    CHECK_EQ_HEX("PA0 out PP 50MHz CRL", mock_gpioa.CRL, 0x44444443u);
    gpio_init(GPIO_PORT_A, 9, GPIO_MODE_AF_PP, GPIO_SPEED_50MHZ);
    CHECK_EQ_HEX("PA9 AF PP 50MHz CRH (USART1 TX)", mock_gpioa.CRH, 0x444444B4u);
    gpio_init(GPIO_PORT_A, 5, GPIO_MODE_OUTPUT_OD, GPIO_SPEED_10MHZ);
    CHECK_EQ_HEX("PA5 out OD 10MHz CRL", mock_gpioa.CRL & 0x00F00000u, 0x00500000u);

    reset_mocks();
    gpio_init(GPIO_PORT_A, 3, GPIO_MODE_INPUT_PULLUP, GPIO_SPEED_2MHZ);
    CHECK_EQ_HEX("PA3 pull-up CRL nibble", mock_gpioa.CRL & 0xF000u, 0x8000u);
    CHECK_EQ_HEX("PA3 pull-up sets BSRR", mock_gpioa.BSRR, 1u << 3);
    gpio_init(GPIO_PORT_A, 4, GPIO_MODE_INPUT_PULLDOWN, GPIO_SPEED_2MHZ);
    CHECK_EQ_HEX("PA4 pull-down sets BRR", mock_gpioa.BRR, 1u << 4);

    reset_mocks();
    gpio_write(GPIO_PORT_A, 7, 1);
    CHECK_EQ_HEX("write high -> BSRR", mock_gpioa.BSRR, 1u << 7);
    gpio_write(GPIO_PORT_A, 7, 0);
    CHECK_EQ_HEX("write low  -> BRR", mock_gpioa.BRR, 1u << 7);

    reset_mocks();
    mock_gpioa.ODR = 1u << 2;
    gpio_toggle(GPIO_PORT_A, 2);
    CHECK_EQ_HEX("toggle when high -> BRR", mock_gpioa.BRR, 1u << 2);
    mock_gpioa.ODR = 0;
    gpio_toggle(GPIO_PORT_A, 2);
    CHECK_EQ_HEX("toggle when low -> BSRR", mock_gpioa.BSRR, 1u << 2);

    mock_gpioa.IDR = 1u << 6;
    gpio_read(GPIO_PORT_A, 6, &lvl);
    CHECK_EQ_HEX("read high", lvl, 1);
    gpio_read(GPIO_PORT_A, 5, &lvl);
    CHECK_EQ_HEX("read low", lvl, 0);

    CHECK_EQ_HEX("bad pin rejected",  gpio_init(GPIO_PORT_A, 16, GPIO_MODE_OUTPUT_PP, GPIO_SPEED_2MHZ), GPIO_ERR_PARAM);
    CHECK_EQ_HEX("bad port rejected", gpio_write(GPIO_PORT_COUNT, 0, 1), GPIO_ERR_PARAM);
    CHECK_EQ_HEX("null ptr rejected", gpio_read(GPIO_PORT_A, 0, 0), GPIO_ERR_PARAM);
    CHECK_EQ_HEX("bad mode rejected", gpio_init(GPIO_PORT_A, 0, (gpio_mode_t)99, GPIO_SPEED_2MHZ), GPIO_ERR_PARAM);

    return check_summary();
}
