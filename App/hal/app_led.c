#include "app_led.h"

void LED_SetRed(uint8_t on)
{
    HAL_GPIO_WritePin(RED_LED_GPIO_Port, RED_LED_Pin,
                      on ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

void LED_SetGreen(uint8_t on)
{
    HAL_GPIO_WritePin(GREEN_LED_GPIO_Port, GREEN_LED_Pin,
                      on ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

void LED_RedToggle(void)
{
    HAL_GPIO_TogglePin(RED_LED_GPIO_Port, RED_LED_Pin);
}

void LED_GreenToggle(void)
{
    HAL_GPIO_TogglePin(GREEN_LED_GPIO_Port, GREEN_LED_Pin);
}

/* 外部任务指示灯引脚表（索引1~6对应Task1~6） */
static const uint16_t g_task_led_pins[] = {
    0,                /* [0] 占位 */
    TASK_LED1_Pin,    /* [1] Task1 — PE0 */
    TASK_LED2_Pin,    /* [2] Task2 — PE1 */
    TASK_LED3_Pin,    /* [3] Task3 — PE2 */
    TASK_LED4_Pin,    /* [4] Task4 — PE3 */
    TASK_LED5_Pin,    /* [5] Task5 — PE4 */
    TASK_LED6_Pin,    /* [6] Task6 — PE5 */
};

void LED_Task_Set(uint8_t task_id)
{
    /* 先全部熄灭（高电平） */
    HAL_GPIO_WritePin(GPIOE, TASK_LED_ALL, GPIO_PIN_SET);

    /* 再点亮指定任务（1~6），task_id=0则全灭 */
    if (task_id >= 1 && task_id <= 6) {
        HAL_GPIO_WritePin(TASK_LED1_GPIO, g_task_led_pins[task_id], GPIO_PIN_RESET);
    }
}
