/**
 * @file lv_conf.h
 * Configuration file for LVGL 8.3.11
 * Copy from lv_conf_template.h, modified for STM32H743 + 800x480 RGB565
 */

#ifndef LV_CONF_H
#define LV_CONF_H

#include <stdint.h>

/*====================
   COLOR SETTINGS
 *====================*/

/* Color depth: 1 (1x8), 8 (8x8), 16 (16x16), 32 (32x32) */
#define LV_COLOR_DEPTH 16
/* Swap 2 bytes (true/false). RGB565 order */
#define LV_COLOR_16_SWAP 0

/* Enable built-in themes */
#define LV_USE_THEME_DEFAULT 1

/*====================
   MEMORY SETTINGS
 *====================*/

/* Size of the memory used by LVGL in bytes */
#define LV_MEM_SIZE (128 * 1024U)         /* 128KB — 800x480 UI 对象/样式/字体需要充足堆空间 */

/*====================
   HAL SETTINGS
 *====================*/

/* Use tick timer */
#define LV_TICK_CUSTOM 0
#if LV_TICK_CUSTOM
    #define LV_TICK_CUSTOM_INCLUDE "main.h"
    #define LV_TICK_CUSTOM_SYS_TIME_EXPR (HAL_GetTick())
#endif

/*====================
   DISPLAY CONFIG
 *====================*/
#define LV_HOR_RES_MAX 800
#define LV_VER_RES_MAX 480

/*====================
   GPU ACCELERATION
 *====================*/
#define LV_USE_GPU_STM32_DMA2D 1
#if LV_USE_GPU_STM32_DMA2D
    #define LV_GPU_DMA2D_CMSIS_INCLUDE "stm32h7xx_hal.h"
#endif

/*====================
   FONT USAGE
 *====================*/
#define LV_FONT_MONTSERRAT_8  1
#define LV_FONT_MONTSERRAT_10 1
#define LV_FONT_MONTSERRAT_12 1
#define LV_FONT_MONTSERRAT_14 1
#define LV_FONT_MONTSERRAT_16 1
#define LV_FONT_MONTSERRAT_18 1
#define LV_FONT_MONTSERRAT_20 1
#define LV_FONT_MONTSERRAT_22 1
#define LV_FONT_MONTSERRAT_24 1
#define LV_FONT_MONTSERRAT_26 1
#define LV_FONT_MONTSERRAT_28 1
#define LV_FONT_MONTSERRAT_30 1
#define LV_FONT_MONTSERRAT_32 1
#define LV_FONT_MONTSERRAT_34 1
#define LV_FONT_MONTSERRAT_36 1
#define LV_FONT_MONTSERRAT_48 1

#define LV_FONT_DEFAULT &lv_font_montserrat_14

/*====================
   WIDGETS
 *====================*/
#define LV_USE_BTN      1
#define LV_USE_LABEL    1
#define LV_USE_IMG      1
#define LV_USE_CONT     1

/*====================
   LOG
 *====================*/
#define LV_USE_LOG 0

/*====================
   ASSERTS
 *====================*/
#define LV_USE_ASSERT_NULL          1
#define LV_USE_ASSERT_MALLOC        1
#define LV_USE_ASSERT_STYLE         0
#define LV_USE_ASSERT_MEM_INTEGRITY 0
#define LV_USE_ASSERT_OBJ           0

/*====================
   OTHERS
 *====================*/
#define LV_USE_ANIMATION    1

/*--END OF LV_CONF_H--*/

#endif /*LV_CONF_H*/
