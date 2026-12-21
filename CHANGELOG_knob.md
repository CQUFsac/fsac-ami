# 旋钮扫描代码改动 —— 逐行讲解版

> 目标：不只是看懂"改了什么"，而是理解"为什么这样改"以及背后的设计原则。

---

## 一、背景：6档 → 7档，到底多了一个什么？

原项目是 6 档旋转开关，每个档位对应一根 GPIO 引脚接地（LOW）。
新换的 7 档编码器多了一个"空档"——旋钮转到第7位时，6 个引脚**全部为 HIGH**。

```
原设计（6档）：           新设计（7档）：
  档位1 → PB3=LOW           档位1 → PB3=LOW
  档位2 → PB4=LOW           档位2 → PB4=LOW
  档位3 → PB8=LOW           档位3 → PB8=LOW
  档位4 → PB9=LOW           档位4 → PB9=LOW
  档位5 → PB13=LOW          档位5 → PB13=LOW
  档位6 → PB15=LOW          档位6 → PB15=LOW
  （无此状态）              档位7 → 全部HIGH ← 新增
```

所以核心问题变成：**怎么让代码在"全 HIGH"时识别出第7档，同时不影响原来6个档位的响应？**

---

## 二、原代码的去抖逻辑——它在防什么？

### 2.1 先看原代码的 Knob_Scan

```c
#define KNOB_DEBOUNCE_MS   50

static uint8_t  g_knob_last_pos = 0;
static uint32_t g_knob_last_time = 0;

uint8_t Knob_Scan(void)
{
    uint32_t now = HAL_GetTick();
    uint8_t pos = 0;

    // 逐个读引脚，哪个LOW就是哪档
    if (HAL_GPIO_ReadPin(KNOB_PORT, KNOB_PIN_0) == GPIO_PIN_RESET) pos = 1;
    else if (HAL_GPIO_ReadPin(KNOB_PORT, KNOB_PIN_1) == GPIO_PIN_RESET) pos = 2;
    else if (HAL_GPIO_ReadPin(KNOB_PORT, KNOB_PIN_2) == GPIO_PIN_RESET) pos = 3;
    else if (HAL_GPIO_ReadPin(KNOB_PORT, KNOB_PIN_3) == GPIO_PIN_RESET) pos = 4;
    else if (HAL_GPIO_ReadPin(KNOB_PORT, KNOB_PIN_4) == GPIO_PIN_RESET) pos = 5;
    else if (HAL_GPIO_ReadPin(KNOB_PORT, KNOB_PIN_5) == GPIO_PIN_RESET) pos = 6;

    // ── 去抖判定 ──
    if (pos != g_knob_last_pos) {          // 位置变了
        if ((now - g_knob_last_time) >= KNOB_DEBOUNCE_MS) {  // 且持续≥50ms
            g_knob_last_time = now;        //   → 采纳新位置
            g_knob_last_pos = pos;
        }
    } else {                               // 位置没变
        g_knob_last_time = now;            //   → 刷新时间戳（续命）
    }
    return g_knob_last_pos;
}
```

### 2.2 去抖的核心思想：用时间换确定性

**学到了什么：** 去抖不是"等一等再读"，而是**要求信号连续稳定一段时间才采信**。

关键在 `else` 分支里的 `g_knob_last_time = now;`——这一行是整个去抖的灵魂：

```
场景：旋钮从档位2转到档位3，机械弹跳导致引脚在2和3之间抖动

时刻    pos读到    g_knob_last_pos    时间差    事件
─────────────────────────────────────────────────────
0ms     2          2                  -        位置没变 → 刷新时间戳=0
5ms     3          2                  5ms      位置变了，但5<50 → 不采纳
12ms    2          2                  12ms     回到2，位置没变 → 刷新=12
20ms    3          2                  8ms      20-12=8<50 → 不采纳
28ms    2          2                  28ms     回到2 → 刷新=28
...
80ms    3          2                  52ms     80-28=52≥50 → ✅ 采纳！
```

**弹跳期间，每次跳回旧值都会重置计时器，所以时间差永远凑不够 50ms。**
只有弹跳停止、位置连续稳定超过 50ms，才会真正切换。

### 2.3 原代码的问题：对 NONE 状态的处理

原代码里 `pos` 初始化为 `0`，6个引脚全 HIGH 时 `pos` 保持 `0`。看起来"天然支持"第7档？

**错。** 看这个时间线：

```
旋钮从档位6 转到 档位7（NONE）：
  时刻0ms   pos=6, g_knob_last_pos=6
  时刻5ms   pos=0（全HIGH）, 走 if 分支
            5ms - g_knob_last_time < 50ms → 不采纳
  时刻10ms  pos=6（弹回）, 位置没变 → 刷新时间戳
  时刻15ms  pos=0, 15-10=5<50 → 不采纳
  ...弹跳持续...
```

