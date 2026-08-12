/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : can.c
  * @brief          : CAN 驱动文件
  *                   中断触发接收，解析数据后控制 74HC595 移位寄存器
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "can.h"
/* USER CODE BEGIN Includes */
#include <string.h>
#include "register.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/** @brief 目标控制帧的 CAN 标准 ID */
#define TARGET_CAN_STD_ID    0x123U

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
/* USER CODE BEGIN PV */

// CAN 接收缓冲区（中断中使用）
static CAN_RxHeaderTypeDef canRxHeader;
static uint8_t              canRxData[8];

// 全局接收数据（供外部模块读取）
CAN_DataTypeDef  g_canReceivedData;

// CAN 接收完成标志（中断置位，用户清零）
volatile uint8_t canDataReceived = 0;

// CAN 发送邮箱
static uint32_t canTxMailbox;

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/**
  * @brief  初始化 CAN 接收（配置滤波器 + 启动 + 使能中断）
  * @param  hcan: CAN 句柄指针
  * @retval None
  */
void CAN_Init_Receiver(CAN_HandleTypeDef *hcan)
{
    /* ---- 配置滤波器：只接收 StdId = 0x123 的标准帧 ---- */
    CAN_FilterTypeDef sFilterConfig;

    sFilterConfig.FilterBank           = 0;
    sFilterConfig.FilterMode           = CAN_FILTERMODE_IDMASK;
    sFilterConfig.FilterScale          = CAN_FILTERSCALE_32BIT;
    sFilterConfig.FilterIdHigh         = (TARGET_CAN_STD_ID << 5);   // 标准 ID 左移 5 位对齐
    sFilterConfig.FilterIdLow          = 0x0000;
    sFilterConfig.FilterMaskIdHigh     = 0x7FF << 5;                 // 掩码：精确匹配 11 位 ID
    sFilterConfig.FilterMaskIdLow      = 0x0000;
    sFilterConfig.FilterFIFOAssignment = CAN_RX_FIFO0;
    sFilterConfig.FilterActivation     = ENABLE;
    sFilterConfig.SlaveStartFilterBank = 14;

    if (HAL_CAN_ConfigFilter(hcan, &sFilterConfig) != HAL_OK)
    {
        Error_Handler();
    }

    /* ---- 使能 RX FIFO0 消息挂起中断 ---- */
    if (HAL_CAN_ActivateNotification(hcan, CAN_IT_RX_FIFO0_MSG_PENDING) != HAL_OK)
    {
        Error_Handler();
    }

    /* ---- 启动 CAN 外设 ---- */
    if (HAL_CAN_Start(hcan) != HAL_OK)
    {
        Error_Handler();
    }
}

/**
  * @brief  CAN RX FIFO0 消息挂起中断回调
  *         （由 HAL_CAN_IRQHandler 自动调用）
  *         解析收到的数据并完成对移位寄存器的控制
  * @param  hcan: CAN 句柄指针
  * @retval None
  */
void HAL_CAN_RxFifo0MsgPendingCallback(CAN_HandleTypeDef *hcan)
{
    /* 从 FIFO0 读取 CAN 消息 */
    if (HAL_CAN_GetRxMessage(hcan, CAN_RX_FIFO0, &canRxHeader, canRxData) != HAL_OK)
    {
        return;  // 读取失败，直接返回
    }

    /* 填充全局数据结构 */
    g_canReceivedData.StdId = canRxHeader.StdId;
    g_canReceivedData.ExtId = canRxHeader.ExtId;
    g_canReceivedData.IDE   = canRxHeader.IDE;
    g_canReceivedData.RTR   = canRxHeader.RTR;
    g_canReceivedData.DLC   = canRxHeader.DLC;
    memcpy(g_canReceivedData.Data, canRxData, 8);

    /* 置位接收标志 */
    canDataReceived = 1;

    /* ---- 解析数据并控制移位寄存器 ---- */
    /* 只处理目标 ID 的标准数据帧 */
    if (canRxHeader.StdId == TARGET_CAN_STD_ID &&
        canRxHeader.IDE   == CAN_ID_STD &&
        canRxHeader.RTR   == CAN_RTR_DATA)
    {
        // 取第一个字节的低 4 位控制 4 个通道
        // bit0 = CH1(QA), bit1 = CH2(QB), bit2 = CH3(QC), bit3 = CH4(QD)
        uint8_t controlValue = canRxData[0];
        Register_SetByCANData(controlValue);
    }
}

