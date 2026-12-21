/**
 * @file lv_port_indev.h
 * Touch driver bridge: Touch_Scan() → LVGL
 */

#ifndef LV_PORT_INDEV_H
#define LV_PORT_INDEV_H

#ifdef __cplusplus
extern "C" {
#endif

#include "lvgl.h"

/**********************
 * GLOBAL PROTOTYPES
 **********************/
void lv_port_indev_init(void);

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif /*LV_PORT_INDEV_H*/
