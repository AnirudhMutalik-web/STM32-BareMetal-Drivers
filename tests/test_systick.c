#include <string.h>
#include "systick.h"
#include "stm32f103_regs.h"
#include "check.h"

int main(void)
{
    memset(&mock_systick, 0, sizeof mock_systick);
    CHECK_EQ_HEX("init 72MHz/1kHz OK", systick_init(72000000u, 1000u), SYSTICK_OK);
    CHECK_EQ_HEX("reload = 71999", mock_systick.LOAD, 71999u);
    CHECK_EQ_HEX("CTRL = clk|int|enable", mock_systick.CTRL, 7u);
    CHECK_EQ_HEX("ticks start at 0", systick_ticks(), 0u);

    for (int i = 0; i < 5; i++) SysTick_Handler();
    CHECK_EQ_HEX("5 interrupts -> 5 ticks", systick_ticks(), 5u);
    CHECK_EQ_HEX("elapsed since 2 is 3", systick_elapsed(2u), 3u);
    CHECK_EQ_HEX("elapsed is wrap-safe", systick_elapsed(0xFFFFFFFFu), 6u);

    CHECK_EQ_HEX("zero tick rate rejected", systick_init(72000000u, 0u), SYSTICK_ERR_PARAM);
    CHECK_EQ_HEX("tick above core rejected", systick_init(1000u, 2000u), SYSTICK_ERR_PARAM);
    CHECK_EQ_HEX("24-bit overflow rejected", systick_init(72000000u, 1u), SYSTICK_ERR_PARAM);
    return check_summary();
}
