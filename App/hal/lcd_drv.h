#ifndef __LCD_DRV_H
#define __LCD_DRV_H

#include "main.h"

#define LCD_RGB565      0
#define LCD_ARGB8888    1

/* 800x480 RGB565 — 帧缓冲在外部 SDRAM(0xC0000000) */
#define LCD_WIDTH       800
#define LCD_HEIGHT      480

#define WHITE           0xFFFF
#define BLACK           0x0000
#define RED             0xF800
#define GREEN           0x07E0
#define BLUE            0x001F
#define YELLOW          0xFFE0
#define GRAY            0x8410
#define CYAN            0x07FF

extern uint16_t g_lcd_buf[];

void LCD_Init(void);
void LCD_Clear(uint16_t color);
void LCD_Fill(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1, uint16_t color);
void LCD_DrawPoint(uint16_t x, uint16_t y, uint16_t color);
uint16_t LCD_ReadPoint(uint16_t x, uint16_t y);
void LCD_DisplayOn(void);
void LCD_DisplayOff(void);
void LCD_Backlight(uint8_t pct);

#endif
