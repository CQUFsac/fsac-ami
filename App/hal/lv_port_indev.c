/**
 * @file lv_port_indev.c
 * Touch driver bridge: Touch_Scan() -> LVGL input device
 *
 * NOTE: 触屏点击事件现在由 main.c 中的 Touch_KeyScan() 直接处理,
 *      调用与物理按键相同的 AMI_*() 接口, 保证视觉效果一致。
 *       本文件仅负责将触摸坐标传递给 LVGL, 让 LVGL 按钮显示按下动画,
 *       不处理实际的业务逻辑。
 */

#include "lv_port_indev.h"
#include "touch_drv.h"
#include "lcd_drv.h"   /* for LCD_WIDTH / LCD_HEIGHT */

/**********************
 * STATIC FUNCTIONS
 **********************/

static void touch_read(lv_indev_drv_t *indev_drv, lv_indev_data_t *data)
{
    static uint16_t last_x = 0;
    static uint16_t last_y = 0;
    static uint8_t  last_state = LV_INDEV_STATE_REL;

    uint16_t tx, ty;
    if (Touch_Scan(&tx, &ty))
    {
        /* 有新的触摸事件(按下或抬起), 更新坐标 */
        last_x = (uint16_t)((uint32_t)tx * LCD_WIDTH / 4096);
        last_y = (uint16_t)((uint32_t)ty * LCD_HEIGHT / 4096);

        if (Touch_IsPressed())
            last_state = LV_INDEV_STATE_PR;
        else
            last_state = LV_INDEV_STATE_REL;

        data->point.x = last_x;
        data->point.y = last_y;
        data->state = last_state;
    }
    else
    {
        /* 没有新数据, 根据硬件引脚判断保持/释放 */
        if (Touch_IsPressed())
        {
            data->point.x = last_x;
            data->point.y = last_y;
            data->state = LV_INDEV_STATE_PR;
        }
        else
        {
            data->point.x = last_x;
            data->point.y = last_y;
            data->state = LV_INDEV_STATE_REL;
        }
    }
}

/**********************
 * GLOBAL FUNCTIONS
 **********************/

void lv_port_indev_init(void)
{
    static lv_indev_drv_t indev_drv;
    lv_indev_drv_init(&indev_drv);
    indev_drv.type = LV_INDEV_TYPE_POINTER;
    indev_drv.read_cb = touch_read;
    lv_indev_drv_register(&indev_drv);
}
