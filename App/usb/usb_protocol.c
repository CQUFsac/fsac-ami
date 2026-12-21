#include "usb_protocol.h"
#include "usbd_cdc_if.h"
#include "usb_device.h"

extern USBD_HandleTypeDef hUsbDeviceFS;

volatile uint16_t g_usb_speed;
volatile uint16_t g_usb_voltage_hv;
volatile uint16_t g_usb_voltage_lv;
volatile uint8_t  g_usb_fault_code;
volatile uint8_t  g_usb_fault_flag;
volatile uint8_t  g_usb_task_done;
volatile uint8_t  g_usb_task_done_code;
volatile uint8_t  g_usb_task_run;
volatile uint8_t  g_usb_task_run_id;
volatile uint8_t  g_usb_ipc_fault;
volatile uint8_t  g_usb_ipc_fault_sen;
volatile uint8_t  g_usb_ipc_fault_nod;
volatile uint8_t  g_usb_ipc_fault_vcu;

/* 双缓冲：CDC 异步发送期间指针必须保持有效 */
static uint8_t s_tx_frame[2][USB_FRAME_MAX];
static uint8_t s_tx_idx = 0;

#define USB_RX_BUF_SIZE  256U
static uint8_t  s_rx_buf[USB_RX_BUF_SIZE];
static volatile uint16_t s_rx_len = 0;

void USB_Protocol_Init(void)
{
    g_usb_speed = 0;
    g_usb_voltage_hv = 0;
    g_usb_voltage_lv = 0;
    g_usb_fault_code = 0;
    g_usb_fault_flag = 0;
    g_usb_task_done = 0;
    g_usb_task_run = 0;
    g_usb_task_run_id = 0;
    g_usb_task_done_code = 0;
    g_usb_ipc_fault = 0;
    g_usb_ipc_fault_sen = 0;
    g_usb_ipc_fault_nod = 0;
    g_usb_ipc_fault_vcu = 0;
    s_rx_len = 0;
    s_tx_idx = 0;
}

/* CRC-8：poly=0x07, init=0x00, refin/refout=false, xorout=0x00 */
static uint8_t USB_Crc8Update(uint8_t crc, uint8_t byte)
{
    crc ^= byte;
    for (uint8_t bit = 0; bit < 8U; bit++) {
        if (crc & 0x80U) {
            crc = (uint8_t)((crc << 1) ^ 0x07U);
        } else {
            crc <<= 1;
        }
    }
    return crc;
}

static uint8_t USB_CalcCrc8(uint8_t ver, uint8_t type, uint8_t len, const uint8_t *data)
{
    uint8_t crc = 0x00U;
    crc = USB_Crc8Update(crc, ver);
    crc = USB_Crc8Update(crc, type);
    crc = USB_Crc8Update(crc, len);
    for (uint8_t i = 0; i < len; i++) {
        crc = USB_Crc8Update(crc, data[i]);
    }
    return crc;
}

static uint8_t USB_SendFrame(uint8_t type, const uint8_t *data, uint8_t len)
{
    if (hUsbDeviceFS.dev_state != USBD_STATE_CONFIGURED) {
        return USBD_FAIL;
    }
    if (len > USB_PAYLOAD_MAX) {
        return USBD_FAIL;
    }

    uint8_t *frame = s_tx_frame[s_tx_idx];
    s_tx_idx ^= 1U;

    frame[0] = USB_SOF0;
    frame[1] = USB_SOF1;
    frame[2] = USB_PROTO_VER;
    frame[3] = type;
    frame[4] = len;
    for (uint8_t i = 0; i < len; i++) {
        frame[5U + i] = data[i];
    }
    frame[5U + len] = USB_CalcCrc8(USB_PROTO_VER, type, len, data);

    uint16_t total = (uint16_t)(USB_FRAME_OVERHEAD + len);

    for (uint8_t retry = 0; retry < 20U; retry++) {
        uint8_t ret = CDC_Transmit_FS(frame, total);
        if (ret == USBD_OK) {
            return USBD_OK;
        }
        if (ret != USBD_BUSY) {
            return ret;
        }
        HAL_Delay(1);
    }
    return USBD_BUSY;
}

/* 供"上电补发"等场景使用：USB 还没枚举完时不能发帧（会被 USB_SendFrame 丢掉）。 */
uint8_t USB_IsReady(void)
{
    return (hUsbDeviceFS.dev_state == USBD_STATE_CONFIGURED) ? 1U : 0U;
}

static void USB_SendTaskMsg(uint8_t type, uint8_t task_id)
{
    uint8_t payload[1] = { task_id };
    (void)USB_SendFrame(type, payload, 1U);
}

void USB_SendTaskID(uint8_t task_id)
{
    USB_SendTaskMsg(USB_TYPE_TASK_SELECT, task_id);
}

void USB_SendStart(uint8_t task_id)
{
    USB_SendTaskMsg(USB_TYPE_TASK_START, task_id);
}

void USB_SendEStop(uint8_t task_id)
{
    USB_SendTaskMsg(USB_TYPE_TASK_ESTOP, task_id);
}

