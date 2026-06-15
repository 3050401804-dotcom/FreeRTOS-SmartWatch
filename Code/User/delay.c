/*
 * delay.c - Original SysTick delays with FreeRTOS compatibility
 *   Saves FreeRTOS SysTick state, stops SysTick, does delay, restores.
 *   Timing is IDENTICAL to original bare-metal code.
 *   Kernel tick pauses briefly during delays (acceptable for short delays).
 */
#include "delay.h"

static uint8_t  fac_us = 0;
static uint32_t fac_ms = 0;

void delay_init(void)
{
    SysTick_CLKSourceConfig(SysTick_CLKSource_HCLK);
    fac_us = SystemCoreClock / 1000000;
    fac_ms = fac_us * 1000;
}

void delay_us(uint32_t us)
{
    uint32_t temp;
    uint32_t saved_load = SysTick->LOAD;
    uint32_t saved_val  = SysTick->VAL;
    uint32_t saved_ctrl = SysTick->CTRL;

    SysTick->CTRL = 0;  /* Stop SysTick temporarily */
    SysTick->LOAD = (uint32_t)us * fac_us;
    SysTick->VAL  = 0;
    SysTick->CTRL = SysTick_CTRL_ENABLE_Msk | SysTick_CTRL_CLKSOURCE_Msk;
    do {
        temp = SysTick->CTRL;
    } while (!(temp & SysTick_CTRL_COUNTFLAG_Msk));
    SysTick->CTRL = 0;

    /* Restore FreeRTOS SysTick */
    SysTick->LOAD = saved_load;
    SysTick->VAL  = saved_val;
    SysTick->CTRL = saved_ctrl;
}

void delay_ms(uint16_t ms)
{
    uint32_t temp;
    uint32_t saved_load = SysTick->LOAD;
    uint32_t saved_val  = SysTick->VAL;
    uint32_t saved_ctrl = SysTick->CTRL;

    SysTick->CTRL = 0;  /* Stop SysTick temporarily */

    while (ms--) {
        SysTick->LOAD = fac_ms;
        SysTick->VAL  = 0;
        SysTick->CTRL = SysTick_CTRL_ENABLE_Msk | SysTick_CTRL_CLKSOURCE_Msk;
        do {
            temp = SysTick->CTRL;
        } while (!(temp & SysTick_CTRL_COUNTFLAG_Msk));
        SysTick->CTRL = 0;
    }

    /* Restore FreeRTOS SysTick */
    SysTick->LOAD = saved_load;
    SysTick->VAL  = saved_val;
    SysTick->CTRL = saved_ctrl;
}