/**
  * @brief  获取 CAN 接收标志位
  * @param  None
  * @retval 1: 已接收到新数据，0: 无新数据
  */
uint8_t CAN_GetReceivedFlag(void)
{
    return canDataReceived;
}

/**
  * @brief  清除 CAN 接收标志位
  * @param  None
  * @retval None
  */
void CAN_ClearReceivedFlag(void)
{
    canDataReceived = 0;
}

/**
  * @brief  获取接收到的标准 ID
  * @param  None
  * @retval 标准 ID 值
  */
uint32_t CAN_GetReceivedStdId(void)
{
    return g_canReceivedData.StdId;
}

/**
  * @brief  获取接收到的扩展 ID
  * @param  None
  * @retval 扩展 ID 值
  */
uint32_t CAN_GetReceivedExtId(void)
{
    return g_canReceivedData.ExtId;
}

/**
  * @brief  获取接收到的数据长度
  * @param  None
  * @retval 数据长度 (0-8)
  */
uint8_t CAN_GetReceivedDLC(void)
{
    return g_canReceivedData.DLC;
}

/**
  * @brief  获取接收到的指定位置数据
  * @param  index: 数据索引 (0-7)
  * @retval 数据值
  */
uint8_t CAN_GetReceivedData(uint8_t index)
{
    if (index < 8)
    {
        return g_canReceivedData.Data[index];
    }
    return 0;
}

/**
  * @brief  获取完整的接收数据数组
  * @param  pData: 数据缓冲区指针
  * @param  length: 数据长度 (<=8)
  * @retval None
  */
void CAN_GetReceivedDataArray(uint8_t *pData, uint8_t length)
{
    if (pData != NULL && length <= 8)
    {
        memcpy(pData, g_canReceivedData.Data, length);
    }
}

/**
  * @brief  检查是否为特定 ID 的帧
  * @param  stdId: 要检查的标准 ID
  * @retval 1: 是，0: 否
  */
uint8_t CAN_CheckStdId(uint32_t stdId)
{
    return (g_canReceivedData.StdId == stdId) ? 1 : 0;
}

/**
  * @brief  检查是否为扩展 ID 帧
  * @param  None
  * @retval 1: 是扩展帧，0: 是标准帧
  */
uint8_t CAN_IsExtendedFrame(void)
{
    return (g_canReceivedData.IDE == CAN_ID_EXT) ? 1 : 0;
}

/**
  * @brief  检查是否为远程帧
  * @param  None
  * @retval 1: 是远程帧，0: 是数据帧
  */
uint8_t CAN_IsRemoteFrame(void)
{
    return (g_canReceivedData.RTR == CAN_RTR_REMOTE) ? 1 : 0;
}

/**
  * @brief  发送 CAN 数据帧（标准 ID）
  * @param  StdId: 标准 ID (11 位)
  * @param  pData: 数据指针
  * @param  DLC:   数据长度 (0-8)
  * @retval HAL 状态
  */
HAL_StatusTypeDef CAN_SendData(uint32_t StdId, uint8_t *pData, uint8_t DLC)
{
    CAN_TxHeaderTypeDef txHeader;

    txHeader.StdId              = StdId;
    txHeader.ExtId              = 0;
    txHeader.IDE                = CAN_ID_STD;
    txHeader.RTR                = CAN_RTR_DATA;
    txHeader.DLC                = DLC;
    txHeader.TransmitGlobalTime = DISABLE;

    /* 检查是否有可用的发送邮箱 */
    if (HAL_CAN_GetTxMailboxesFreeLevel(&hcan) == 0)
    {
        return HAL_ERROR;
    }

    return HAL_CAN_AddTxMessage(&hcan, &txHeader, pData, &canTxMailbox);
}

/**
  * @brief  发送 CAN 数据帧（扩展 ID）
  * @param  ExtId: 扩展 ID (29 位)
  * @param  pData: 数据指针
  * @param  DLC:   数据长度 (0-8)
  * @retval HAL 状态
  */