void USB_SendFinish(uint8_t task_id)
{
    USB_SendTaskMsg(USB_TYPE_TASK_FINISH, task_id);
}

void USB_SendHeartbeat(uint8_t knob, uint8_t task, uint8_t state)
{
    uint8_t payload[3] = { knob, task, state };
    (void)USB_SendFrame(USB_TYPE_HEARTBEAT, payload, 3U);
}

void USB_Protocol_OnRx(const uint8_t *buf, uint32_t len)
{
    if (buf == NULL || len == 0U) {
        return;
    }

    for (uint32_t i = 0; i < len; i++) {
        uint16_t n = s_rx_len;
        if (n < USB_RX_BUF_SIZE) {
            s_rx_buf[n] = buf[i];
            s_rx_len = (uint16_t)(n + 1U);
        } else {
            /* 溢出：清空，等待下一帧头 */
            s_rx_len = 0;
        }
    }
}

static void USB_DropRxBytes(uint16_t n)
{
    uint16_t len = s_rx_len;
    if (n >= len) {
        s_rx_len = 0;
        return;
    }
    for (uint16_t i = 0; i < (uint16_t)(len - n); i++) {
        s_rx_buf[i] = s_rx_buf[n + i];
    }
    s_rx_len = (uint16_t)(len - n);
}

static int16_t USB_FindSof(void)
{
    uint16_t len = s_rx_len;
    for (uint16_t i = 0; i + 1U < len; i++) {
        if (s_rx_buf[i] == USB_SOF0 && s_rx_buf[i + 1U] == USB_SOF1) {
            return (int16_t)i;
        }
    }
    /* 保留可能的半个帧头 */
    if (len > 0U && s_rx_buf[len - 1U] == USB_SOF0) {
        if (len > 1U) {
            s_rx_buf[0] = USB_SOF0;
            s_rx_len = 1U;
        }
    } else {
        s_rx_len = 0;
    }
    return -1;
}

static void USB_HandleFrame(uint8_t type, const uint8_t *data, uint8_t len)
{
    switch (type) {
    case USB_TYPE_SPEED:
        if (len >= 2U) {
            g_usb_speed = (uint16_t)data[0] | ((uint16_t)data[1] << 8);
        }
        break;
    case USB_TYPE_VOLTAGE_HV:
        if (len >= 2U) {
            g_usb_voltage_hv = (uint16_t)data[0] | ((uint16_t)data[1] << 8);
        }
        break;
    case USB_TYPE_VOLTAGE_LV:
        if (len >= 2U) {
            g_usb_voltage_lv = (uint16_t)data[0] | ((uint16_t)data[1] << 8);
        }
        break;
    case USB_TYPE_FAULT:
        if (len >= 1U) {
            g_usb_fault_code = data[0];
            if (data[0] != 0x00U) {
                g_usb_fault_flag = 1U;
            }
        }
        break;
    case USB_TYPE_TASK_DONE:
        if (len >= 1U) {
            g_usb_task_done_code = data[0];
            g_usb_task_done = 1U;
        }
        break;
    case USB_TYPE_TASK_RUN:
        /* IPC 在"任务真正开跑"(Go 之后)才发这帧 —— AMI 靠它把显示从 ARMED 切到 RUNNING */
        if (len >= 1U) {
            g_usb_task_run_id = data[0];
            g_usb_task_run = 1U;
        }
        break;
    case USB_TYPE_IPC_FAULT:
        /* 故障位（电平式）：每帧都置 flag —— 0 也要让主循环去"清除"显示。
           3B: Byte0 传感器位 / Byte1 节点位 / Byte2 VCU Fault_Info 原码（0=正常） */
        if (len >= 2U) {
            g_usb_ipc_fault_sen = data[0];
            g_usb_ipc_fault_nod = data[1];
            g_usb_ipc_fault_vcu = (len >= 3U) ? data[2] : 0U;
            g_usb_ipc_fault = 1U;
        }
        break;
    default:
        break;
    }
}

void USB_ProcessRx(void)
{
    for (;;) {
        if (s_rx_len < USB_FRAME_OVERHEAD) {
            break;
        }

        int16_t sof = USB_FindSof();
        if (sof < 0) {
            break;
        }
        if (sof > 0) {
            USB_DropRxBytes((uint16_t)sof);
        }

        if (s_rx_len < 5U) {
            break;
        }

        uint8_t ver  = s_rx_buf[2];
        uint8_t type = s_rx_buf[3];
        uint8_t len  = s_rx_buf[4];

        if (ver != USB_PROTO_VER || len > USB_PAYLOAD_MAX) {
            /* 假帧头：跳过 1 字节继续找 */
            USB_DropRxBytes(1U);
            continue;
        }

        uint16_t need = (uint16_t)(USB_FRAME_OVERHEAD + len);
        if (s_rx_len < need) {
            break;
        }

        uint8_t expect = USB_CalcCrc8(ver, type, len, &s_rx_buf[5]);
        uint8_t actual = s_rx_buf[5U + len];
        if (expect != actual) {
            USB_DropRxBytes(1U);
            continue;
        }

        USB_HandleFrame(type, &s_rx_buf[5], len);
        USB_DropRxBytes(need);
    }
}
