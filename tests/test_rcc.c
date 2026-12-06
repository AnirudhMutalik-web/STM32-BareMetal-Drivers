#include <string.h>
#include "rcc.h"
#include "stm32f103_regs.h"
#include "check.h"

static void reset(void) { memset(&mock_rcc, 0, sizeof mock_rcc); memset(&mock_flash, 0, sizeof mock_flash); }

int main(void)
{
    /* Success: pretend hardware reports everything ready. */
    reset();
    mock_rcc.CR = RCC_CR_HSERDY | RCC_CR_PLLRDY;
    mock_rcc.CFGR = RCC_CFGR_SWS_PLL;
    CHECK_EQ_HEX("init returns OK", rcc_init_72mhz(), RCC_OK);
    CHECK_EQ_HEX("HSE and PLL enabled", mock_rcc.CR & (RCC_CR_HSEON | RCC_CR_PLLON), RCC_CR_HSEON | RCC_CR_PLLON);
    CHECK_EQ_HEX("PLL source HSE, x9", mock_rcc.CFGR & (RCC_CFGR_PLLSRC | RCC_CFGR_PLLMUL_MASK), RCC_CFGR_PLLSRC | RCC_CFGR_PLLMUL9);
    CHECK_EQ_HEX("APB1 divided by 2", mock_rcc.CFGR & RCC_CFGR_PPRE1_MASK, RCC_CFGR_PPRE1_DIV2);
    CHECK_EQ_HEX("SYSCLK switched to PLL", mock_rcc.CFGR & RCC_CFGR_SW_MASK, RCC_CFGR_SW_PLL);
    CHECK_EQ_HEX("flash latency 2 + prefetch", mock_flash.ACR, FLASH_ACR_LATENCY_2 | FLASH_ACR_PRFTBE);

    /* Failure: crystal never becomes ready -> nothing else touched. */
    reset();
    CHECK_EQ_HEX("HSE timeout reported", rcc_init_72mhz(), RCC_ERR_HSE_TIMEOUT);
    CHECK_EQ_HEX("no clock switch on HSE fail", mock_rcc.CFGR & RCC_CFGR_SW_MASK, 0);
    CHECK_EQ_HEX("flash untouched on HSE fail", mock_flash.ACR, 0);

    /* Failure: PLL never locks -> must NOT switch SYSCLK to it. */
    reset();
    mock_rcc.CR = RCC_CR_HSERDY;
    CHECK_EQ_HEX("PLL timeout reported", rcc_init_72mhz(), RCC_ERR_PLL_TIMEOUT);
    CHECK_EQ_HEX("no clock switch on PLL fail", mock_rcc.CFGR & RCC_CFGR_SW_MASK, 0);

    /* Failure: switch never confirmed. */
    reset();
    mock_rcc.CR = RCC_CR_HSERDY | RCC_CR_PLLRDY;
    CHECK_EQ_HEX("switch timeout reported", rcc_init_72mhz(), RCC_ERR_SWITCH_TIMEOUT);
    return check_summary();
}
