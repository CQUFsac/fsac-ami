/**
 * @file lv_port_disp.h
 * Display driver bridge: STM32H743 LTDC → LVGL
 */

#ifndef LV_PORT_DISP_H
#define LV_PORT_DISP_H

#ifdef __cplusplus
extern "C" {
#endif

#include "lvgl.h"
#include "lcd_drv.h"

/**********************
 * GLOBAL PROTOTYPES
 **********************/
void lv_port_disp_init(void);

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif /*LV_PORT_DISP_H*/
