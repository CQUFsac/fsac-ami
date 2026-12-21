/**
 * @file lv_port_disp.c
 * Display driver: direct_mode=1, single buffer (g_lcd_buf).
 * LVGL renders directly into the display buffer — proven to show content.
 * DMA2D acceleration speeds up rendering to minimize tearing window.
 */

#include "lv_port_disp.h"
#include "lcd_drv.h"

/**********************
 * STATIC VARIABLES
 **********************/
static lv_disp_draw_buf_t draw_buf_dsc_1;

/**********************
 * STATIC FUNCTIONS
 **********************/

static void disp_flush(lv_disp_drv_t *disp_drv, const lv_area_t *area, lv_color_t *color_p)
{
    /* direct_mode=1: color_p points into g_lcd_buf.
     * LVGL already rendered dirty areas directly into the display buffer. */
    lv_disp_flush_ready(disp_drv);
}

/**********************
 * GLOBAL FUNCTIONS
 **********************/

void lv_port_disp_init(void)
{
    /* Single full-screen buffer in SDRAM (g_lcd_buf) */
    lv_disp_draw_buf_init(&draw_buf_dsc_1, (lv_color_t *)g_lcd_buf, NULL, LCD_WIDTH * LCD_HEIGHT);

    /* Initialize display driver */
    static lv_disp_drv_t disp_drv;
    lv_disp_drv_init(&disp_drv);
    disp_drv.hor_res = LCD_WIDTH;
    disp_drv.ver_res = LCD_HEIGHT;
    disp_drv.flush_cb = disp_flush;
    disp_drv.draw_buf = &draw_buf_dsc_1;

    /* direct_mode: LVGL writes directly to g_lcd_buf.
     * No intermediate copy — eliminates flash-to-black on each redraw. */
    disp_drv.direct_mode = 1;

    /* full_refresh=0: only redraw dirty areas (faster for static UI) */
    disp_drv.full_refresh = 0;

    /* DMA2D GPU acceleration (enabled in lv_conf.h) */
    disp_drv.wait_cb = NULL;

    lv_disp_drv_register(&disp_drv);
}
