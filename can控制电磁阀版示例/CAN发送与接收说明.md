<h1 style="color: blue;">接收</h1>

# STM32F072C8T6 — 移位寄存器控制

## 硬件

| 项目 | 规格 |
|------|------|
| MCU | STM32F072C8T6 (48-pin, Cortex-M0) |
| 时钟源 | HSI48 (48 MHz) |
| 系统时钟 | 48 MHz (AHB/APB1 均不分频) |
| CAN 收发器 | PB8 (CAN_RX) / PB9 (CAN_TX), AF4 |

---

## 引脚分配

### CAN

| 引脚 | 方向 | 功能 | 
|------|------|------|
| PB8 | 输入 | CAN_RX |
| PB9 | 输出 | CAN_TX |

### 74HC595 移位寄存器

| 引脚 | 接 74HC595 | 说明 |
|------|-----------|------|
| PA0 | SCK (11脚) | 移位时钟，上升沿移入数据 |
| PA1 | RCK (12脚) | 锁存时钟，上升沿输出到 QA~QH |
| PA2 | SI (14脚) | 串行数据输入 |

### 指示灯

| 引脚 | 说明 |
|------|------|
| PB4 | 接收心跳 LED，每收到一帧翻转一次 |

---

## CAN 配置

### 波特率：1 Mbps

```
CAN 时钟 = PCLK1 = 48 MHz
TQ = 48 MHz / Prescaler(3) = 16 MHz
每 bit = 1 (Sync) + 13 (BS1) + 2 (BS2) = 16 TQ
波特率 = 16 MHz / 16 = 1 Mbps
采样点 = (1+13)/16 = 87.5%
```

| 参数 | 值 |
|------|-----|
| Prescaler | 3 |
| BS1 | 13 TQ |
| BS2 | 2 TQ |
| SJW | 1 TQ |
| Mode | Normal |

### 滤波器

| 参数 | 值 |
|------|-----|
| 模式 | ID Mask (标识符掩码模式) |
| 目标 ID | `0x123` (根据需求自行修改) |
| 掩码 | `0x7FF` (精确匹配所有 11 位) |
| FIFO | FIFO0 |



---

## 软件



### 数据流

```
CAN 总线
  │
  ▼
PB8/PB9 → CAN 外设 → RX FIFO0
  │
  ▼
CEC_CAN_IRQHandler (stm32f0xx_it.c)
  └─ HAL_CAN_IRQHandler (HAL 库)
       └─ HAL_CAN_RxFifo0MsgPendingCallback (can.c)  ← 中断上下文
            ├─ HAL_CAN_GetRxMessage()     读取帧数据
            ├─ 填充 g_canReceivedData     全局结构体
            ├─ canDataReceived = 1        通知主循环
            └─ Register_SetByCANData()    直接控制 74HC595 ← 关键！
                 ├─ Register_SendByte()   移位输出 8 位
                 └─ Register_Update()     RCK 锁存
  │
  ▼
主循环 (main.c)
  └─ if (canDataReceived)
       ├─ HAL_GPIO_TogglePin(PB4)  翻转心跳 LED
       ├─ CAN_ClearReceivedFlag()  清除标志
       └─ __WFI()                  休眠等中断
```

### 中断配置

| 项目 | 值 |
|------|-----|
| 中断向量 | `CEC_CAN_IRQn` |
| 优先级 |(自己设置，默认0) |
| 触发源 | `CAN_IT_RX_FIFO0_MSG_PENDING` |

---

### 全局变量

| 变量 | 类型 | 说明 |
|------|------|------|
| `g_canReceivedData` | `CAN_DataTypeDef` | 最新接收帧的完整数据 |
| `canDataReceived` | `volatile uint8_t` | 接收标志 (中断置 1，用户清 0) |
---

## 74HC595 控制 API

| 函数 | 说明 |
|------|------|
| `Register_Init()` | 初始化 PA0/PA1/PA2 为推挽输出，全部拉低 |
| `Register_SendByte(data)` | 发送 1 字节到移位寄存器 (MSB first) |
| `Register_Update()` | RCK 锁存，更新输出引脚 QA~QH |
| `Register_SetChannel(ch, state)` | 逐通道控制 (ch: 1-4, state: 0/1) |
| `Register_SetByCANData(value)` | **位掩码一次性控制 4 通道** (value: 0-15) |
| `Register_Clear()` | 全部输出清零 |
| `Register_GetValue()` | 返回当前寄存器值 |

### Register_SetByCANData 控制值

| value | QA (CH1) | QB (CH2) | QC (CH3) | QD (CH4) |
|-------|----------|----------|----------|----------|
| 0 | OFF | OFF | OFF | OFF |
| 1 | **ON** | OFF | OFF | OFF |
| 2 | OFF | **ON** | OFF | OFF |
| 3 | **ON** | **ON** | OFF | OFF |
| 4 | OFF | OFF | **ON** | OFF |
| ... | ... | ... | ... | ... |

> 值 = bit0×1 + bit1×2 + bit2×4 + bit3×8，每个 bit 对应一个通道。

---




<h1 style="color: blue;">发送</h1>

# CAN 控制电磁阀 说明（F4为例）

---

## 一、硬件连接

| 引脚 | 功能 | 说明 |
|------|------|------|
| PA11 | CAN1_RX | 接收 |
| PA12 | CAN1_TX | 发送 |

---

## 二、CAN 配置一览

### 波特率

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

---

*生成日期：2026-06-17*
