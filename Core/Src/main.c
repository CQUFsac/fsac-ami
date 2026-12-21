/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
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
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "usb_device.h"
#include "ltdc.h"
#include "dma2d.h"
#include "tim.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "app_encoder.h"
#include "app_led.h"
#include "ami_manager.h"
#include "usb_protocol.h"
#include "sdram.h"
#include "lcd_drv.h"
#include "touch_drv.h"
#include "lvgl.h"
#include "lv_port_disp.h"
#include "lv_port_indev.h"
#include "ui.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define KNOB_CONFIRM_MS        4000U
#define KNOB_NEUTRAL_MS         500U
/* 上电检测旋钮位置：读到某有效档后需连续稳定这么久才采信（上电瞬间有电气毛刺） */
#define BOOT_KNOB_STABLE_MS     100U
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
static uint8_t  g_knob_last_pos = 0;
static uint32_t g_knob_stable_time = 0;
static uint8_t  g_knob_exit_mode = 0;
static uint32_t g_last_lvgl_tick = 0;
static uint32_t g_task_timer_start = 0;
static uint8_t  g_timer_running = 0;
static uint16_t g_last_shown_speed = 0xFFFF;
static uint16_t g_last_shown_voltage_hv = 0xFFFF;
static uint16_t g_last_shown_voltage_lv = 0xFFFF;

