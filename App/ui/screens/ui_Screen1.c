/**
 * @file ui_Screen1.c
 * 车队参考图版式（白底极简扁平）：左侧任务按钮列 / 中部 State·Speed + 底部 Timer 细条 /
 * 右侧 Vehicle Information + Confirm/Cancel
 *
 * 布局铁律：所有可交互视觉元素严格对齐 main.c Touch_HandleTap() 的触摸热区，
 * 业务逻辑仍由坐标判定，本文件不注册任何事件回调（纯静态视觉层）。
 */

#include "../ui.h"
#include <string.h>

/* ── 队徽资产：SquareLine 导出的 RGB565 常量数组（516×245, flash 内）── */
extern const lv_img_dsc_t ui_img_0620fc66053b3fcee9f3f93ae3ec7677_png;
#define IMG_TEAM_LOGO  (&ui_img_0620fc66053b3fcee9f3f93ae3ec7677_png)

/* ── 亮色主题调色板（白底版）── */
#define CLR_BG           0xF2F4F7    /* 页面浅灰白背景   */
#define CLR_PANEL_BG     0xFFFFFF    /* 面板纯白         */
#define CLR_BRAND_BLUE   0x1858A6    /* 面板描边品牌蓝   */
#define CLR_BTN_BLUE     0x2160BD    /* 任务按钮蓝       */
#define CLR_TEXT_MAIN    0x111111    /* 大数值近黑       */
#define CLR_TEXT_TITLE   0x37474F    /* 面板小标题青灰   */
#define CLR_TEXT_CAP     0x455A64    /* 行标题灰蓝       */
#define CLR_TEXT_UNIT    0x78909C    /* 单位浅灰蓝       */
#define CLR_DIVIDER      0xCFD8DC    /* 行分割线         */
#define CLR_CONFIRM      0x00B14F    /* Confirm 绿       */
#define CLR_CANCEL       0xE8262D    /* Cancel 红        */
/* STATE 徽章底壳——深色恒温底盘，动态色以 40% 透明叠上来后，
 * 白字在任何状态色下都可读（亮色主题的关键反直觉点）*/
#define CLR_CHIP_BG      0x263238

/* 触摸热区镜像（来源 main.c Touch_HandleTap，改热区必须同步这里）*/
static const uint16_t kTaskZoneY0[6] = { 55, 120, 190, 260, 330, 401 };
static const uint16_t kTaskZoneY1[6] = { 120, 190, 260, 330, 401, 470 };
#define TASK_ZONE_X_MAX   200U
#define CONFIRM_ZONE_X0   580U
#define CONFIRM_ZONE_Y0   355U
#define CONFIRM_ZONE_Y1   405U
#define CANCEL_ZONE_Y0    408U
#define CANCEL_ZONE_Y1    458U

/* ── 全局UI对象（符号名与 ui_Screen1.h 保持契约，ami_manager 直接引用）── */
lv_obj_t *ui_Screen1 = NULL;
lv_obj_t *ui_Label_title = NULL;
lv_obj_t *ui_Label_STATE_PRESENTATION = NULL;
lv_obj_t *ui_Label_task_presentation = NULL;
lv_obj_t *ui_Label_TIME_PRESENTATION = NULL;
lv_obj_t *ui_Label_speed_presentation = NULL;
lv_obj_t *ui_Label_voltage_hv_presentation = NULL;
lv_obj_t *ui_Label_voltage_lv_presentation = NULL;
lv_obj_t *ui_Label_fault_presentation = NULL;

/* 兼容旧代码的空指针约定（头文件有声明，历史代码可能取址比较）*/
lv_obj_t *ui_Button_ACCELERATION = NULL;
lv_obj_t *ui_Button_SKIDPAD = NULL;
lv_obj_t *ui_Button_TRACKDRIVE = NULL;
lv_obj_t *ui_Button_EBS_TEST = NULL;
lv_obj_t *ui_Button_INSPECTION = NULL;
lv_obj_t *ui_Button_MANUAL_DRIVING = NULL;
lv_obj_t *ui_Slider_timer = NULL;
lv_obj_t *ui_Slider_state = NULL;

