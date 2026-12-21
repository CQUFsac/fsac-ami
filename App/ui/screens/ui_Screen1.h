#ifndef UI_SCREEN1_H
#define UI_SCREEN1_H

#ifdef __cplusplus
extern "C" {
#endif

#include "lvgl.h"

void ui_Screen1_screen_init(void);
void ui_Screen1_screen_destroy(void);

/* 任务按钮高亮（纯视觉）：task_id 1~6 点亮对应按钮，0 全部熄灭。
 * 由 ami_manager 的 AMI_HighlightTask() 调用 */
void ui_HighlightTask(uint8_t task_id);

extern lv_obj_t *ui_Screen1;
extern lv_obj_t *ui_Label_title;
extern lv_obj_t *ui_Label_STATE_PRESENTATION;
extern lv_obj_t *ui_Label_task_presentation;
extern lv_obj_t *ui_Label_TIME_PRESENTATION;
extern lv_obj_t *ui_Label_speed_presentation;
extern lv_obj_t *ui_Label_voltage_hv_presentation;
extern lv_obj_t *ui_Label_voltage_lv_presentation;
extern lv_obj_t *ui_Label_fault_presentation;

/* 兼容旧代码：无按钮/滑条 */
extern lv_obj_t *ui_Button_ACCELERATION;
extern lv_obj_t *ui_Button_SKIDPAD;
extern lv_obj_t *ui_Button_TRACKDRIVE;
extern lv_obj_t *ui_Button_EBS_TEST;
extern lv_obj_t *ui_Button_INSPECTION;
extern lv_obj_t *ui_Button_MANUAL_DRIVING;
extern lv_obj_t *ui_Slider_timer;
extern lv_obj_t *ui_Slider_state;

#ifdef __cplusplus
}
#endif

#endif
