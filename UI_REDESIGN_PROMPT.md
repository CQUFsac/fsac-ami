# UI 重设计提示词

> 将以下内容完整复制给新模型，后面追加你的具体 UI 风格要求即可。

---

你是一个嵌入式 LVGL UI 设计专家。请为我的 FSAE 赛车自主驾驶仪表盘（AMI）重新设计界面外观。

## 一、绝对约束（违反任何一条都是错误）

1. **只能改 UI 外观**（颜色、布局、字体、装饰元素），不能改任何功能逻辑
2. **不能修改以下文件的逻辑**：
   - `App/sm/ami_manager.c` — 状态机逻辑
   - `App/usb/usb_protocol.c` — USB 通信协议
   - `App/hal/app_encoder.c` — 旋钮扫描
   - `App/hal/touch_drv.c` — 触摸驱动
   - `Core/Src/main.c` — 主循环
3. **不能增删 LVGL 标签对象**，只能修改现有标签的样式属性
4. **所有全局变量名和函数签名必须保持不变**
5. **屏幕分辨率固定 800×480，RGB565 色深**

## 二、当前 UI 结构（你只能修改这些）

UI 定义在 `App/ui/screens/ui_Screen1.c`，当前有以下对象：

```
ui_Screen1 (主屏幕, 背景色 CLR_BG_DARK=0x0A0E14)
├── top_bar (顶部状态栏, 800×60)
│   ├── ami_deco_bar (橙色竖条装饰, 5×36)
│   ├── ui_Label_title ("AMI", 白色, montserrat_28)
│   ├── ami_subtitle ("AUTONOMOUS MOBILITY INTERFACE", 灰色, montserrat_10)
│   └── state_bg (STATE标签背景, 120×28)
│       └── ui_Label_STATE_PRESENTATION ("IDLE", 白色, montserrat_16)
│
├── panel_task (左侧面板, 300×140, 位置 20,76)
│   ├── "TASK" 小标题 (青色, montserrat_14)
│   └── ui_Label_task_presentation ("NONE", 橙色, montserrat_26)
│
├── panel_time (中间面板, 180×140, 位置 330,76)
│   ├── "TIME" 小标题 (青色, montserrat_14)
│   └── ui_Label_TIME_PRESENTATION ("00:00.00", 白色, montserrat_26)
│
├── panel_speed (右侧大面板, 250×140, 位置 530,76)
│   ├── "SPEED" 小标题 (青色, montserrat_14)
│   ├── ui_Label_speed_presentation ("0", 绿色, montserrat_36)
│   └── "km/h" 单位 (灰色, montserrat_14)
│
├── panel_voltage_hv (左下面板, 170×100, 位置 20,248)
│   ├── "HV" 小标题 (青色, montserrat_14)
│   └── ui_Label_voltage_hv_presentation ("0.0 V", 红色, montserrat_26)
│
├── panel_voltage_lv (中下面板, 170×100, 位置 200,248)
│   ├── "LV" 小标题 (青色, montserrat_14)
│   └── ui_Label_voltage_lv_presentation ("0.0 V", 黄色, montserrat_26)
│
├── panel_fault (右下面板, 400×100, 位置 380,248)
│   ├── "FAULT STATUS" 小标题 (青色, montserrat_14)
│   └── ui_Label_fault_presentation ("NONE", 绿色, montserrat_26)
│
└── footer (页脚, "FSAE AUTONOMOUS | AMI SYSTEM v1.0", 灰色, montserrat_12)
```

## 三、ami_manager.c 中动态修改 UI 的代码（你改样式时必须同步改这里）

以下函数会**运行时**修改标签样式，如果你改了 `ui_Screen1.c` 中的初始样式，这些函数里的颜色也必须同步更新：

```c
// ami_manager.c 中的颜色宏（必须与 ui_Screen1.c 保持一致）
#define CLR_CYAN     0x00D4FF
#define CLR_GREEN    0x00FF88
#define CLR_ORANGE   0xFF8C00
#define CLR_YELLOW   0xFFD700
#define CLR_RED      0xFF3333
#define CLR_WHITE    0xFFFFFF
#define CLR_GRAY     0x8899AA

// ui_set_state() — 根据状态改变 STATE 标签背景色
// ui_set_task()  — 根据有无任务改变任务名颜色
// AMI_UpdateFault() — 根据故障码改变故障标签颜色
```

## 四、LVGL 配置约束

- LVGL 版本：8.3.11
- 已启用字体：montserrat 8/10/12/14/16/18/20/22/24/26/28/30/32/34/36/48
- 已启用控件：btn, label, img, cont
- GPU 加速：DMA2D 已启用
- 帧缓冲：SDRAM 直接模式，全屏 buffer

## 五、你需要输出的内容

1. **修改后的 `ui_Screen1.c`** — 完整文件，可直接替换
2. **修改后的 `ami_manager.c` 中的颜色宏** — 如果你改了配色方案，必须同步更新
3. **简要说明** — 你做了哪些视觉改动，设计理念是什么

## 六、风格要求

（在此处追加你的具体 UI 风格要求，例如：）
- 赛博朋克风格 / 极简主义 / 机械仪表风格 / ...
- 配色偏好：暖色 / 冷色 / 单色 / 渐变 ...
- 布局偏好：保持现有分区 / 重新排列 ...
- 是否需要动态效果（动画、渐变）...
