#ifndef __AMI_MANAGER_H
#define __AMI_MANAGER_H

#include "main.h"

/* AMI system states */
typedef enum {
    AMI_STATE_INIT,
    AMI_STATE_IDLE,
    AMI_STATE_TASK_SELECTED,
    AMI_STATE_TASK_ARMED,     /* 已确认(装填)、等 IPC 在 Go 之后上报"真正开跑" */
    AMI_STATE_TASK_RUNNING,
    AMI_STATE_TASK_FINISHED,
    AMI_STATE_FAULT
} AMI_State_t;

/* Task IDs matching UI buttons / 6-position knob (1-based) */
#define TASK_ACCEL       1
#define TASK_SKIDPAD     2
#define TASK_TRACKDRIVE  3
#define TASK_EBS_TEST    4
#define TASK_INSPECTION  5
#define TASK_MANUAL      6

/* 任务运行时长（ms），用于进度条计算 */
#define TASK_RUN_DURATION_MS  15000

void AMI_Init(void);
void AMI_TaskSelect(uint8_t task_id);
void AMI_TaskConfirm(void);
void AMI_OnTaskRun(uint8_t task_id);   /* IPC 经 USB 0x17 通知：任务真正开跑 */
void AMI_TaskCancel(void);
void AMI_SetState(AMI_State_t state);
void AMI_UpdateTimer(uint32_t elapsed_ms);
void AMI_UpdateSpeed(uint16_t speed);
void AMI_UpdateVoltageHV(uint16_t voltage);
void AMI_UpdateVoltageLV(uint16_t voltage);
void AMI_UpdateFault(uint8_t fault_code);
void AMI_SetFault(uint8_t fault_code);
void AMI_ClearFault(void);
void AMI_UpdateIpcFault(uint8_t sen_bits, uint8_t nod_bits, uint8_t vcu_code);  /* 只更新 FAULT 信息行 */

void AMI_SetIndicatorBlink(uint8_t enable);
uint8_t AMI_GetSelectedTask(void);
AMI_State_t AMI_GetState(void);
void AMI_ToggleIndicator(void);
void AMI_OnTaskDone(uint8_t result);
void AMI_CycleTask(int8_t direction);
void AMI_HighlightTask(uint8_t task_id);

void AMI_UpdateSlider_Timer(uint32_t elapsed_ms);
void AMI_UpdateSlider_State(AMI_State_t state, uint32_t elapsed_ms);
void AMI_UpdateSlider_BySpeedProgress(uint16_t index, uint16_t total);

#endif
