#ifndef __APP_LED_H
#define __APP_LED_H

#include "main.h"

/* 板载指示灯 */
void LED_SetRed(uint8_t on);
void LED_SetGreen(uint8_t on);
void LED_RedToggle(void);
void LED_GreenToggle(void);

/* 外部任务指示灯（6个LED，PE0~PE5，低电平点亮）
 * task_id: 1~6 点亮对应LED，0熄灯
 */
void LED_Task_Set(uint8_t task_id);

#endif