**问题1：** 去抖对 ALL 状态一视同仁，NONE 需要稳定 50ms 才被采纳。
**问题2：** 即使最终 `g_knob_last_pos` 更新为 0，`Knob_Handle` 调用 `AMI_TaskSelect(0)` 时，
`ami_manager.c` 里 `if (task_id < 1 || task_id > 6) return;` 直接丢弃了——**UI 什么都没更新**。

所以原代码实际上**不支持第7档**，这不是"差一点"，而是"完全不工作"。

---

## 三、新代码：差异化去抖——只防该防的

### 3.1 设计思路

档位切换时的物理现象：
- **有效档位→有效档位**（如3→5）：中间瞬间全 HIGH，持续 5~15ms，然后新档位引脚拉低
- **有效档位→NONE**（如6→7）：全 HIGH 持续 30ms 以上，才是真正的第7档

所以策略是：**有效档位立即响应，NONE 需要持续确认**。

### 3.2 新代码逐行讲解

```c
#define NONE_DEBOUNCE_MS  30   // NONE 需要持续30ms才确认

static uint8_t  g_none_raw_count = 0;   // 标志位：是否已经开始计时
static uint32_t g_none_first_tick = 0;  // 首次读到全HIGH的时间戳

uint8_t Knob_Scan(void)
{
    // ── 有效档位：读到就立即返回，零延迟 ──
    // 注意：每个 if 后面都跟了 g_none_raw_count = 0
    // 这是为什么？因为如果之前在"等待NONE确认"的过程中
    // 突然读到了有效档位，说明刚才的全HIGH只是切换毛刺，
    // 必须清零计时状态，否则下次再读到NONE时会继承上次的时间戳
    if (HAL_GPIO_ReadPin(KNOB_PORT, KNOB_PIN_0) == GPIO_PIN_RESET) { g_none_raw_count = 0; return 1; }
    if (HAL_GPIO_ReadPin(KNOB_PORT, KNOB_PIN_1) == GPIO_PIN_RESET) { g_none_raw_count = 0; return 2; }
    if (HAL_GPIO_ReadPin(KNOB_PORT, KNOB_PIN_2) == GPIO_PIN_RESET) { g_none_raw_count = 0; return 3; }
    if (HAL_GPIO_ReadPin(KNOB_PORT, KNOB_PIN_3) == GPIO_PIN_RESET) { g_none_raw_count = 0; return 4; }
    if (HAL_GPIO_ReadPin(KNOB_PORT, KNOB_PIN_4) == GPIO_PIN_RESET) { g_none_raw_count = 0; return 5; }
    if (HAL_GPIO_ReadPin(KNOB_PORT, KNOB_PIN_5) == GPIO_PIN_RESET) { g_none_raw_count = 0; return 6; }

    // ── 走到这里说明6个引脚全是HIGH ──
    // 可能是第7档，也可能是档位切换的瞬间毛刺
    uint32_t now = HAL_GetTick();

    if (g_none_raw_count == 0) {
        // 第一次读到全HIGH → 开始计时，但还不下结论
        g_none_first_tick = now;
        g_none_raw_count = 1;        // 标记"正在观察中"
    } else if ((now - g_none_first_tick) >= NONE_DEBOUNCE_MS) {
        // 全HIGH 已经持续超过30ms → 确认是第7档
        return 0;
    }

    // 全HIGH 时间还不够 → 返回 0xFF（特殊值：正在切换，别动）
    return 0xFF;
}
```

### 3.3 为什么用 0xFF 而不是直接返回上次的值？

**学到了什么：** 函数的返回值设计直接影响调用方的复杂度。

方案对比：

| 方案 | 做法 | 优点 | 缺点 |
|------|------|------|------|
| A | 返回上次的稳定值（如6） | 调用方无需改动 | 调用方无法区分"真的在档位6"和"正在切换中"，状态机可能误判 |
| B | 返回 0xFF（新协议） | 调用方明确知道"正在切换"，可以精确控制行为 | 调用方必须配合处理 |

方案 B 更好，因为**信息不丢失**——调用方拥有完整的决策权。

### 3.4 g_none_raw_count 的真正作用

这个变量名起得不太好（容易误解为"计数器"），它实际是一个 **0/1 标志位**：

