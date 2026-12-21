#include "lcd_drv.h"
#include "touch_drv.h"
#include "ltdc.h"
#include "dma2d.h"

extern LTDC_HandleTypeDef hltdc;

/* 帧缓冲在外部 SDRAM (0xC0000000) — 通过链接脚本 sdram / .sdram 段 */
#define LCD_BUF_SIZE  (LCD_WIDTH * LCD_HEIGHT)
#if defined(__CC_ARM)
uint16_t g_lcd_buf[LCD_BUF_SIZE] __attribute__((section("sdram"), zero_init));
#else
uint16_t g_lcd_buf[LCD_BUF_SIZE] __attribute__((section(".sdram")));
#endif

/* ── LCD 帧缓冲 + 初始化 ── */
void LCD_Init(void)
{
    LTDC_LayerCfgTypeDef layer_cfg = {0};
    uint32_t fb_addr = (uint32_t)g_lcd_buf;

    /* 初始化触摸芯片 */
    Touch_Init();

    /* 先填 UI 背景色 RGB565(0xF7BF ≈ #F2F4F7 亮色主题背景)，
     * 确保启用 LTDC 后不会显示垃圾数据，且开背光瞬间与 UI 底色一致无闪变 */
    LCD_Clear(0xF7BF);

    /* 配置唯一的 Layer 0 */
    layer_cfg.WindowX0      = 0;
    layer_cfg.WindowX1      = LCD_WIDTH;
    layer_cfg.WindowY0      = 0;
    layer_cfg.WindowY1      = LCD_HEIGHT;
    layer_cfg.PixelFormat   = LTDC_PIXEL_FORMAT_RGB565;
    layer_cfg.Alpha         = 255;
    layer_cfg.Alpha0        = 0;
    layer_cfg.BlendingFactor1 = LTDC_BLENDING_FACTOR1_CA;
    layer_cfg.BlendingFactor2 = LTDC_BLENDING_FACTOR2_CA;
    layer_cfg.FBStartAdress  = fb_addr;
    layer_cfg.ImageWidth    = LCD_WIDTH;
    layer_cfg.ImageHeight   = LCD_HEIGHT;
    layer_cfg.Backcolor.Blue  = 0;
    layer_cfg.Backcolor.Green = 0;
    layer_cfg.Backcolor.Red   = 0;

    HAL_LTDC_ConfigLayer(&hltdc, &layer_cfg, 0);
    LCD_DisplayOn();
}

void LCD_Clear(uint16_t color)
{
    /* DMA2D 硬件填充：R2M 模式，CPU 不参与，直接操作 SDRAM */
    DMA2D_HandleTypeDef hdma2d_clear = {0};
    hdma2d_clear.Instance = DMA2D;
    hdma2d_clear.Init.Mode = DMA2D_R2M;
    hdma2d_clear.Init.ColorMode = DMA2D_OUTPUT_RGB565;
    hdma2d_clear.Init.OutputOffset = 0;
    hdma2d_clear.LayerCfg[1].InputOffset = 0;
    hdma2d_clear.LayerCfg[1].InputColorMode = DMA2D_INPUT_RGB565;
    hdma2d_clear.LayerCfg[1].AlphaMode = DMA2D_NO_MODIF_ALPHA;
    hdma2d_clear.LayerCfg[1].InputAlpha = 0xFF;

    HAL_DMA2D_Init(&hdma2d_clear);
    HAL_DMA2D_ConfigLayer(&hdma2d_clear, 1);
    HAL_DMA2D_Start(&hdma2d_clear, color, (uint32_t)g_lcd_buf, LCD_WIDTH, LCD_HEIGHT);
    HAL_DMA2D_PollForTransfer(&hdma2d_clear, 100);
}

void LCD_Fill(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1, uint16_t color)
{
    for (uint16_t y = y0; y <= y1; y++)
        for (uint16_t x = x0; x <= x1; x++)
            g_lcd_buf[y * LCD_WIDTH + x] = color;
}

void LCD_DrawPoint(uint16_t x, uint16_t y, uint16_t color)
{
    if (x >= LCD_WIDTH || y >= LCD_HEIGHT) return;
    g_lcd_buf[y * LCD_WIDTH + x] = color;
}

uint16_t LCD_ReadPoint(uint16_t x, uint16_t y)
{
    if (x >= LCD_WIDTH || y >= LCD_HEIGHT) return 0;
    return g_lcd_buf[y * LCD_WIDTH + x];
}

void LCD_DisplayOn(void)
{
    __HAL_LTDC_ENABLE(&hltdc);
}

void LCD_DisplayOff(void)
{
    __HAL_LTDC_DISABLE(&hltdc);
}

void LCD_Backlight(uint8_t pct)
{
    extern TIM_HandleTypeDef htim3;
    if (pct > 100) pct = 100;
    /* ARR = 999, 所以 100% = 999 */
    uint32_t cmp = (uint32_t)pct * 999 / 100;
    __HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_2, cmp);
}
