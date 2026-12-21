/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.h
  * @brief          : Header for main.c file.
  *                   This file contains the common defines of the application.
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */

/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef __MAIN_H
#define __MAIN_H

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "stm32h7xx_hal.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

/* USER CODE END Includes */

/* Exported types ------------------------------------------------------------*/
/* USER CODE BEGIN ET */

/* USER CODE END ET */

/* Exported constants --------------------------------------------------------*/
/* USER CODE BEGIN EC */

/* USER CODE END EC */

/* Exported macro ------------------------------------------------------------*/
/* USER CODE BEGIN EM */

/* USER CODE END EM */

/* Exported functions prototypes ---------------------------------------------*/
void Error_Handler(void);

/* USER CODE BEGIN EFP */

/* USER CODE END EFP */

/* Private defines -----------------------------------------------------------*/
#define TASK_LED3_Pin GPIO_PIN_2
#define TASK_LED3_GPIO_Port GPIOE
#define TASK_LED4_Pin GPIO_PIN_3
#define TASK_LED4_GPIO_Port GPIOE
#define TASK_LED5_Pin GPIO_PIN_4
#define TASK_LED5_GPIO_Port GPIOE
#define TASK_LED6_Pin GPIO_PIN_5
#define TASK_LED6_GPIO_Port GPIOE
#define T_RST_Pin GPIO_PIN_8
#define T_RST_GPIO_Port GPIOI
#define KEY2_Pin GPIO_PIN_13
#define KEY2_GPIO_Port GPIOC
#define KEY_UP_Pin GPIO_PIN_0
#define KEY_UP_GPIO_Port GPIOA
#define RED_LED_Pin GPIO_PIN_0
#define RED_LED_GPIO_Port GPIOB
#define GREEN_LED_Pin GPIO_PIN_1
#define GREEN_LED_GPIO_Port GPIOB
#define CT_SCL_Pin GPIO_PIN_6
#define CT_SCL_GPIO_Port GPIOH
#define T_PEN_Pin GPIO_PIN_7
#define T_PEN_GPIO_Port GPIOH
#define KNOB5_Pin GPIO_PIN_13
#define KNOB5_GPIO_Port GPIOB
#define KNOB6_Pin GPIO_PIN_15
#define KNOB6_GPIO_Port GPIOB
#define CT_SDA_Pin GPIO_PIN_3
#define CT_SDA_GPIO_Port GPIOI
#define KNOB1_Pin GPIO_PIN_3
#define KNOB1_GPIO_Port GPIOB
#define KNOB2_Pin GPIO_PIN_4
#define KNOB2_GPIO_Port GPIOB
#define KNOB3_Pin GPIO_PIN_8
#define KNOB3_GPIO_Port GPIOB
#define KNOB4_Pin GPIO_PIN_9
#define KNOB4_GPIO_Port GPIOB
#define TASK_LED1_Pin GPIO_PIN_0
#define TASK_LED1_GPIO_Port GPIOE
#define TASK_LED2_Pin GPIO_PIN_1
#define TASK_LED2_GPIO_Port GPIOE

/* USER CODE BEGIN Private defines */

/* 外部任务指示灯（6个LED，低电平点亮） */
#define TASK_LED1_GPIO  GPIOE
#define TASK_LED2_GPIO  GPIOE
#define TASK_LED3_GPIO  GPIOE
#define TASK_LED4_GPIO  GPIOE
#define TASK_LED5_GPIO  GPIOE
#define TASK_LED6_GPIO  GPIOE

/* 任务LED引脚掩码 */
#define TASK_LED_ALL    (TASK_LED1_Pin|TASK_LED2_Pin|TASK_LED3_Pin|TASK_LED4_Pin|TASK_LED5_Pin|TASK_LED6_Pin)

/* USER CODE END Private defines */

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
