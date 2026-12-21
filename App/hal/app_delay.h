#ifndef __APP_DELAY_H
#define __APP_DELAY_H

#include "main.h"

static inline void delay_us(uint32_t nus)
{
    uint32_t ticks = (SystemCoreClock / 1000000) * nus;
    uint32_t told = DWT->CYCCNT;
    uint32_t tnow;
    if (!(CoreDebug->DEMCR & CoreDebug_DEMCR_TRCENA_Msk)) {
        CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
        DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
    }
    do { tnow = DWT->CYCCNT; } while ((tnow - told) < ticks);
}

static inline void delay_ms(uint32_t nms)
{
    HAL_Delay(nms);
}

#endif
