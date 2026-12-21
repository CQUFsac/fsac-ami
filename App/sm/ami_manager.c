/**
 * @file ami_manager.c
 * AMI 状态机管理 + UI更新（赛车仪表盘风格）
 */

#include "ami_manager.h"
#include "lvgl.h"
#include "screens/ui_Screen1.h"
#include "usb_protocol.h"
#include <stdio.h>
#include <string.h>

/* ── 颜色定义（白底主题，与 ui_Screen1.c 亮色调板配套；仅改色值不改逻辑）──
 * 原霓虹高饱和色在白底上对比度不足(<2.5:1)，全部换为深色变体：
 * 青色用于 FINISHED 状态染色 / 绿绿用于 RUNNING 与 FAULT=NONE 文字 /
 * 橙色用于任务名文字 / 黄色仅作深色 chip 的 SELECTED 高亮可保留原值 */
#define CLR_CYAN     0x0369A1
#define CLR_GREEN    0x0F9D58
#define CLR_ORANGE   0xB45309
#define CLR_YELLOW   0xFFD700
#define CLR_RED      0xD93025
#define CLR_WHITE    0xFFFFFF
#define CLR_GRAY     0x64748B

static AMI_State_t g_ami_state = AMI_STATE_INIT;
static uint8_t g_selected_task = 0;
static uint8_t g_ipc_fault_sen = 0;      /* IPC 传感器故障位缓存（变化检测用） */
static uint8_t g_ipc_fault_nod = 0;
static uint8_t g_ipc_fault_vcu = 0;      /* VCU Fault_Info 原码缓存 */
static char    g_ipc_fault_buf[24];      /* static：不占用那 1KB 栈 */

static const char *task_names[] = {
    "NONE",
    "ACCEL",
    "SKIDPAD",
    "TRACKDRIVE",
    "EBS TEST",
    "INSPECTION",
    "MANUAL",
};

/**
 * @brief 更新 STATE 显示，根据状态改变颜色和背景
 */
static void ui_set_state(const char *state)
{
    if (!ui_Label_STATE_PRESENTATION) return;

    lv_label_set_text(ui_Label_STATE_PRESENTATION, state);

    /* 根据状态设置主题色 */
    lv_color_t accent_color;
    if (strcmp(state, "IDLE") == 0)         accent_color = lv_color_hex(CLR_GRAY);
    else if (strcmp(state, "SELECTED") == 0) accent_color = lv_color_hex(CLR_YELLOW);
    else if (strcmp(state, "RUNNING") == 0)  accent_color = lv_color_hex(CLR_GREEN);
    else if (strcmp(state, "FINISHED") == 0) accent_color = lv_color_hex(CLR_CYAN);
    else if (strcmp(state, "FAULT") == 0)    accent_color = lv_color_hex(CLR_RED);
    else if (strcmp(state, "FAIL") == 0)     accent_color = lv_color_hex(CLR_RED);
    else                                    accent_color = lv_color_hex(CLR_CYAN);

    /* 文字始终使用白色，确保在任何背景下清晰可见 */
    lv_obj_set_style_text_color(ui_Label_STATE_PRESENTATION,
                                lv_color_hex(CLR_WHITE), LV_PART_MAIN);

    /* 更新STATE标签背景色（父容器） */
    lv_obj_t *parent = lv_obj_get_parent(ui_Label_STATE_PRESENTATION);
    if (parent) {
        lv_obj_set_style_bg_color(parent, accent_color, LV_PART_MAIN);
        lv_obj_set_style_bg_opa(parent, LV_OPA_40, LV_PART_MAIN);
        lv_obj_set_style_border_color(parent, accent_color, LV_PART_MAIN);
        lv_obj_set_style_border_opa(parent, LV_OPA_80, LV_PART_MAIN);
    }
}

/**
 * @brief 更新 TASK 显示
 */
static void ui_set_task(const char *task)
{
    if (!ui_Label_task_presentation) return;

    lv_label_set_text(ui_Label_task_presentation, task);

    /* 任务名称颜色：有任务时橙色，无任务时灰色 */
    lv_color_t color = (strcmp(task, "NONE") == 0)
                       ? lv_color_hex(CLR_GRAY)
                       : lv_color_hex(CLR_ORANGE);
    lv_obj_set_style_text_color(ui_Label_task_presentation, color, LV_PART_MAIN);
}

