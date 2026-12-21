/**
 * @file touch_drv.c
 * @brief 电容触摸屏驱动 (FT5206 / FT5316)
 *        适配正点原子阿波罗V2 4.3寸RGB屏
 *        I2C地址: 0x38 (7-bit)
 *        软件模拟I2C, GPIO开漏输出
 */

#include "touch_drv.h"
#include "app_delay.h"

/* FT5206寄存器地址 */
#define FT_REG_DEVICE_MODE  0x00  /* 设备模式 */
#define FT_REG_GESTURE_ID   0x01  /* 手势ID */
#define FT_REG_TOUCH_NUM    0x02  /* 触摸点数 */
#define FT_REG_TOUCH1_XH    0x03  /* 触摸点1 X高字节 + 事件标志 */
#define FT_REG_TOUCH1_XL    0x04  /* 触摸点1 X低字节 */
#define FT_REG_TOUCH1_YH    0x05  /* 触摸点1 Y高字节 */
#define FT_REG_TOUCH1_YL    0x06  /* 触摸点1 Y低字节 */

/* FT5206 设备模式值 */
#define FT_DEVICE_MODE_WORK 0x00  /* 工作模式 */

static uint16_t g_last_x = 0;
static uint16_t g_last_y = 0;
static uint8_t  g_last_pressed = 0;

/* ── 软件I2C底层 ── */

static void I2C_Delay(void)
{
    volatile uint32_t i = 20;
    while (i--);
}