HAL_StatusTypeDef CAN_SendDataExt(uint32_t ExtId, uint8_t *pData, uint8_t DLC)
{
    CAN_TxHeaderTypeDef txHeader;

    txHeader.ExtId              = ExtId;
    txHeader.IDE                = CAN_ID_EXT;
    txHeader.RTR                = CAN_RTR_DATA;
    txHeader.DLC                = DLC;
    txHeader.TransmitGlobalTime = DISABLE;

    /* 检查是否有可用的发送邮箱 */
    if (HAL_CAN_GetTxMailboxesFreeLevel(&hcan) == 0)
    {
        return HAL_ERROR;
    }

    return HAL_CAN_AddTxMessage(&hcan, &txHeader, pData, &canTxMailbox);
}

/* USER CODE END 0 */

CAN_HandleTypeDef hcan;

/* CAN init function */
void MX_CAN_Init(void)
{

  /* USER CODE BEGIN CAN_Init 0 */

  /* USER CODE END CAN_Init 0 */

  /* USER CODE BEGIN CAN_Init 1 */

  /* USER CODE END CAN_Init 1 */
  hcan.Instance                  = CAN;
  hcan.Init.Prescaler            = 3;
  hcan.Init.Mode                 = CAN_MODE_NORMAL;   // 正常模式（与 F4 工程一致）
  hcan.Init.SyncJumpWidth        = CAN_SJW_1TQ;
  hcan.Init.TimeSeg1             = CAN_BS1_13TQ;
  hcan.Init.TimeSeg2             = CAN_BS2_2TQ;
  hcan.Init.TimeTriggeredMode    = DISABLE;
  hcan.Init.AutoBusOff           = DISABLE;
  hcan.Init.AutoWakeUp           = DISABLE;
  hcan.Init.AutoRetransmission   = DISABLE;
  hcan.Init.ReceiveFifoLocked    = DISABLE;
  hcan.Init.TransmitFifoPriority = DISABLE;
  if (HAL_CAN_Init(&hcan) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN CAN_Init 2 */

  /* USER CODE END CAN_Init 2 */

}

void HAL_CAN_MspInit(CAN_HandleTypeDef* canHandle)
{

  GPIO_InitTypeDef GPIO_InitStruct = {0};
  if(canHandle->Instance==CAN)
  {
  /* USER CODE BEGIN CAN_MspInit 0 */
    /* 使能 CAN 中断，优先级 0（最高） */
    HAL_NVIC_SetPriority(CEC_CAN_IRQn, 0, 0);
    HAL_NVIC_EnableIRQ(CEC_CAN_IRQn);
  /* USER CODE END CAN_MspInit 0 */
    /* CAN clock enable */
    __HAL_RCC_CAN1_CLK_ENABLE();

    __HAL_RCC_GPIOB_CLK_ENABLE();
    /**CAN GPIO Configuration
    PB8     ------> CAN_RX
    PB9     ------> CAN_TX
    */
    GPIO_InitStruct.Pin       = GPIO_PIN_8 | GPIO_PIN_9;
    GPIO_InitStruct.Mode      = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull      = GPIO_NOPULL;
    GPIO_InitStruct.Speed     = GPIO_SPEED_FREQ_HIGH;
    GPIO_InitStruct.Alternate = GPIO_AF4_CAN;
    HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  /* USER CODE BEGIN CAN_MspInit 1 */

  /* USER CODE END CAN_MspInit 1 */
  }
}

void HAL_CAN_MspDeInit(CAN_HandleTypeDef* canHandle)
{

  if(canHandle->Instance==CAN)
  {
  /* USER CODE BEGIN CAN_MspDeInit 0 */

  /* USER CODE END CAN_MspDeInit 0 */
    /* Peripheral clock disable */
    __HAL_RCC_CAN1_CLK_DISABLE();

    /**CAN GPIO Configuration
    PB8     ------> CAN_RX
    PB9     ------> CAN_TX
    */
    HAL_GPIO_DeInit(GPIOB, GPIO_PIN_8 | GPIO_PIN_9);

  /* USER CODE BEGIN CAN_MspDeInit 1 */

  /* USER CODE END CAN_MspDeInit 1 */
  }
}

/* USER CODE BEGIN 1 */

/* USER CODE END 1 */