void AMI_Init(void)
{
    g_selected_task = 0;
    AMI_SetState(AMI_STATE_IDLE);
    ui_set_task("NONE");
    ui_set_state("IDLE");

    if (ui_Label_TIME_PRESENTATION) {
        lv_label_set_text(ui_Label_TIME_PRESENTATION, "00:00.00");
    }
    if (ui_Label_speed_presentation) {
        lv_label_set_text(ui_Label_speed_presentation, "0");
    }
    if (ui_Label_voltage_hv_presentation) {
        lv_label_set_text(ui_Label_voltage_hv_presentation, "0.0 V");
    }
    if (ui_Label_voltage_lv_presentation) {
        lv_label_set_text(ui_Label_voltage_lv_presentation, "0.0 V");
    }
    if (ui_Label_fault_presentation) {
        lv_label_set_text(ui_Label_fault_presentation, "NONE");
        lv_obj_set_style_text_color(ui_Label_fault_presentation,
                                    lv_color_hex(CLR_GREEN), LV_PART_MAIN);
    }
}

void AMI_TaskSelect(uint8_t task_id)
{
    if (task_id < 1 || task_id > 6) return;
    g_selected_task = task_id;

    AMI_HighlightTask(task_id);
    ui_set_task(task_names[task_id]);
    ui_set_state("SELECTED");

    AMI_SetState(AMI_STATE_TASK_SELECTED);
    AMI_UpdateSlider_State(AMI_STATE_TASK_SELECTED, 0);

    USB_SendTaskID(task_id);
}

void AMI_TaskConfirm(void)
{
    if (g_selected_task == 0) return;

    /* ★ 2026-10-29 与 IPC 的 ARM/RUN 两段式对齐：确认只代表"装填完成、等 Go"，
       不再直接进 RUNNING。真正开跑由 IPC 在 Go 之后发 USB 0x17 TASK_RUN 通知，
       收到后才切 RUNNING 并开始计时（见 AMI_OnTaskRun / main.c 主循环）。 */
    AMI_SetState(AMI_STATE_TASK_ARMED);
    ui_set_state("ARMED");
    AMI_UpdateSlider_State(AMI_STATE_TASK_ARMED, 0);
    USB_SendStart(g_selected_task);
}

void AMI_OnTaskRun(uint8_t task_id)
{
    /* IPC 通知：任务真正开跑（Go 已生效、任务进程已拉起）。
       仅当"当前选中的就是它、且仍在 SELECTED/ARMED"时才切 RUNNING ——
       进入 RUNNING 后 AMI_ProcessEvents() 会自动起计时，所以计时起点 = Go。 */
    if (task_id < 1U || task_id > 6U) return;
    if (g_selected_task != task_id) return;

    AMI_State_t st = AMI_GetState();
    if (st != AMI_STATE_TASK_SELECTED && st != AMI_STATE_TASK_ARMED) return;

    AMI_SetState(AMI_STATE_TASK_RUNNING);
    ui_set_state("RUNNING");
    AMI_UpdateSlider_State(AMI_STATE_TASK_RUNNING, 0);
}

void AMI_TaskCancel(void)
{
    uint8_t task_id = g_selected_task;

    AMI_HighlightTask(0);
    g_selected_task = 0;

    ui_set_task("NONE");
    ui_set_state("IDLE");
    AMI_SetState(AMI_STATE_IDLE);

    USB_SendEStop(task_id);
    AMI_UpdateSlider_Timer(0);
    AMI_UpdateSlider_State(AMI_STATE_IDLE, 0);
}

void AMI_SetState(AMI_State_t state)
{
    g_ami_state = state;
}

void AMI_UpdateTimer(uint32_t elapsed_ms)
{
    uint16_t sec = (uint16_t)(elapsed_ms / 1000U);
    uint16_t min = (uint16_t)(sec / 60U);
    sec %= 60U;
    uint16_t msec = (uint16_t)((elapsed_ms % 1000U) / 10U);
    char buf[24];
    snprintf(buf, sizeof(buf), "%02d:%02d.%02d", min, sec, msec);
    if (ui_Label_TIME_PRESENTATION) {
        lv_label_set_text(ui_Label_TIME_PRESENTATION, buf);
    }
}

void AMI_UpdateSpeed(uint16_t speed)
{
    char buf[24];
    snprintf(buf, sizeof(buf), "%d", speed);
    if (ui_Label_speed_presentation) {
        lv_label_set_text(ui_Label_speed_presentation, buf);
    }
}

void AMI_UpdateVoltageHV(uint16_t voltage)
{
    char buf[24];
    snprintf(buf, sizeof(buf), "%d.%d V", voltage / 10, voltage % 10);
    if (ui_Label_voltage_hv_presentation) {
        lv_label_set_text(ui_Label_voltage_hv_presentation, buf);
    }
}

