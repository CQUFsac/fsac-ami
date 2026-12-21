#include "app_encoder.h"
#include "main.h"

/* 7-position rotary switch: 6 GPIO pins, active-low, common to GND
 * Pin mapping: PB3/PB4/PB8/PB9/PB13/PB15
 * pos 1~6 = grounded pin, pos 0 (NONE) = all HIGH
 */
#define KNOB_PIN_0    GPIO_PIN_3   /* PB3 → 档位1: ACCEL */
#define KNOB_PIN_1    GPIO_PIN_4   /* PB4 → 档位2: SKIDPAD */
#define KNOB_PIN_2    GPIO_PIN_8   /* PB8 → 档位3: TRACKDRIVE */
#define KNOB_PIN_3    GPIO_PIN_9   /* PB9 → 档位4: EBS TEST */
#define KNOB_PIN_4    GPIO_PIN_13  /* PB13 → 档位5: INSPECTION */
#define KNOB_PIN_5    GPIO_PIN_15  /* PB15 → 档位6: MANUAL */
#define KNOB_PORT     GPIOB

/* NONE 去抖：档位之间切换时引脚会短暂全HIGH，需持续此时间才认定为真正NONE */
#define NONE_DEBOUNCE_MS  50

static uint8_t  g_none_raw_count = 0;   /* 连续读到NONE的次数 */
static uint32_t g_none_first_tick = 0;  /* 首次读到NONE的时间戳 */

uint8_t Knob_Scan(void)
{
    /* 直接读取：哪个引脚LOW就是哪档 */
    if (HAL_GPIO_ReadPin(KNOB_PORT, KNOB_PIN_0) == GPIO_PIN_RESET) { g_none_raw_count = 0; return 1; }
    if (HAL_GPIO_ReadPin(KNOB_PORT, KNOB_PIN_1) == GPIO_PIN_RESET) { g_none_raw_count = 0; return 2; }
    if (HAL_GPIO_ReadPin(KNOB_PORT, KNOB_PIN_2) == GPIO_PIN_RESET) { g_none_raw_count = 0; return 3; }
    if (HAL_GPIO_ReadPin(KNOB_PORT, KNOB_PIN_3) == GPIO_PIN_RESET) { g_none_raw_count = 0; return 4; }
    if (HAL_GPIO_ReadPin(KNOB_PORT, KNOB_PIN_4) == GPIO_PIN_RESET) { g_none_raw_count = 0; return 5; }
    if (HAL_GPIO_ReadPin(KNOB_PORT, KNOB_PIN_5) == GPIO_PIN_RESET) { g_none_raw_count = 0; return 6; }

    /* 6个引脚全部HIGH — 可能是第7档，也可能是档位切换瞬间 */
    uint32_t now = HAL_GetTick();
    if (g_none_raw_count == 0) {
        /* 第一次读到NONE，开始计时 */
        g_none_first_tick = now;
        g_none_raw_count = 1;
    } else if ((now - g_none_first_tick) >= NONE_DEBOUNCE_MS) {
        /* NONE 持续超过30ms，确认为第7档 */
        return 0;
    }
    /* NONE 持续时间不够，返回上次的有效档位（过滤切换毛刺） */
    return 0xFF;  /* 特殊值：告诉调用方"正在切换，不要改变状态" */
}
