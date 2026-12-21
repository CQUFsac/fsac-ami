# FSAE AMI 旋钮屏固件

重庆大学方程式赛车队无人驾驶赛车的 AMI 人机交互（HMI）固件：基于 **STM32H743IIT6** 与 **LVGL 8.3.11** 的旋钮屏，负责任务选择、状态显示、EBS/自检入口，并通过 USB CDC 虚拟串口与工控机侧的 ROS 任务管理节点通信。

> 本仓库是 2026-12-21 从原开发工作区整理出的首版源码快照，已纳入当时尚未提交的最新源码改动。整理过程只做文件筛选，没有重新编译或在目标板上验证。

## 目录结构

| 路径 | 说明 |
|---|---|
| `AMI_project.ioc`、`.mxproject` | STM32CubeMX 工程配置 |
| `Core/` | STM32H7 启动、时钟、外设初始化及 `main.c` |
| `USB_DEVICE/` | USB CDC 设备类应用代码 |
| `App/hal/` | 显示、触摸、编码器、SDRAM 等硬件移植层 |
| `App/sm/` | AMI 状态机 |
| `App/usb/` | AMI 自定义 USB 帧协议 |
| `App/ui/` | 界面源码、组件和图片 |
| `App/lvgl/lv_conf.h` | 本项目的 LVGL 配置 |
| `App/lvgl/lvgl/` | LVGL 8.3.11 第三方源码（MIT，见 `LICENCE.txt`） |
| `Drivers/`、`Middlewares/` | ST/ARM 的 HAL、CMSIS、USB 设备库（保留原 LICENSE） |
| `MDK-ARM/AMI_project.uvprojx` | Keil MDK-ARM 工程；启动文件 `startup_stm32h743xx.s` 和 `DebugConfig/` 也在该目录 |
| `docs/ui-reference.jpg` | 界面参考图 |
| `CHANGELOG_knob.md`、`UI_REDESIGN_PROMPT.md` | 旋钮/界面改版记录 |

## 编译与烧录

1. 在 Windows 上安装 Keil MDK-ARM 与 STM32H743 器件支持包。原工程使用 ARMCC V5.06 update 7（Keil MDK 5.x）。
2. 用 Keil 打开 `MDK-ARM/AMI_project.uvprojx`，编译工程。
3. 连接 ST-Link，将生成的固件烧录到 STM32H743IIT6 开发板。

说明：

- 本次发布没有带上 `Drivers/CMSIS/DSP/`（约 164 MB，当前工程的 include 路径与代码均未引用它），也没有带上 Keil 本机用户文件、编译中间产物和旧构建日志；`.gitignore` 已阻止它们再次被误提交。若后续确实要使用 CMSIS-DSP，请从 STM32Cube/Keil 器件包重新引入。
- 没有提交 `MDK-ARM/AMI_project.uvoptx` 等本机调试选项；首次打开工程后按需重新选择调试器/断点即可。

## 许可

仓库已在 GitHub 公开，但自有代码尚未指定开源许可证（未附 LICENSE 不表示可以自由再分发或商用）；LVGL、ST、ARM 等第三方组件遵循各自原 LICENSE，不因本项目整理而改变。

## 安全提示

本固件属于实车控制链路的一部分，可能触发车辆任务或 EBS 相关动作。上电和上车前请按团队流程确认急停、限速和台架状态；不要未经确认直接用未经验证的构建操作实车。