void AMI_UpdateVoltageLV(uint16_t voltage)
{
    char buf[24];
    snprintf(buf, sizeof(buf), "%d.%d V", voltage / 10, voltage % 10);
    if (ui_Label_voltage_lv_presentation) {
        lv_label_set_text(ui_Label_voltage_lv_presentation, buf);
    }
}

void AMI_UpdateFault(uint8_t fault_code)
{
    if (!ui_Label_fault_presentation) return;

    if (fault_code == 0) {
        lv_label_set_text(ui_Label_fault_presentation, "NONE");
        lv_obj_set_style_text_color(ui_Label_fault_presentation,
                                    lv_color_hex(CLR_GREEN), LV_PART_MAIN);
    } else {
        char buf[24];
        snprintf(buf, sizeof(buf), "0x%02X", fault_code);
        lv_label_set_text(ui_Label_fault_presentation, buf);
        lv_obj_set_style_text_color(ui_Label_fault_presentation,
                                    lv_color_hex(CLR_RED), LV_PART_MAIN);
    }
}

/* 有界追加一个故障短名（放不下就不放，避免 24B 缓冲溢出） */
static void ipc_fault_append(char *buf, uint8_t *len, const char *name)
{
    uint8_t n = (uint8_t)strlen(name);
    if ((uint8_t)(*len + n + 2U) >= 24U) return;
    if (*len > 0U) { buf[(*len)++] = '+'; }
    memcpy(&buf[*len], name, n);
    *len = (uint8_t)(*len + n);
    buf[*len] = '\0';
}

/* VCU Fault_Info(0x1800204 B4)：6 位错误位向量，bit5..bit0 = 故障 1~6。
   例：0x24 = 【100100】= 转向故障 + 轮速过大。显示用 ASCII 短名（LVGL 默认字体无中文） */
typedef struct {
    uint8_t     mask;
    const char *name;
} vcu_fault_bit_t;

static const vcu_fault_bit_t s_vcu_fault_bits[] = {
    { 0x20U, "STR"    },   /* 转向故障 */
    { 0x10U, "EBS"    },   /* EBS激活（状态位） */
    { 0x08U, "TRQ"    },   /* 转矩故障 */
    { 0x04U, "WSPD"   },   /* 轮速过大 */
    { 0x02U, "EBS-NS" },   /* EBS故障导致急停未触发 */
    { 0x01U, "RES"    },   /* RES故障 */
};

/* IPC 传感器/节点故障位 + VCU Fault_Info → 只更新 FAULT 信息行
   （不切状态、不发 ESTOP；全 0 = 实时清除） */
void AMI_UpdateIpcFault(uint8_t sen_bits, uint8_t nod_bits, uint8_t vcu_code)
{
    uint8_t len;
    uint8_t i;
    uint8_t hit;
    char tmp[12];

    if (!ui_Label_fault_presentation) return;
    if (sen_bits == g_ipc_fault_sen && nod_bits == g_ipc_fault_nod &&
        vcu_code == g_ipc_fault_vcu) return;  /* 无变化不重绘 */
    g_ipc_fault_sen = sen_bits;
    g_ipc_fault_nod = nod_bits;
    g_ipc_fault_vcu = vcu_code;

    if (sen_bits == 0U && nod_bits == 0U && vcu_code == 0U) {
        lv_label_set_text(ui_Label_fault_presentation, "NONE");
        lv_obj_set_style_text_color(ui_Label_fault_presentation,
                                    lv_color_hex(CLR_GREEN), LV_PART_MAIN);
        return;
    }
    len = 0;
    g_ipc_fault_buf[0] = '\0';
    /* VCU 故障放最前（位向量，可能多位同时置位）；不会被传感器短名挤掉 */
    if (vcu_code != 0U) {
        hit = 0U;
        for (i = 0U; i < (uint8_t)(sizeof(s_vcu_fault_bits) / sizeof(s_vcu_fault_bits[0])); i++) {
            if ((vcu_code & s_vcu_fault_bits[i].mask) == 0U) continue;
            if (hit == 0U) {
                snprintf(tmp, sizeof(tmp), "VCU:%s", s_vcu_fault_bits[i].name);
            } else {
                snprintf(tmp, sizeof(tmp), "%s", s_vcu_fault_bits[i].name);
            }
            ipc_fault_append(g_ipc_fault_buf, &len, tmp);
            hit++;
        }
        if (hit == 0U) {   /* 只有未定义位被置 */
            snprintf(tmp, sizeof(tmp), "VCU:0x%02X", vcu_code);
            ipc_fault_append(g_ipc_fault_buf, &len, tmp);
        }
    }
    if (sen_bits & 0x01U) ipc_fault_append(g_ipc_fault_buf, &len, "CAM");
    if (sen_bits & 0x04U) ipc_fault_append(g_ipc_fault_buf, &len, "IMU");
    if (sen_bits & 0x08U) ipc_fault_append(g_ipc_fault_buf, &len, "AMI");
    if (sen_bits & 0x10U) ipc_fault_append(g_ipc_fault_buf, &len, "CAN");
    if (nod_bits & 0x02U) ipc_fault_append(g_ipc_fault_buf, &len, "YOLO");
    if (nod_bits & 0x04U) ipc_fault_append(g_ipc_fault_buf, &len, "AMIBRG");
    if (nod_bits & 0x08U) ipc_fault_append(g_ipc_fault_buf, &len, "TASKMGR");
    if (nod_bits & 0x10U) ipc_fault_append(g_ipc_fault_buf, &len, "VCUBRG");
    if (len == 0U) { strcpy(g_ipc_fault_buf, "FAULT"); }   /* 保留位被置时的兜底 */
    lv_label_set_text(ui_Label_fault_presentation, g_ipc_fault_buf);
    lv_obj_set_style_text_color(ui_Label_fault_presentation,
                                lv_color_hex(CLR_RED), LV_PART_MAIN);
}