```
g_none_raw_count 的状态转换：

  0（空闲）
    │
    ├── 读到有效档位 → 保持0（或从1重置回0）
    │
    └── 读到全HIGH → 变为1（开始观察）
          │
          ├── 持续<30ms → 保持1，返回0xFF
          ├── 持续≥30ms → 保持1，返回0（确认NONE）
          └── 期间读到有效档位 → 重置回0
```

**为什么需要这个标志？** 因为需要记住"这是第一次读到全HIGH"来记录起始时间。
如果不用标志位，每次读到全HIGH都会覆盖 `g_none_first_tick`，计时就永远凑不够 30ms。

---

## 四、Knob_Handle 的改动：修复隐藏 Bug

### 4.1 新增 0xFF 过滤

```c
uint8_t pos = Knob_Scan();
AMI_State_t state = AMI_GetState();

if (pos == 0xFFU) return;   // ← 毛刺期间，什么都不做
```

**为什么这样写：** 旋转开关在两个档位之间切换时，如果主循环（5ms周期）刚好在毛刺窗口内执行，
不加这个判断就会用不完整的数据去驱动状态机，导致 UI 闪烁或状态混乱。

### 4.2 新增 pos==0 的处理分支

原代码的问题：

```c
// 原代码：pos=0 走到这里
} else {
    AMI_TaskSelect(pos);   // pos=0
    //   ↓
    // ami_manager.c: if (task_id < 1 || task_id > 6) return;
    //   ↓
    // 什么都没发生。UI 卡在上一个任务名上。
}
```

新代码的修复：

```c
} else if (pos == 0) {
    // 第7档（NONE）：主动取消当前选择
    if (state == AMI_STATE_TASK_SELECTED) {
        AMI_TaskCancel();        // → 状态回到 IDLE
        LED_Task_Set(0);         // → 6个LED全灭
        AMI_UpdateTimer(0);      // → 清零计时器
        AMI_UpdateSpeed(0);      // → 清零速度
        g_last_shown_speed = 0;
    }
}
```

**学到了什么：** 这是一个典型的 **"静默失败"（Silent Failure）** Bug——
函数没有报错、没有崩溃，但也没有做任何有用的事。
这类 Bug 在嵌入式开发中特别危险，因为系统看起来在正常运行，
但 UI 状态已经和物理旋钮位置不一致了。

---

## 五、删除的两个函数

```c
// 被删除的 Knob_GetPos
uint8_t Knob_GetPos(void)
{
    return g_knob_last_pos;   // 引用了已删除的变量
}

// 被删除的 Knob_IsChanged
uint8_t Knob_IsChanged(void)
{
    static uint8_t last_pos = 0;
    uint8_t curr_pos = Knob_Scan();
    if (curr_pos != last_pos && curr_pos != 0) {
        last_pos = curr_pos;
        return 1;
    }
    last_pos = curr_pos;
    return 0;
}
```

**为什么删：**
1. 两个函数在整个工程中**没有任何调用者**（Grep 验证过）
2. `Knob_GetPos` 引用了已删除的 `g_knob_last_pos` 变量，编译会报错
3. `Knob_IsChanged` 内部有 bug（缺少花括号，else 分支会意外执行）

**学到了什么：** 嵌入式项目中常见的"死代码"——曾经有用但现在没人调用的函数。
它们的存在会增加维护负担（改了内部变量就要同步改这些函数），不如直接删除。
但删除前一定要 **grep 确认没有调用者**，否则会引入链接错误。

---

## 六、完整对比总结

| 维度 | 原代码 | 新代码 | 学到的原则 |
|------|--------|--------|-----------|
| 去抖策略 | 所有状态统一 50ms | 有效档位立即响应，NONE 专项 30ms | **差异化处理比一刀切更精准** |
| 返回值设计 | 始终返回 0~6 | 新增 0xFF 过渡态 | **特殊值传递更多信息给调用方** |
| NONE 支持 | 表面支持，实际静默失败 | 完整支持，主动取消任务 | **静默失败是嵌入式中最危险的 Bug 类型** |
| 死代码 | 保留未调用的函数 | 删除并清理头文件 | **grep 确认无调用者后再删除** |
| 抗干扰 | 全量保护，更安全 | 有效档位无保护 | **速度和安全是永恒的权衡** |

---

## 七、如果要在赛车上用，还需要什么？

当前代码适合开发调试。如果要在 FSAE 赛车实车上使用，建议补充：

1. **有效档位轻量去抖**（10~15ms）：赛车 EMI 环境强，GPIO 可能被干扰产生毛刺
2. **NONE_DEBOUNCE_MS 实测标定**：30ms 是经验值，应根据实际编码器的机械特性调整
3. **看门狗保护**：如果 `Knob_Scan` 因硬件故障卡死，主循环应能恢复