static uint8_t  g_touch_was_down = 0;
static uint16_t g_touch_down_x   = 0;
static uint16_t g_touch_down_y   = 0;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MPU_Config(void);
static void MX_GPIO_Init(void);
/* USER CODE BEGIN PFP */
static void Knob_Handle(void);
static void Touch_KeyScan(void);
static void Touch_HandleTap(uint16_t sx, uint16_t sy);
static void AMI_ProcessEvents(void);
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MPU Configuration--------------------------------------------------------*/
  MPU_Config();

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */
  HAL_GPIO_WritePin(RED_LED_GPIO_Port, RED_LED_Pin, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(GREEN_LED_GPIO_Port, GREEN_LED_Pin, GPIO_PIN_RESET);
  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_USB_DEVICE_Init();
  /* USER CODE BEGIN 2 */
  HAL_GPIO_WritePin(GPIOE, TASK_LED_ALL, GPIO_PIN_SET);

  /* 显示子系统：SDRAM → LTDC → DMA2D → 背光 PWM → LCD */
  SDRAM_Init();
  MX_LTDC_Init();
  MX_DMA2D_Init();
  MX_TIM3_Init();
  HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_2);

  LCD_Init();
  LCD_Backlight(0);

  /* LVGL + 极简文字 UI */
  lv_init();
  lv_port_disp_init();
  lv_port_indev_init();
  ui_init();

  AMI_Init();
  USB_Protocol_Init();

  g_last_lvgl_tick = HAL_GetTick();

  /* 多轮渲染，确保文字完整显示后再开背光 */
  lv_tick_inc(5);
  for (int lv_i = 0; lv_i < 8; lv_i++) {
    lv_task_handler();
    lv_tick_inc(5);
  }
  LCD_Backlight(100);
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
    uint32_t now = HAL_GetTick();

    lv_tick_inc(now - g_last_lvgl_tick);
    g_last_lvgl_tick = now;

    Knob_Handle();
    Touch_KeyScan();
    AMI_ProcessEvents();

    USB_ProcessRx();
    if (g_usb_fault_flag) {
      g_usb_fault_flag = 0;
      AMI_SetFault(g_usb_fault_code);
    }
    /* IPC 传感器/节点故障（USB 0x18）：只刷新右侧 FAULT 信息行，不改状态、不发 ESTOP */
    if (g_usb_ipc_fault) {
      g_usb_ipc_fault = 0;
      AMI_UpdateIpcFault(g_usb_ipc_fault_sen, g_usb_ipc_fault_nod, g_usb_ipc_fault_vcu);
    }
    /* 任务完成通知（IPC → USB 0x16 TASK_DONE）：完成判据在 IPC 侧，
       这里只负责切状态与显示，AMI 不再回发 0x04。 */
    if (g_usb_task_done) {
      g_usb_task_done = 0;
      AMI_OnTaskDone(g_usb_task_done_code);
    }
    /* 任务真正开跑（IPC 在 Go 之后才发 USB 0x17 TASK_RUN）：
       此时才把显示切到 RUNNING 并开始计时 —— 避免"还没 Go 就显示在跑"。 */
    if (g_usb_task_run) {
      g_usb_task_run = 0;
      AMI_OnTaskRun(g_usb_task_run_id);
    }
    if (g_usb_speed != g_last_shown_speed) {
      g_last_shown_speed = g_usb_speed;
      AMI_UpdateSpeed(g_usb_speed);
    }
    if (g_usb_voltage_hv != g_last_shown_voltage_hv) {
      g_last_shown_voltage_hv = g_usb_voltage_hv;
      AMI_UpdateVoltageHV(g_usb_voltage_hv);
    }
    if (g_usb_voltage_lv != g_last_shown_voltage_lv) {
      g_last_shown_voltage_lv = g_usb_voltage_lv;
      AMI_UpdateVoltageLV(g_usb_voltage_lv);
    }

    lv_task_handler();
    HAL_Delay(5);
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Supply configuration update enable
  */
  HAL_PWREx_ConfigSupply(PWR_LDO_SUPPLY);

  /** Configure the main internal regulator output voltage
  */
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE0);

  while(!__HAL_PWR_GET_FLAG(PWR_FLAG_VOSRDY)) {}

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI48|RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_DIV1;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.HSI48State = RCC_HSI48_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI;
  RCC_OscInitStruct.PLL.PLLM = 4;
  RCC_OscInitStruct.PLL.PLLN = 60;
  RCC_OscInitStruct.PLL.PLLP = 2;
  RCC_OscInitStruct.PLL.PLLQ = 2;
  RCC_OscInitStruct.PLL.PLLR = 2;
  RCC_OscInitStruct.PLL.PLLRGE = RCC_PLL1VCIRANGE_3;
  RCC_OscInitStruct.PLL.PLLVCOSEL = RCC_PLL1VCOWIDE;
  RCC_OscInitStruct.PLL.PLLFRACN = 0;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2
                              |RCC_CLOCKTYPE_D3PCLK1|RCC_CLOCKTYPE_D1PCLK1;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.SYSCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_HCLK_DIV4;
  RCC_ClkInitStruct.APB3CLKDivider = RCC_APB3_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_APB1_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_APB2_DIV1;
  RCC_ClkInitStruct.APB4CLKDivider = RCC_APB4_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_1) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};
  /* USER CODE BEGIN MX_GPIO_Init_1 */

  /* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOE_CLK_ENABLE();
  __HAL_RCC_GPIOI_CLK_ENABLE();
  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();
  __HAL_RCC_GPIOH_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOE, TASK_LED3_Pin|TASK_LED4_Pin|TASK_LED5_Pin|TASK_LED6_Pin
                          |TASK_LED1_Pin|TASK_LED2_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOI, T_RST_Pin|CT_SDA_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOB, RED_LED_Pin|GREEN_LED_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(CT_SCL_GPIO_Port, CT_SCL_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pins : TASK_LED3_Pin TASK_LED4_Pin TASK_LED5_Pin TASK_LED6_Pin
                           TASK_LED1_Pin TASK_LED2_Pin */
  GPIO_InitStruct.Pin = TASK_LED3_Pin|TASK_LED4_Pin|TASK_LED5_Pin|TASK_LED6_Pin
                          |TASK_LED1_Pin|TASK_LED2_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOE, &GPIO_InitStruct);

  /*Configure GPIO pins : T_RST_Pin CT_SDA_Pin */
  GPIO_InitStruct.Pin = T_RST_Pin|CT_SDA_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOI, &GPIO_InitStruct);

  /*Configure GPIO pin : KEY2_Pin */
  GPIO_InitStruct.Pin = KEY2_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(KEY2_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pin : KEY_UP_Pin */
  GPIO_InitStruct.Pin = KEY_UP_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(KEY_UP_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pins : RED_LED_Pin GREEN_LED_Pin */
  GPIO_InitStruct.Pin = RED_LED_Pin|GREEN_LED_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  /*Configure GPIO pin : CT_SCL_Pin */
  GPIO_InitStruct.Pin = CT_SCL_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(CT_SCL_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pin : T_PEN_Pin */
  GPIO_InitStruct.Pin = T_PEN_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(T_PEN_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pins : KNOB5_Pin KNOB6_Pin KNOB1_Pin KNOB2_Pin
                           KNOB3_Pin KNOB4_Pin */
  GPIO_InitStruct.Pin = KNOB5_Pin|KNOB6_Pin|KNOB1_Pin|KNOB2_Pin
                          |KNOB3_Pin|KNOB4_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  /*Configure GPIO pins : PB6 PB7 */
  GPIO_InitStruct.Pin = GPIO_PIN_6|GPIO_PIN_7;
  GPIO_InitStruct.Mode = GPIO_MODE_AF_OD;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  GPIO_InitStruct.Alternate = GPIO_AF4_I2C1;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  /* USER CODE BEGIN MX_GPIO_Init_2 */
  GPIO_InitStruct.Pin = KNOB5_Pin|KNOB6_Pin|KNOB1_Pin|KNOB2_Pin
                          |KNOB3_Pin|KNOB4_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  HAL_GPIO_WritePin(GPIOE, TASK_LED_ALL, GPIO_PIN_SET);
  /* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */

/*
 * 旋钮控制（与 ami 工程行为一致）
 *   IDLE:     转到档位 1~6 → AMI_TaskSelect → USB TYPE=0x01 + UI 高亮
 *   SELECTED: 切换档位 → 重新选择任务
 *   RUNNING / FINISHED: 转动 → 取消任务并进入 exit latch
 */
static void Knob_Handle(void)
{
  uint32_t now = HAL_GetTick();
  uint8_t pos = Knob_Scan();
  AMI_State_t state = AMI_GetState();

  /* 0xFF = 档位切换毛刺，保持当前状态不动 */
  if (pos == 0xFFU) return;

  /* ★ 2026-10-29：上电检测旋钮位置（车检规则要求"先扭旋钮再上电"）。
     旋钮是绝对式 7 档开关，上电即可读到物理档位；但要先"稳定"一段时间再采信，
     避免上电瞬间的电气毛刺读错档（读错 = 上电就选中错误任务，Go 之后会跑错任务）。
     USB 也要等枚举完成才能发帧（见 USB_IsReady），故分两步：
       ① 采信档位 → 记下待上报；② 等 USB 就绪 → AMI_TaskSelect(pos)。
     注意：不动原来的"boot_done 只点灯、不选任务"行为——选任务改为延迟执行。 */
  static uint8_t  boot_done = 0;
  static uint8_t  boot_cand = 0;      /* 候选档位 */
  static uint32_t boot_tick = 0;      /* 稳定计时起点 / 等 USB 的起点 */
  static uint8_t  boot_sel  = 0;      /* 待上报的任务号（0 = 无需上报） */

  if (!boot_done) {
    if (pos != boot_cand) {           /* 档位变化（含首次读到）→ 重新计时 */
      boot_cand = pos;
      boot_tick = now;
      return;
    }
    if ((now - boot_tick) < BOOT_KNOB_STABLE_MS) return;   /* 还没稳 */
    boot_done = 1;
    g_knob_last_pos = pos;
    g_knob_stable_time = 0;
    LED_Task_Set(pos);
    if (pos >= 1U && pos <= 6U) { boot_sel = pos; boot_tick = now; }
    return;
  }

  /* 上电时旋钮已停在某个任务档 → USB 枚举完成后补发一次"选中任务"。
     ★ 2026-10-31：不设超时、也不 return 等 —— 工控机可能比 AMI 晚几十秒才枚举完 USB，
       所以这次补发要一直"欠着"，直到 USB 就绪再发；等待期间旋钮照常可用（不卡死）。
       （原来设了 3s 超时，工控机后上电时会直接把补发丢掉 —— 表现就是"上电检测失效"。）
       若操作员在等待期间自己转了旋钮，则以旋钮为准，本次补发作废。 */
  if (boot_sel && USB_IsReady()) {
    uint8_t p = boot_sel;
    boot_sel = 0;
    AMI_TaskSelect(p);
    /* 复用现有"停留 4s 自动确认"逻辑 ⇒ 上电后约 4s 自动进入 ARMED（再等 IPC 的 0x17 才 RUNNING）。
       若只想选中、不要自动确认（变体 A），把下面这行删掉即可。 */
    g_knob_stable_time = now;
  }

  if (pos != g_knob_last_pos) {
    g_knob_last_pos = pos;
    g_knob_stable_time = 0;
    boot_sel = 0;                 /* 操作员自己动了旋钮 ⇒ 上电补发作废 */

    if (state == AMI_STATE_TASK_RUNNING || state == AMI_STATE_TASK_FINISHED) {
      g_timer_running = 0;
      AMI_TaskCancel();
      AMI_UpdateTimer(0);
      AMI_UpdateSpeed(0);
      g_last_shown_speed = 0;
      g_knob_exit_mode = 1;
    } else if (g_knob_exit_mode) {
      g_knob_exit_mode = 0;
    } else if (pos == 0) {
      /* 第7档（NONE）：取消当前选择/装填，回到IDLE */
      if (state == AMI_STATE_TASK_SELECTED || state == AMI_STATE_TASK_ARMED) {
        AMI_TaskCancel();
        LED_Task_Set(0);
        AMI_UpdateTimer(0);
        AMI_UpdateSpeed(0);
        g_last_shown_speed = 0;
      }
    } else {
      AMI_TaskSelect(pos);
      g_knob_stable_time = now;
    }

    LED_Task_Set(pos);
    return;
  }

  if (g_knob_stable_time > 0 && state == AMI_STATE_TASK_SELECTED &&
      (now - g_knob_stable_time) >= 4000U) {
    AMI_TaskConfirm();
    g_knob_stable_time = 0;
  }

  LED_Task_Set(pos);
}

static void AMI_ProcessEvents(void)
{
  uint32_t now = HAL_GetTick();
  static uint32_t last_timer_update = 0;

  if (AMI_GetState() == AMI_STATE_TASK_RUNNING) {
    if (!g_timer_running) {
      g_task_timer_start = now;
      g_timer_running = 1;
      last_timer_update = 0;
      AMI_UpdateSlider_State(AMI_STATE_TASK_RUNNING, 0);
    }

    if (now - last_timer_update >= 50U) {
      uint32_t elapsed = now - g_task_timer_start;
      AMI_UpdateTimer(elapsed);
      AMI_UpdateSlider_Timer(elapsed);
      AMI_UpdateSlider_State(AMI_STATE_TASK_RUNNING, elapsed);
      last_timer_update = now;
    }
  } else if (g_timer_running) {
    g_timer_running = 0;
    last_timer_update = 0;
  }
}

static void Touch_KeyScan(void)
{
  uint8_t is_down = Touch_IsPressed();
  uint16_t raw_x, raw_y;

  if (is_down) {
    if (!g_touch_was_down) {
      if (Touch_Scan(&raw_x, &raw_y)) {
        g_touch_down_x = (uint16_t)((uint32_t)raw_x * LCD_WIDTH  / 4096U);
        g_touch_down_y = (uint16_t)((uint32_t)raw_y * LCD_HEIGHT / 4096U);
      }
      g_touch_was_down = 1;
    }
  } else if (g_touch_was_down) {
    g_touch_was_down = 0;
    if (Touch_Scan(&raw_x, &raw_y)) {
      g_touch_down_x = (uint16_t)((uint32_t)raw_x * LCD_WIDTH  / 4096U);
      g_touch_down_y = (uint16_t)((uint32_t)raw_y * LCD_HEIGHT / 4096U);
    }
    Touch_HandleTap(g_touch_down_x, g_touch_down_y);
  }
}

/*
 * Touch_HandleTap — 与 ami 一致：按触屏坐标 + 当前 AMI 状态执行操作
 * 区域坐标按 800x480（SX/SY 自 480x272 缩放）
 */
static void Touch_HandleTap(uint16_t sx, uint16_t sy)
{
  AMI_State_t state = AMI_GetState();

  switch (state) {

  /* IDLE: 点击左侧任务按钮选择任务 */
  case AMI_STATE_IDLE: {
    if (sx <= 200U && sy >= 55U && sy <= 470U) {
      uint8_t task = 0;
           if (sy < 120U) task = 1;  /* Acceleration */
      else if (sy < 190U) task = 2;  /* Skidpad */
      else if (sy < 260U) task = 3;  /* Trackdrive */
      else if (sy < 330U) task = 4;  /* EBS Test */
      else if (sy < 401U) task = 5;  /* Inspection */
      else               task = 6;  /* Manual Driving */

      if (task >= 1U && task <= 6U) {
        AMI_TaskSelect(task);
        LED_Task_Set(task);
        AMI_SetIndicatorBlink(1);
      }
    }
    break;
  }

  /* TASK_SELECTED: 重选任务 / 确认 / 取消 */
  case AMI_STATE_TASK_SELECTED: {
    if (sx <= 200U && sy >= 55U && sy <= 470U) {
      uint8_t task = 0;
           if (sy < 120U) task = 1;
      else if (sy < 190U) task = 2;
      else if (sy < 260U) task = 3;
      else if (sy < 330U) task = 4;
      else if (sy < 401U) task = 5;
      else               task = 6;

      if (task >= 1U && task <= 6U) {
        AMI_TaskSelect(task);
        LED_Task_Set(task);
        AMI_SetIndicatorBlink(1);
      }
      break;
    }
    /* Confirm: x=580~800, y=355~405 */
    if (sx >= 580U && sx <= 800U && sy >= 355U && sy <= 405U) {
      if (AMI_GetSelectedTask() != 0) {
        AMI_TaskConfirm();
        AMI_SetIndicatorBlink(0);
      }
      break;
    }
    /* Cancel: x=580~800, y=408~458 */
    if (sx >= 580U && sx <= 800U && sy >= 408U && sy <= 458U) {
      AMI_TaskCancel();
      LED_Task_Set(0);
      AMI_SetIndicatorBlink(0);
      AMI_UpdateTimer(0);
      AMI_UpdateSpeed(0);
      g_last_shown_speed = 0;
    }
    break;
  }

  /* TASK_ARMED（已装填、等 IPC 在 Go 之后报 RUN）：可重选任务 / 取消。
     Confirm 不再需要（已经在等 Go）—— 现在点 Confirm 也只重发一次幂等的 TASK_START。 */
  case AMI_STATE_TASK_ARMED: {
    if (sx <= 200U && sy >= 55U && sy <= 470U) {
      uint8_t task = 0;
           if (sy < 120U) task = 1;
      else if (sy < 190U) task = 2;
      else if (sy < 260U) task = 3;
      else if (sy < 330U) task = 4;
      else if (sy < 401U) task = 5;
      else               task = 6;

      if (task >= 1U && task <= 6U) {
        AMI_TaskSelect(task);
        LED_Task_Set(task);
      }
      break;
    }
    /* Cancel: x=580~800, y=408~458 */
    if (sx >= 580U && sx <= 800U && sy >= 408U && sy <= 458U) {
      AMI_TaskCancel();
      LED_Task_Set(0);
      AMI_SetIndicatorBlink(0);
      AMI_UpdateTimer(0);
      AMI_UpdateSpeed(0);
      g_last_shown_speed = 0;
    }
    break;
  }

  /* TASK_RUNNING: 点 Cancel 取消 */
  case AMI_STATE_TASK_RUNNING: {
    if (sx >= 580U && sx <= 800U && sy >= 408U && sy <= 458U) {
      g_timer_running = 0;
      AMI_TaskCancel();
      LED_Task_Set(0);
      AMI_SetIndicatorBlink(0);
      AMI_UpdateTimer(0);
      AMI_UpdateSpeed(0);
      g_last_shown_speed = 0;
    }
    break;
  }

  /* TASK_FINISHED: 点 Cancel 返回 IDLE */
  case AMI_STATE_TASK_FINISHED: {
    if (sx >= 580U && sx <= 800U && sy >= 408U && sy <= 458U) {
      AMI_TaskCancel();
      LED_Task_Set(0);
      AMI_SetIndicatorBlink(0);
      AMI_UpdateTimer(0);
      AMI_UpdateSpeed(0);
      g_last_shown_speed = 0;
    }
    break;
  }

  /* FAULT: 任意点击清除故障 */
  case AMI_STATE_FAULT:
    AMI_ClearFault();
    break;

  default:
    break;
  }
}

/* USER CODE END 4 */

 /* MPU Configuration */

void MPU_Config(void)
{
  MPU_Region_InitTypeDef MPU_InitStruct = {0};

  /* Disables the MPU */
  HAL_MPU_Disable();

  /** Initializes and configures the Region and the memory to be protected
  */
  MPU_InitStruct.Enable = MPU_REGION_ENABLE;
  MPU_InitStruct.Number = MPU_REGION_NUMBER0;
  MPU_InitStruct.BaseAddress = 0x0;
  MPU_InitStruct.Size = MPU_REGION_SIZE_4GB;
  MPU_InitStruct.SubRegionDisable = 0x87;
  MPU_InitStruct.TypeExtField = MPU_TEX_LEVEL0;
  MPU_InitStruct.AccessPermission = MPU_REGION_NO_ACCESS;
  MPU_InitStruct.DisableExec = MPU_INSTRUCTION_ACCESS_DISABLE;
  MPU_InitStruct.IsShareable = MPU_ACCESS_SHAREABLE;
  MPU_InitStruct.IsCacheable = MPU_ACCESS_NOT_CACHEABLE;
  MPU_InitStruct.IsBufferable = MPU_ACCESS_NOT_BUFFERABLE;

  HAL_MPU_ConfigRegion(&MPU_InitStruct);

  /* SDRAM framebuffer: Normal, non-cacheable (LTDC + CPU share FB) */
  MPU_InitStruct.Enable = MPU_REGION_ENABLE;
  MPU_InitStruct.Number = MPU_REGION_NUMBER1;
  MPU_InitStruct.BaseAddress = 0xC0000000;
  MPU_InitStruct.Size = MPU_REGION_SIZE_32MB;
  MPU_InitStruct.SubRegionDisable = 0x00;
  MPU_InitStruct.TypeExtField = MPU_TEX_LEVEL1;
  MPU_InitStruct.AccessPermission = MPU_REGION_FULL_ACCESS;
  MPU_InitStruct.DisableExec = MPU_INSTRUCTION_ACCESS_DISABLE;
  MPU_InitStruct.IsShareable = MPU_ACCESS_NOT_SHAREABLE;
  MPU_InitStruct.IsCacheable = MPU_ACCESS_NOT_CACHEABLE;
  MPU_InitStruct.IsBufferable = MPU_ACCESS_NOT_BUFFERABLE;
  HAL_MPU_ConfigRegion(&MPU_InitStruct);

  /* Enables the MPU */
  HAL_MPU_Enable(MPU_PRIVILEGED_DEFAULT);

}

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  (void)file;
  (void)line;
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