void AMI_UpdateSlider_Timer(uint32_t elapsed_ms)
{
    (void)elapsed_ms;
}

void AMI_UpdateSlider_State(AMI_State_t state, uint32_t elapsed_ms)
{
    (void)state;
    (void)elapsed_ms;
}

void AMI_UpdateSlider_BySpeedProgress(uint16_t index, uint16_t total)
{
    (void)index;
    (void)total;
}

void AMI_SetFault(uint8_t fault_code)
{
    AMI_UpdateFault(fault_code);
    AMI_SetState(AMI_STATE_FAULT);
    ui_set_state("FAULT");
    USB_SendEStop(g_selected_task);
}

void AMI_ClearFault(void)
{
    AMI_UpdateFault(0);
    ui_set_state("IDLE");
    AMI_SetState(AMI_STATE_IDLE);
}

/**
 * @brief 任务结束通知 —— 由 IPC 经 USB 0x16 TASK_DONE 帧触发
 * @param result 0=正常完成 1=失败 2=中止（当前统一显示 FINISHED，预留后续细分）
 *
 * 完成判定在 IPC 侧（各任务判据见 catkin_ws 的 task_manager）；
 * 本函数只在 TASK_RUNNING 状态生效，避免 IDLE 时被误点亮；
 * 不再回发 USB 0x04 TASK_FINISH —— 该上行帧改为预留（IPC 是判定权威端，不需要回执）。
 */
void AMI_OnTaskDone(uint8_t result)
{
    if (g_ami_state != AMI_STATE_TASK_RUNNING) {
        return;
    }

    if (result == 0U) {
        /* normal completion (0x16 result=0)：VCU 侧的 AS Finished 由 CAN TaskFinish 触发，
           这里只负责 AMI 屏显示（AV 2.8.4 要求 AMI 指示当前任务状态）。 */
        AMI_SetState(AMI_STATE_TASK_FINISHED);
        ui_set_state("FINISHED");
    } else {
        /* 异常结束（result=1 失败 / 2 中止）：AV 2.6.2 禁止发明新的 AS 状态，
           因此只在显示层提示 FAIL，本地状态回 IDLE 让车手可直接重选任务。 */
        AMI_SetState(AMI_STATE_IDLE);
        ui_set_state("FAIL");
    }
}

void AMI_SetIndicatorBlink(uint8_t enable)
{
    (void)enable;
}

void AMI_ToggleIndicator(void)
{
}

void AMI_HighlightTask(uint8_t task_id)
{
    /* 视觉钩子：只刷新任务按钮高亮样式，不改任何状态机/通信行为 */
    ui_HighlightTask(task_id);
}

void AMI_CycleTask(int8_t direction)
{
    uint8_t cur_pos;

    if (g_selected_task == 0) {
        cur_pos = (direction > 0) ? 1 : 6;
    } else {
        cur_pos = g_selected_task;
    }

    int16_t new_pos = (int16_t)cur_pos + direction;
    if (new_pos < 1)  new_pos = 6;
    if (new_pos > 6)  new_pos = 1;

    AMI_TaskSelect((uint8_t)new_pos);
}

uint8_t AMI_GetSelectedTask(void)
{
    return g_selected_task;
}

AMI_State_t AMI_GetState(void)
{
    return g_ami_state;
}