/* 本文件私有的装饰/容器对象句柄（仅 init/destroy 生命周期内有效）*/
static lv_obj_t *s_state_chip = NULL;   /* STATE 动态色的实际着色对象  */
static lv_obj_t *s_task_btns[6] = {0};  /* 任务按钮句柄（高亮用）       */

/* ── 任务按钮样式表 ──
 * 可动态切换的属性(bg/文字/边框色)必须走"添加式样式"，直接样式(lv_obj_set_style_*)
 * 优先级高于一切状态样式，会把 CHECKED 态永久压死——这是 LVGL 新手最常踩的坑。
 * 文字颜色不写在 label 上，让它从父按钮继承，这样 CHECKED 换色才能带动子标签。 */
static lv_style_t st_tbtn_base;
static lv_style_t st_tbtn_checked;
static lv_style_t st_tbtn_trans;

#define TB_BG_SEL     0xFFD700            /* 选中：金黄底(与 SELECTED 状态语义同色) */
#define TB_TEXT_SEL   0x14213D            /* 选中：深藏青字 */
#define TB_BORDER_SEL 0xB8860B            /* 选中：暗金描边 */

static void task_btn_styles_init(void)
{
    static lv_style_transition_dsc_t tr_dsc;
    static const lv_style_prop_t tr_props[] = {
        LV_STYLE_BG_COLOR,
        LV_STYLE_TEXT_COLOR,
        LV_STYLE_BORDER_COLOR,
        LV_STYLE_BORDER_WIDTH,
        LV_STYLE_PROP_INV /* 结尾哨兵（枚举值 0），API 要求 */
    };

    lv_style_init(&st_tbtn_base);
    lv_style_set_bg_color(&st_tbtn_base, lv_color_hex(CLR_BTN_BLUE));
    lv_style_set_bg_opa(&st_tbtn_base, LV_OPA_COVER);
    lv_style_set_text_color(&st_tbtn_base, lv_color_hex(CLR_PANEL_BG));
    lv_style_set_border_width(&st_tbtn_base, 0);
    lv_style_set_radius(&st_tbtn_base, LV_RADIUS_CIRCLE);

    lv_style_init(&st_tbtn_checked);
    lv_style_set_bg_color(&st_tbtn_checked, lv_color_hex(TB_BG_SEL));
    lv_style_set_bg_opa(&st_tbtn_checked, LV_OPA_COVER);
    lv_style_set_text_color(&st_tbtn_checked, lv_color_hex(TB_TEXT_SEL));
    lv_style_set_border_width(&st_tbtn_checked, 3);
    lv_style_set_border_color(&st_tbtn_checked, lv_color_hex(TB_BORDER_SEL));

    /* 状态切换时对涉及属性做 170ms 缓出过渡 = "高亮动画"本体，
     * 由 LVGL 动画系统驱动，无需手写帧循环或定时器 */
    lv_style_transition_dsc_init(&tr_dsc, tr_props, lv_anim_path_ease_out, 170, 0, NULL);
    lv_style_init(&st_tbtn_trans);
    lv_style_set_transition(&st_tbtn_trans, &tr_dsc);
}

/* ══════════════════ 私有构建辅助 ══════════════════ */

/**
 * @brief 白底蓝框圆角面板（参考图的信息容器语言）
 */
