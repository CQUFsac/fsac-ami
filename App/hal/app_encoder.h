#ifndef __APP_ENCODER_H
#define __APP_ENCODER_H

#include "stm32h7xx_hal.h"

/* 7-position rotary switch scan (active-low, common to GND)
 * Return: 0 = none/neutral (confirmed), 1..6 = detent position
 *         0xFF = transition in progress (call again next cycle)
 */
uint8_t Knob_Scan(void);

#endif
