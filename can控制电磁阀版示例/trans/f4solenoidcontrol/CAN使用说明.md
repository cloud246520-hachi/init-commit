# F4 电磁阀控制 — CAN 通信模块说明

> **MCU**: STM32F407  |  **HAL 库**: STM32F4xx HAL  |  **CAN 外设**: CAN1

---

## 一、硬件连接

| 引脚 | 功能 | 说明 |
|------|------|------|
| PA11 | CAN1_RX | 接收 |
| PA12 | CAN1_TX | 发送 |

注意：STM32F407 的 CAN 控制器只是 MAC 层，**外部需要连接 CAN 收发器（如 TJA1050 / SN65HVD230）** 才能接入 CAN 总线。

---

## 二、CAN 配置一览

配置代码位于 `Core/Src/can.c` → `MX_CAN1_Init()`。

### 2.1 波特率

| 参数 | 值 | 说明 |
|------|------|------|
| APB1 时钟 | **42 MHz** | CAN1 挂载在 APB1 |
| Prescaler | **3** | 分频系数 |
| CAN 内核时钟 | **14 MHz** | 42 ÷ 3 |
| TimeSeg1 | **9 TQ** | BS1 |
| TimeSeg2 | **4 TQ** | BS2 |
| SJW | **1 TQ** | 同步跳转宽度 |
| 单比特 TQ 总数 | **14 TQ** | 1 (SYNC) + 9 + 4 |
| **波特率** | **1 Mbps** | 14 MHz ÷ 14 |

```
时钟路径：
HSI(16MHz) → PLL(×168/8/2) → SYSCLK(168MHz) → APB1(/4=42MHz) → CAN_CLK(/3=14MHz)

比特时序：
┌──┬────────────┬────────────┐
│SYNC│  BS1 (9 TQ) │ BS2 (4 TQ) │
│ 1  │     9       │     4      │  = 14 TQ → 1 Mbps
└──┴────────────┴────────────┘
  ↑
 采样点 @ 71.4% (10/14)
```

### 2.2 工作模式

| 配置项 | 设置 | 含义 |
|--------|------|------|
| Mode | `CAN_MODE_NORMAL` | 正常工作模式（非 LoopBack） |
| AutoRetransmission | **DISABLE** | 发送失败不自动重试 |
| AutoBusOff | DISABLE | 不自动恢复 BusOff |
| AutoWakeUp | DISABLE | 不自动唤醒 |
| TransmitFifoPriority | DISABLE | 按 ID 优先级决定发送顺序 |
| ReceiveFifoLocked | DISABLE | FIFO 满时新消息覆盖旧消息 |

### 2.3 初始化代码（关键部分）

```c
hcan1.Instance = CAN1;
hcan1.Init.Prescaler = 3;
hcan1.Init.Mode = CAN_MODE_NORMAL;
hcan1.Init.SyncJumpWidth = CAN_SJW_1TQ;
hcan1.Init.TimeSeg1 = CAN_BS1_9TQ;
hcan1.Init.TimeSeg2 = CAN_BS2_4TQ;
hcan1.Init.AutoRetransmission = DISABLE;
hcan1.Init.AutoBusOff = DISABLE;
hcan1.Init.AutoWakeUp = DISABLE;
// ... 省略其他项 ...

if (HAL_CAN_Init(&hcan1) != HAL_OK) {
    Error_Handler();
}
HAL_CAN_Start(&hcan1);   // ⚠️ 必须调用，否则 CAN 不工作
```

---

## 三、发送函数

### 3.1 函数原型

```c
HAL_StatusTypeDef CAN_SendData(uint8_t data);
```

定义在 `Core/Src/can.c`，声明在 `Core/Inc/can.h`。

### 3.2 报文格式

| 字段 | 值 | 说明 |
|------|------|------|
| 帧类型 | **标准帧** (`CAN_ID_STD`) | 11-bit ID |
| 标准 ID | **0x123** | 可根据协议修改 |
| 帧格式 | **数据帧** (`CAN_RTR_DATA`) | 非远程帧 |
| DLC | **8 字节** | 数据长度固定 8 字节 |
| Data[0] | `data` (变量) | bit0=CH1, bit1=CH2, bit2=CH3, bit3=CH4 |
| Data[1..7] | `0x00` | 预留 |

### 3.3 发送函数源码

