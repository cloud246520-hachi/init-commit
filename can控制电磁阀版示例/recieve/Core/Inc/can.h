/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : can.h
  * @brief          : CAN 驱动头文件
  *                   提供 CAN 中断接收和发送功能
  ******************************************************************************
  */
/* USER CODE END Header */
/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef __CAN_H__
#define __CAN_H__

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "main.h"

/* USER CODE BEGIN Includes */

/* USER CODE END Includes */

extern CAN_HandleTypeDef hcan;

/* USER CODE BEGIN Private defines */

/**
  * @brief  CAN 接收数据结构体
  */
typedef struct
{
    uint32_t StdId;          // 标准 ID (11 位)
    uint32_t ExtId;          // 扩展 ID (29 位)
    uint32_t IDE;            // ID 类型 (CAN_ID_STD 或 CAN_ID_EXT)
    uint32_t RTR;            // 远程发送请求 (CAN_RTR_DATA 或 CAN_RTR_REMOTE)
    uint8_t  DLC;            // 数据长度码 (0-8)
    uint8_t  Data[8];        // 数据字节
} CAN_DataTypeDef;

/** @brief 全局接收数据（由中断回调更新） */
extern CAN_DataTypeDef g_canReceivedData;

/** @brief 接收完成标志（由中断回调置位，用户清除） */
extern volatile uint8_t canDataReceived;

/* USER CODE END Private defines */

void MX_CAN_Init(void);

/* USER CODE BEGIN Prototypes */

/* ---- 接收相关 ---- */
void     CAN_Init_Receiver(CAN_HandleTypeDef *hcan);
uint8_t  CAN_GetReceivedFlag(void);
void     CAN_ClearReceivedFlag(void);
uint32_t CAN_GetReceivedStdId(void);
uint32_t CAN_GetReceivedExtId(void);
uint8_t  CAN_GetReceivedDLC(void);
uint8_t  CAN_GetReceivedData(uint8_t index);
void     CAN_GetReceivedDataArray(uint8_t *pData, uint8_t length);
uint8_t  CAN_CheckStdId(uint32_t stdId);
uint8_t  CAN_IsExtendedFrame(void);
uint8_t  CAN_IsRemoteFrame(void);

/* ---- 发送相关 ---- */
HAL_StatusTypeDef CAN_SendData(uint32_t StdId, uint8_t *pData, uint8_t DLC);
HAL_StatusTypeDef CAN_SendDataExt(uint32_t ExtId, uint8_t *pData, uint8_t DLC);

/* USER CODE END Prototypes */

#ifdef __cplusplus
}
#endif

#endif /* __CAN_H__ */
