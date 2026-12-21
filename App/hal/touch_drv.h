#ifndef __TOUCH_DRV_H
#define __TOUCH_DRV_H

#include "main.h"

/* FT5206 I2C 地址 (7-bit 0x38 左移1位) */
#define TOUCH_CMD_WR    0x70
#define TOUCH_CMD_RD    0x71

uint8_t Touch_Init(void);
uint8_t Touch_Scan(uint16_t *x, uint16_t *y);
uint8_t Touch_IsPressed(void);

#endif
