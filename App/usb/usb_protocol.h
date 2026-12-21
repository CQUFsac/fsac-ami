#ifndef __USB_PROTOCOL_H
#define __USB_PROTOCOL_H

#include "main.h"

/*
 * AMI USB CDC 帧格式 v1
 *
 *   +------+------+-----+------+-----+------------+------+
 *   | SOF0 | SOF1 | VER | TYPE | LEN | DATA[LEN]  | CRC8 |
 *   +------+------+-----+------+-----+------------+------+
 *   | 0xA5 | 0x5A |0x01 |  1B  | 1B  |  0~8 bytes |  1B  |
 *   +------+------+-----+------+-----+------------+------+
 *
 * CRC8：覆盖 VER..DATA，多项式 0x07，初值 0x00（CRC-8）
 *
 * 相对裸 CAN 镜像的改进：
 *   - 双字节帧头，丢字节后可重新同步
 *   - VER 便于后续扩展
 *   - TYPE 用命令字，不必在串流里塞 11-bit CAN ID
 *   - LEN + CRC8 校验，坏帧直接丢弃
 *
 * TYPE 语义仍与 ami CAN 一一对应：
 *   0x01 TASK_SELECT  ↔ CAN 0x101  (1B task_id)
 *   0x02 TASK_START   ↔ CAN 0x102  (1B task_id)
 *   0x03 TASK_ESTOP   ↔ CAN 0x103  (1B task_id)
 *   0x04 TASK_FINISH  ↔ CAN 0x104  (1B task_id)
 *   0x11 SPEED        ↔ CAN 0x201  (2B LE km/h)
 *   0x12 VOLTAGE      ↔ CAN 0x202  (2B LE, 0.1V)
 *   0x13 FAULT        ↔ CAN 0x203  (1B fault_code)
 *   0x16 TASK_DONE    主机→设备：任务结束通知（1B result: 0=完成 1=失败 2=中止）
 *   0x17 TASK_RUN     主机→设备：任务真正开跑（1B task_id）
 *   0x18 IPC_FAULT    主机→设备：IPC 故障位（2B: Byte0 传感器位, Byte1 节点位；全 0=清除）
 *   0x20 HEARTBEAT    设备→主机状态摘要（可选）
 */

#define USB_SOF0                0xA5U
#define USB_SOF1                0x5AU
#define USB_PROTO_VER           0x01U
#define USB_PAYLOAD_MAX         8U

#define USB_TYPE_TASK_SELECT    0x01U
#define USB_TYPE_TASK_START     0x02U
#define USB_TYPE_TASK_ESTOP     0x03U
#define USB_TYPE_TASK_FINISH    0x04U
#define USB_TYPE_SPEED          0x11U
#define USB_TYPE_VOLTAGE_HV     0x12U   /* 高压电池电压 (HV) */
#define USB_TYPE_VOLTAGE_LV     0x14U   /* 低压电池电压 (LV) */
#define USB_TYPE_FAULT          0x13U
#define USB_TYPE_TASK_DONE      0x16U   /* IPC→AMI：任务结束通知，1B result(0=完成 1=失败 2=中止) */
#define USB_TYPE_TASK_RUN       0x17U   /* IPC→AMI：任务真正开跑（Go 已生效），1B task_id */
#define USB_TYPE_IPC_FAULT      0x18U   /* IPC→AMI：故障位 3B(sen,nod,vcu_code)；电平式，全 0 即清除 */
#define USB_TYPE_HEARTBEAT      0x20U

#define TASK_ID_ACCEL           0x01U
#define TASK_ID_FIGURE8         0x02U
#define TASK_ID_TRACK           0x03U
#define TASK_ID_EBS             0x04U
#define TASK_ID_CHECK           0x05U
#define TASK_ID_MANUAL          0x06U

/* 帧总长 = 5(头) + LEN + 1(CRC8)，最大 14 字节 */
#define USB_FRAME_OVERHEAD      6U
#define USB_FRAME_MAX           (USB_FRAME_OVERHEAD + USB_PAYLOAD_MAX)

void USB_Protocol_Init(void);
/* USB CDC 是否已枚举完成（CONFIGURED）。上电后要主动上报的内容必须等它变 1 ——
   USB_SendFrame() 在 dev_state != CONFIGURED 时会直接丢帧（返回 USBD_FAIL）。 */
uint8_t USB_IsReady(void);
void USB_SendTaskID(uint8_t task_id);
void USB_SendStart(uint8_t task_id);
void USB_SendEStop(uint8_t task_id);
void USB_SendFinish(uint8_t task_id);
void USB_SendHeartbeat(uint8_t knob, uint8_t task, uint8_t state);

/* CDC OUT 收到数据时调用（回调上下文） */
void USB_Protocol_OnRx(const uint8_t *buf, uint32_t len);

/* 主循环中解析已接收帧 */
void USB_ProcessRx(void);

extern volatile uint16_t g_usb_speed;
extern volatile uint16_t g_usb_voltage_hv;
extern volatile uint16_t g_usb_voltage_lv;
extern volatile uint8_t  g_usb_fault_code;
extern volatile uint8_t  g_usb_fault_flag;
extern volatile uint8_t  g_usb_task_done;       /* 1 = 收到 TASK_DONE 帧待主循环处理 */
extern volatile uint8_t  g_usb_task_done_code;  /* 0=完成 1=失败 2=中止 */
extern volatile uint8_t  g_usb_task_run;        /* 1 = 收到 TASK_RUN 帧待主循环处理 */
extern volatile uint8_t  g_usb_task_run_id;     /* TASK_RUN 携带的 task_id */
extern volatile uint8_t  g_usb_ipc_fault;       /* 1 = 收到 IPC_FAULT 帧待主循环处理 */
extern volatile uint8_t  g_usb_ipc_fault_sen;   /* Byte0 传感器故障位 */
extern volatile uint8_t  g_usb_ipc_fault_nod;   /* Byte1 节点故障位 */
extern volatile uint8_t  g_usb_ipc_fault_vcu;   /* Byte2 VCU Fault_Info 原码（0=正常） */

#endif