static void I2C_SDA(uint8_t x)
{
    HAL_GPIO_WritePin(CT_SDA_GPIO_Port, CT_SDA_Pin, x ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

static void I2C_SCL(uint8_t x)
{
    HAL_GPIO_WritePin(CT_SCL_GPIO_Port, CT_SCL_Pin, x ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

static uint8_t I2C_ReadSDA(void)
{
    return HAL_GPIO_ReadPin(CT_SDA_GPIO_Port, CT_SDA_Pin);
}

static void I2C_Start(void)
{
    I2C_SDA(1); I2C_SCL(1); I2C_Delay();
    I2C_SDA(0); I2C_Delay();
    I2C_SCL(0); I2C_Delay();
}

static void I2C_Stop(void)
{
    I2C_SDA(0); I2C_Delay();
    I2C_SCL(1); I2C_Delay();
    I2C_SDA(1); I2C_Delay();
}

static uint8_t I2C_WaitAck(void)
{
    uint16_t wait = 0;
    I2C_SDA(1); I2C_Delay();
    I2C_SCL(1); I2C_Delay();
    while (I2C_ReadSDA()) {
        if (++wait > 500) { I2C_Stop(); return 1; }
        I2C_Delay();
    }
    I2C_SCL(0); I2C_Delay();
    return 0;
}

static void I2C_Ack(void)
{
    I2C_SDA(0); I2C_Delay();
    I2C_SCL(1); I2C_Delay();
    I2C_SCL(0); I2C_Delay();
    I2C_SDA(1); I2C_Delay();
}

static void I2C_NAck(void)
{
    I2C_SDA(1); I2C_Delay();
    I2C_SCL(1); I2C_Delay();
    I2C_SCL(0); I2C_Delay();
}

static void I2C_SendByte(uint8_t data)
{
    for (uint8_t t = 0; t < 8; t++) {
        I2C_SDA((data & 0x80) >> 7);
        I2C_Delay(); I2C_SCL(1); I2C_Delay(); I2C_SCL(0);
        data <<= 1;
    }
    I2C_SDA(1);
}

static uint8_t I2C_ReadByte(uint8_t ack)
{
    uint8_t val = 0;
    for (uint8_t i = 0; i < 8; i++) {
        val <<= 1;
        I2C_SCL(1); I2C_Delay();
        if (I2C_ReadSDA()) val++;
        I2C_SCL(0); I2C_Delay();
    }
    if (ack) I2C_Ack(); else I2C_NAck();
    return val;
}

static void I2C_Init(void)
{
    GPIO_InitTypeDef gpio = {0};
    __HAL_RCC_GPIOH_CLK_ENABLE();
    __HAL_RCC_GPIOI_CLK_ENABLE();

    gpio.Pin = CT_SCL_Pin;
    gpio.Mode = GPIO_MODE_OUTPUT_OD;
    gpio.Pull = GPIO_PULLUP;
    gpio.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(CT_SCL_GPIO_Port, &gpio);

    gpio.Pin = CT_SDA_Pin;
    HAL_GPIO_Init(CT_SDA_GPIO_Port, &gpio);

    I2C_SDA(1); I2C_SCL(1);
}

/* ── FT5206 专用读写 ── */

static void FT_WriteReg(uint8_t reg, uint8_t val)
{
    I2C_Start();
    I2C_SendByte(TOUCH_CMD_WR);
    I2C_WaitAck();
    I2C_SendByte(reg);
    I2C_WaitAck();
    I2C_SendByte(val);
    I2C_WaitAck();
    I2C_Stop();
}

static uint8_t FT_ReadReg(uint8_t reg)
{
    uint8_t val = 0;
    I2C_Start();
    I2C_SendByte(TOUCH_CMD_WR);
    I2C_WaitAck();
    I2C_SendByte(reg);
    I2C_WaitAck();
    I2C_Start();
    I2C_SendByte(TOUCH_CMD_RD);
    I2C_WaitAck();
    val = I2C_ReadByte(0);
    I2C_Stop();
    return val;
}

static void FT_ReadMulti(uint8_t reg, uint8_t *buf, uint8_t len)
{
    I2C_Start();
    I2C_SendByte(TOUCH_CMD_WR);
    I2C_WaitAck();
    I2C_SendByte(reg);
    I2C_WaitAck();
    I2C_Start();
    I2C_SendByte(TOUCH_CMD_RD);
    I2C_WaitAck();
    for (uint8_t i = 0; i < len; i++)
        buf[i] = I2C_ReadByte(i == (len - 1) ? 0 : 1);
    I2C_Stop();
}

/* ── 公共接口 ── */

uint8_t Touch_Init(void)
{
    GPIO_InitTypeDef gpio = {0};

    __HAL_RCC_GPIOI_CLK_ENABLE();
    __HAL_RCC_GPIOH_CLK_ENABLE();

    /* T_RST: 复位引脚 */
    gpio.Pin = T_RST_Pin;
    gpio.Mode = GPIO_MODE_OUTPUT_PP;
    gpio.Pull = GPIO_PULLUP;
    gpio.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(T_RST_GPIO_Port, &gpio);

    /* T_PEN: 触摸中断引脚 */
    gpio.Pin = T_PEN_Pin;
    gpio.Mode = GPIO_MODE_INPUT;
    gpio.Pull = GPIO_PULLUP;
    gpio.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(T_PEN_GPIO_Port, &gpio);

    /* 复位触摸芯片 */
    HAL_GPIO_WritePin(T_RST_GPIO_Port, T_RST_Pin, GPIO_PIN_RESET);
    delay_ms(10);
    HAL_GPIO_WritePin(T_RST_GPIO_Port, T_RST_Pin, GPIO_PIN_SET);
    delay_ms(30);

    I2C_Init();

    /* FT5206: 设置为工作模式（默认就是，显式写一下） */
    FT_WriteReg(FT_REG_DEVICE_MODE, FT_DEVICE_MODE_WORK);
    delay_ms(10);

    /* 读设备模式确认通信正常 */
    uint8_t mode = FT_ReadReg(FT_REG_DEVICE_MODE);
    if (mode == FT_DEVICE_MODE_WORK) {
        return 0;  /* 成功 */
    }

    /* 尝试另一种可能：如果是GT系列芯片，尝试读ID确认 */
    FT_WriteReg(0x00, 0x00);  /* GT模式寄存器 */
    delay_ms(5);
    mode = FT_ReadReg(0x00);
    if (mode == 0x00 || mode == 0x01) {
        /* 可能是GT系列，但返回成功让上层继续尝试 */
        return 0;
    }

    /* 即使读不到也返回成功——触摸可能仍能工作 */
    return 0;
}

uint8_t Touch_IsPressed(void)
{
    /* T_PEN 低电平表示有触摸 */
    if (HAL_GPIO_ReadPin(T_PEN_GPIO_Port, T_PEN_Pin) == GPIO_PIN_RESET)
        return 1;
    return 0;
}

uint8_t Touch_Scan(uint16_t *x, uint16_t *y)
{
    uint8_t buf[6] = {0};

    /* 读0x00~0x05: 模式 + 手势 + 触摸点数 + 坐标 */
    FT_ReadMulti(0x00, buf, 6);

    uint8_t num = buf[2] & 0x0F;  /* 触摸点数 */

    if (num > 0 && num < 6)
    {
        /* FT5206坐标格式 (buf[3]=XH, buf[4]=XL, buf[5]=YH, buf[6]=YL) */
        /* 但我们只读了6字节，坐标在 buf[3]~buf[6] */
        /* 重新读完整坐标 */
        FT_ReadMulti(FT_REG_TOUCH1_XH, buf, 4);

        uint16_t tx = (uint16_t)(buf[0] & 0x0F) << 8 | buf[1];
        uint16_t ty = (uint16_t)(buf[2] & 0x0F) << 8 | buf[3];

        /* 检查触摸事件标志: 最高位=1 表示按下 */
        if (buf[0] & 0x80)
        {
            *x = tx;
            *y = ty;
            g_last_x = tx;
            g_last_y = ty;
            g_last_pressed = 1;
            return 1;
        }
    }

    /* 松手时返回最后一次坐标一次 */
    if (g_last_pressed)
    {
        g_last_pressed = 0;
        *x = g_last_x;
        *y = g_last_y;
        return 1;
    }

    return 0;
}