```c
HAL_StatusTypeDef CAN_SendData(uint8_t data)
{
    CAN_TxHeaderTypeDef   TxHeader;
    uint32_t              TxMailbox;
    uint8_t               TxData[8] = {0};

    TxData[0] = data;                       // 第一个字节由用户定义

    TxHeader.StdId = 0x123;                 // 标准ID
    TxHeader.ExtId = 0;
    TxHeader.IDE = CAN_ID_STD;              // 标准帧
    TxHeader.RTR = CAN_RTR_DATA;            // 数据帧
    TxHeader.DLC = 8;                       // 数据长度8字节
    TxHeader.TransmitGlobalTime = DISABLE;

    return HAL_CAN_AddTxMessage(&hcan1, &TxHeader, TxData, &TxMailbox);
}
```

### 3.4 返回值

| 返回值 | 含义 | 处理建议 |
|--------|------|----------|
| `HAL_OK` | 消息已放入发送邮箱 | 等待硬件发送完成 |
| `HAL_ERROR` | 参数错误或 CAN 未启动 | 检查初始化 |
| `HAL_BUSY` | **3 个邮箱全满** | 等待一段时间后重试；常见于总线无 ACK |

---

## 四、主循环发送逻辑

位于 `Core/Src/main.c`：

```c
// 全局变量
uint8_t canData = 0;       // bit0=CH1, bit1=CH2, bit2=CH3, bit3=CH4
uint8_t lastCanData = 0xFF; // 上次已发送的值（0xFF 确保首次发送）

// 主循环
while (1)
{
    if (canData != lastCanData)                   // ① 仅在数据变化时发送
    {
        if (CAN_SendData(canData) == HAL_OK)      // ② 检查发送是否成功
        {
            lastCanData = canData;                // ③ 成功才更新缓存值
        }
    }
    HAL_Delay(10);                                // 10ms 轮询间隔
}
```

### 工作流程

```
  ┌─────────┐    canData 变化?    ┌──────────┐   邮箱有空?
  │ 10ms    │──────────────────▶│ 比较值与  │─────────▶│ 发送 CAN  │
  │ 延时    │      No → 跳过     │  lastCan  │   Yes     │  报文    │
  └─────────┘                    └──────────┘           └────┬─────┘
       ▲                                                     │
       │                    ┌────────────────────────────────┘
       │                    │ (成功/失败)
       │              ┌─────▼──────┐
       └──────────────│ 成功则更新  │
                      │ lastCanData │
                      │ 失败则保留   │  ← 下次循环重试
                      └────────────┘
```

### 设计要点

| 特性 | 说明 |
|------|------|
| **变化触发** | 只在 `canData` 变化时发送，避免无用流量 |
| **失败重试** | 发送失败时 `lastCanData` 不更新 → 下一轮循环自动重试 |
| **CAN_SendData 非阻塞** | `HAL_CAN_AddTxMessage` 只是写入邮箱，不等待发送完成便返回 |
| **轮询周期** | 10ms，实际响应延迟 ≤ 10ms |
| **首次发送** | `lastCanData = 0xFF` 与 `canData = 0` 不同，启动即发送一次 |

---

## 五、数据协议

CAN 报文 `Data[0]` 的 bit 位定义：

```
 Data[0]:
 ┌───┬───┬───┬───┬───┬───┬───┬───┐
 │ 7 │ 6 │ 5 │ 4 │ 3 │ 2 │ 1 │ 0 │   bit
 │ - │ - │ - │ - │CH4│CH3│CH2│CH1│   通道
 └───┴───┴───┴───┴───┴───┴───┴───┘
   ↑ 保留                 ↑
```

- `1` = 电磁阀吸合（通电）
- `0` = 电磁阀释放（断电）

**示例**：要打开 CH1 和 CH3 两个通道 → `canData = 0b00000101 = 0x05`

---

## 六、常见问题排查

| 现象 | 可能原因 | 排查方法 |
|------|----------|----------|
| 发送一直返回 `HAL_BUSY` | 总线无其他节点应答，邮箱被占满 | 用逻辑分析仪量 CAN_TX 引脚，看有无波形 |
| 发送返回 `HAL_ERROR` | CAN 外设未初始化或进入错误状态 | 检查 `HAL_CAN_Start()` 是否调用 |
| 对方收不到数据 | 波特率不一致 | 确认两端的 Prescaler/BS1/BS2 完全相同 |
| 波形异常 | 没有外部收发器 | STM32 的 PA11/PA12 不能直接接 CAN 总线 |

---

## 七、文件清单

| 文件 | 作用 |
|------|------|
| `Core/Src/can.c` | CAN1 初始化 + `CAN_SendData()` 实现 |
| `Core/Inc/can.h` | CAN 句柄声明 + 函数原型 |
| `Core/Src/main.c` | 主循环，数据变化检测与发送调度 |

---

*生成日期：2026-06-17*