static lv_obj_t *create_panel(lv_obj_t *parent, lv_coord_t x, lv_coord_t y,
                              lv_coord_t w, lv_coord_t h)
{
    lv_obj_t *p = lv_obj_create(parent);
    lv_obj_set_pos(p, x, y);
    lv_obj_set_size(p, w, h);
    lv_obj_set_style_bg_color(p, lv_color_hex(CLR_PANEL_BG), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(p, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_border_color(p, lv_color_hex(CLR_BRAND_BLUE), LV_PART_MAIN);
    lv_obj_set_style_border_width(p, 3, LV_PART_MAIN);
    lv_obj_set_style_radius(p, 10, LV_PART_MAIN);
    /* pad 归零：子对象用绝对定位时不受主题内边距干扰 */
    lv_obj_set_style_pad_all(p, 0, LV_PART_MAIN);
    lv_obj_clear_flag(p, LV_OBJ_FLAG_SCROLLABLE);
    return p;
}

/**
 * @brief 面板左上角小标题
 */
static lv_obj_t *create_section_title(lv_obj_t *parent, const char *text,
                                      lv_coord_t x, lv_coord_t y,
                                      const lv_font_t *font, uint32_t color)
{
    lv_obj_t *lab = lv_label_create(parent);
    lv_label_set_text(lab, text);
    lv_obj_set_pos(lab, x, y);
    lv_obj_set_style_text_color(lab, lv_color_hex(color), LV_PART_MAIN);
    lv_obj_set_style_text_font(lab, font, LV_PART_MAIN);
    return lab;
}

/**
 * @brief 左侧任务按钮（胶囊形，位置由触摸热区数组驱动；
 *        视觉态由样式表驱动，CHECKED 状态即选中高亮）
 */
static void create_task_button(lv_obj_t *parent, uint8_t idx, const char *text)
{
    lv_coord_t y0 = (lv_coord_t)kTaskZoneY0[idx] + 4;
    lv_coord_t h  = (lv_coord_t)(kTaskZoneY1[idx] - kTaskZoneY0[idx]) - 8;

    lv_obj_t *btn = lv_obj_create(parent);
    lv_obj_set_pos(btn, 12, y0);
    lv_obj_set_size(btn, 172, h);
    lv_obj_add_style(btn, &st_tbtn_base, LV_STATE_DEFAULT);
    lv_obj_add_style(btn, &st_tbtn_checked, LV_STATE_CHECKED);
    lv_obj_add_style(btn, &st_tbtn_trans, LV_STATE_DEFAULT);
    lv_obj_clear_flag(btn, LV_OBJ_FLAG_SCROLLABLE);

    /* 文字颜色继承自按钮样式，不单独设置——选中变色时跟着走 */
    lv_obj_t *lab = lv_label_create(btn);
    lv_label_set_text(lab, text);
    lv_obj_center(lab);
    lv_obj_set_style_text_font(lab, &lv_font_montserrat_16, LV_PART_MAIN);

    s_task_btns[idx] = btn;
}

/* ══════════════════ 公共接口 ══════════════════ */

/**
 * @brief 任务按钮高亮切换（纯视觉，无业务副作用）
 * @param task_id 1~6 选中对应按钮；0 = 全部熄灭（取消/空闲态）
 *
 * 实现方式：LVGL 状态机 + 样式过渡。AMI_TaskSelect/TaskCancel 都会经由
 * AMI_HighlightTask() 到达这里，旋钮、触摸、连击换挡三条路径天然收敛。
 */
void ui_HighlightTask(uint8_t task_id)
{
    for (uint8_t i = 0; i < 6; i++) {
        if (s_task_btns[i] == NULL) continue;
        if (task_id == (uint8_t)(i + 1)) {
            lv_obj_add_state(s_task_btns[i], LV_STATE_CHECKED);
        } else {
            lv_obj_clear_state(s_task_btns[i], LV_STATE_CHECKED);
        }
    }
}

void ui_Screen1_screen_init(void)
{
    /* 样式表先于任何按钮对象创建（重复 init 时 lv_style_init 会安全重置）*/
    task_btn_styles_init();

    /* ── 屏幕底 ── */
    ui_Screen1 = lv_obj_create(NULL);
    lv_obj_clear_flag(ui_Screen1, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(ui_Screen1, lv_color_hex(CLR_BG), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(ui_Screen1, LV_OPA_COVER, LV_PART_MAIN);

    /* ══════════ 左列：6 个任务按钮（x≤200 热区）══════════ */
    static const char *task_texts[6] = {
        "Acceleration", "Skidpad", "Trackdrive",
        "EBS Test", "Inspection", "Manual Driving"
    };
    for (uint8_t i = 0; i < 6; i++) {
        create_task_button(ui_Screen1, i, task_texts[i]);
    }

    /* ══════════ 中列顶部：队徽（等比缩放 56%）══════════
     * pivot(0,0)：以左上角为缩放锚点，obj 坐标即视觉左上角，避免负偏移。
     * 516×245 × (144/256) ≈ 290×138，置于中列 x214..562 的水平中心。 */
    lv_obj_t *logo = lv_img_create(ui_Screen1);
    lv_img_set_src(logo, IMG_TEAM_LOGO);
    lv_img_set_pivot(logo, 0, 0);
    lv_img_set_zoom(logo, 144);
    lv_img_set_antialias(logo, false);          /* RGB565 无 alpha，关闭抗锯齿省算力 */
    lv_obj_set_pos(logo, 243, 12);

    /* ui_Label_title 符号保留但不再创建（队徽已承担品牌位），保持 NULL 安全 */

    /* ══════════ 中列中部：State 面板 ══════════ */
    lv_obj_t *panel_state = create_panel(ui_Screen1, 214, 160, 346, 128);
    create_section_title(panel_state, "State", 12, 8,
                         &lv_font_montserrat_16, CLR_TEXT_TITLE);

    /* 当前任务名（右对齐标题行）——ami_manager 的 ui_set_task() 会刷新它并
     * 按有无任务切换 灰/橙 两种颜色，颜色值见该文件的调色板宏 */
    lv_obj_t *lab_task_hdr = lv_label_create(panel_state);
    lv_label_set_text(lab_task_hdr, "NONE");
    lv_obj_set_width(lab_task_hdr, 180);
    lv_label_set_long_mode(lab_task_hdr, LV_LABEL_LONG_CLIP);
    lv_obj_set_style_text_align(lab_task_hdr, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN);
    lv_obj_set_pos(lab_task_hdr, 152, 8);
    lv_obj_set_style_text_font(lab_task_hdr, &lv_font_montserrat_16, LV_PART_MAIN);
    lv_obj_set_style_text_color(lab_task_hdr, lv_color_hex(CLR_TEXT_CAP), LV_PART_MAIN);
    ui_Label_task_presentation = lab_task_hdr;

    /* 深色 chip 承载动态状态色：ami_manager 的 ui_set_state 会拿
     * label 的 parent 来染色，因此必须让 chip 成为 label 的直接父级 */
    s_state_chip = lv_obj_create(panel_state);
    lv_obj_set_size(s_state_chip, 220, 52);
    lv_obj_align(s_state_chip, LV_ALIGN_BOTTOM_MID, 0, -10);
    lv_obj_set_style_bg_color(s_state_chip, lv_color_hex(CLR_CHIP_BG), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(s_state_chip, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_border_width(s_state_chip, 2, LV_PART_MAIN);
    lv_obj_set_style_radius(s_state_chip, LV_RADIUS_CIRCLE, LV_PART_MAIN);
    lv_obj_set_style_pad_all(s_state_chip, 0, LV_PART_MAIN);
    lv_obj_clear_flag(s_state_chip, LV_OBJ_FLAG_SCROLLABLE);

    ui_Label_STATE_PRESENTATION = lv_label_create(s_state_chip);
    lv_label_set_text(ui_Label_STATE_PRESENTATION, "IDLE");
    lv_obj_center(ui_Label_STATE_PRESENTATION);
    lv_obj_set_style_text_color(ui_Label_STATE_PRESENTATION,
                                lv_color_hex(CLR_PANEL_BG), LV_PART_MAIN);
    lv_obj_set_style_text_font(ui_Label_STATE_PRESENTATION,
                               &lv_font_montserrat_24, LV_PART_MAIN);

    /* ══════════ 中列底部：Speed 大面板（与上方 State 同宽同高）══════════ */
    lv_obj_t *panel_speed = create_panel(ui_Screen1, 214, 304, 346, 128);
    create_section_title(panel_speed, "Speed", 10, 6,
                         &lv_font_montserrat_16, CLR_TEXT_TITLE);
    ui_Label_speed_presentation = lv_label_create(panel_speed);
    lv_label_set_text(ui_Label_speed_presentation, "0");
    lv_obj_set_pos(ui_Label_speed_presentation, 12, 44);
    lv_obj_set_style_text_color(ui_Label_speed_presentation,
                                lv_color_hex(CLR_TEXT_MAIN), LV_PART_MAIN);
    lv_obj_set_style_text_font(ui_Label_speed_presentation,
                               &lv_font_montserrat_36, LV_PART_MAIN);
    /* 单位紧贴大数字下方，字号越小越不抢层级 */
    create_section_title(panel_speed, "km/h", 14, 96,
                         &lv_font_montserrat_14, CLR_TEXT_UNIT);

    /* ══════════ 中列最底：Timer 细条（标题居左 / 时间右对齐同行）══════════ */
    lv_obj_t *panel_timer = create_panel(ui_Screen1, 214, 448, 346, 24);
    create_section_title(panel_timer, "Timer", 10, 5,
                         &lv_font_montserrat_14, CLR_TEXT_TITLE);
    ui_Label_TIME_PRESENTATION = lv_label_create(panel_timer);
    lv_label_set_text(ui_Label_TIME_PRESENTATION, "00:00.00");
    /* 固定宽度+右对齐：数值长度变化时始终贴面板右边线 */
    lv_obj_set_width(ui_Label_TIME_PRESENTATION, 120);
    lv_label_set_long_mode(ui_Label_TIME_PRESENTATION, LV_LABEL_LONG_CLIP);
    lv_obj_set_style_text_align(ui_Label_TIME_PRESENTATION,
                                LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN);
    lv_obj_set_pos(ui_Label_TIME_PRESENTATION, 346 - 120 - 12, 4);
    lv_obj_set_style_text_color(ui_Label_TIME_PRESENTATION,
                                lv_color_hex(CLR_TEXT_MAIN), LV_PART_MAIN);
    lv_obj_set_style_text_font(ui_Label_TIME_PRESENTATION,
                               &lv_font_montserrat_16, LV_PART_MAIN);

    /* ══════════ 右列上部：Vehicle Information（HV/LV/FAULT 三行）══════════ */
    lv_obj_t *panel_info = create_panel(ui_Screen1, 586, 16, 202, 320);
    create_section_title(panel_info, "Vehicle Information", 10, 8,
                         &lv_font_montserrat_14, CLR_BRAND_BLUE);

    /* 三行数据：行标题固定左上，数值右对齐同一基线 */
    struct info_row {
        const char   *cap;
        lv_coord_t    y_cap, y_val;
        lv_obj_t    **val_lab;
    };
    static const struct info_row rows[3] = {
        { "HV",    64,  67, &ui_Label_voltage_hv_presentation },
        { "LV",    148, 151, &ui_Label_voltage_lv_presentation },
        { "FAULT", 232, 235, &ui_Label_fault_presentation },
    };

    for (uint8_t r = 0; r < 3; r++) {
        create_section_title(panel_info, rows[r].cap, 12, rows[r].y_cap,
                             &lv_font_montserrat_18, CLR_TEXT_CAP);

        lv_obj_t *val = lv_label_create(panel_info);
        lv_label_set_text(val, "---");
        /* 固定宽度+右对齐文本：数值长度变化时始终贴右边线，与行标题同基线 */
        lv_obj_set_width(val, 176);
        lv_label_set_long_mode(val, LV_LABEL_LONG_CLIP);
        lv_obj_set_style_text_align(val, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN);
        lv_obj_set_pos(val, 12, rows[r].y_val);
        lv_obj_set_style_text_color(val, lv_color_hex(CLR_TEXT_MAIN), LV_PART_MAIN);
        lv_obj_set_style_text_font(val, &lv_font_montserrat_20, LV_PART_MAIN);
        *(rows[r].val_lab) = val;

        if (r < 2) {   /* 行间淡分割线 */
            lv_obj_t *div = lv_obj_create(panel_info);
            lv_obj_set_size(div, 178, 2);
            lv_obj_set_pos(div, 12, rows[r].y_cap + 60);
            lv_obj_set_style_bg_color(div, lv_color_hex(CLR_DIVIDER), LV_PART_MAIN);
            lv_obj_set_style_bg_opa(div, LV_OPA_COVER, LV_PART_MAIN);
            lv_obj_set_style_border_width(div, 0, LV_PART_MAIN);
            lv_obj_set_style_radius(div, 0, LV_PART_MAIN);
            lv_obj_clear_flag(div, LV_OBJ_FLAG_SCROLLABLE);
        }
    }

    /* ══════════ 右列下部：Confirm / Cancel（覆盖既有热区）═══════════ */
    lv_obj_t *btn_confirm = lv_obj_create(ui_Screen1);
    lv_obj_set_pos(btn_confirm, CONFIRM_ZONE_X0 + 10, CONFIRM_ZONE_Y0 + 2);
    lv_obj_set_size(btn_confirm, 188, CONFIRM_ZONE_Y1 - CONFIRM_ZONE_Y0 - 4);
    lv_obj_set_style_bg_color(btn_confirm, lv_color_hex(CLR_CONFIRM), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(btn_confirm, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_border_width(btn_confirm, 0, LV_PART_MAIN);
    lv_obj_set_style_radius(btn_confirm, LV_RADIUS_CIRCLE, LV_PART_MAIN);
    lv_obj_clear_flag(btn_confirm, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_t *lab_cfm = lv_label_create(btn_confirm);
    lv_label_set_text(lab_cfm, "Confirm");
    lv_obj_center(lab_cfm);
    lv_obj_set_style_text_color(lab_cfm, lv_color_hex(CLR_PANEL_BG), LV_PART_MAIN);
    lv_obj_set_style_text_font(lab_cfm, &lv_font_montserrat_18, LV_PART_MAIN);

    lv_obj_t *btn_cancel = lv_obj_create(ui_Screen1);
    lv_obj_set_pos(btn_cancel, CONFIRM_ZONE_X0 + 10, CANCEL_ZONE_Y0 + 2);
    lv_obj_set_size(btn_cancel, 188, CANCEL_ZONE_Y1 - CANCEL_ZONE_Y0 - 4);
    lv_obj_set_style_bg_color(btn_cancel, lv_color_hex(CLR_CANCEL), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(btn_cancel, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_border_width(btn_cancel, 0, LV_PART_MAIN);
    lv_obj_set_style_radius(btn_cancel, LV_RADIUS_CIRCLE, LV_PART_MAIN);
    lv_obj_clear_flag(btn_cancel, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_t *lab_cc = lv_label_create(btn_cancel);
    lv_label_set_text(lab_cc, "Cancel");
    lv_obj_center(lab_cc);
    lv_obj_set_style_text_color(lab_cc, lv_color_hex(CLR_PANEL_BG), LV_PART_MAIN);
    lv_obj_set_style_text_font(lab_cc, &lv_font_montserrat_18, LV_PART_MAIN);
}

void ui_Screen1_screen_destroy(void)
{
    if (ui_Screen1) {
        lv_obj_del(ui_Screen1);
    }
    ui_Screen1 = NULL;
    s_state_chip = NULL;
    for (uint8_t i = 0; i < 6; i++) s_task_btns[i] = NULL;
    ui_Label_title = NULL;
    ui_Label_STATE_PRESENTATION = NULL;
    ui_Label_task_presentation = NULL;
    ui_Label_TIME_PRESENTATION = NULL;
    ui_Label_speed_presentation = NULL;
    ui_Label_voltage_hv_presentation = NULL;
    ui_Label_voltage_lv_presentation = NULL;
    ui_Label_fault_presentation = NULL;
}
