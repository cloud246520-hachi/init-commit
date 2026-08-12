/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : register.h
  * @brief          : 74HC595 移位寄存器控制头文件
  *                   通过 CAN 数据控制 4 个通道的高电平输出
  ******************************************************************************
  */
/* USER CODE END Header */

/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef __REGISTER_H
#define __REGISTER_H

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "main.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

/* USER CODE END Includes */

/* Exported types ------------------------------------------------------------*/
/* USER CODE BEGIN ET */

/* USER CODE END ET */

/* Exported constants --------------------------------------------------------*/
/* USER CODE BEGIN EC */

// 移位寄存器控制引脚定义
// PA0 = SCK, PA1 = RCK, PA2 = SI
#define SI_GPIO_PORT        GPIOA
#define SI_PIN              GPIO_PIN_2

#define SCK_GPIO_PORT       GPIOA
#define SCK_PIN             GPIO_PIN_0

#define RCK_GPIO_PORT       GPIOA
#define RCK_PIN             GPIO_PIN_1

// 输出通道定义 (对应 74HC595 的输出引脚)
#define CHANNEL_1           (1 << 0)  // QA - 通道 1
#define CHANNEL_2           (1 << 1)  // QB - 通道 2
#define CHANNEL_3           (1 << 2)  // QC - 通道 3
#define CHANNEL_4           (1 << 3)  // QD - 通道 4

/* USER CODE END EC */

/* Exported macro ------------------------------------------------------------*/
/* USER CODE BEGIN EM */

/* USER CODE END EM */

/* Exported functions prototypes ---------------------------------------------*/
/* USER CODE BEGIN EFP */

// 移位寄存器初始化
void Register_Init(void);

// 发送一个字节到移位寄存器
void Register_SendByte(uint8_t data);

// 更新移位寄存器输出
void Register_Update(void);

// 设置通道状态 (channel: 1-4, state: 0 或 1)
void Register_SetChannel(uint8_t channel, uint8_t state);

// 根据 CAN 数据设置输出
// controlValue: 控制值 (1=通道 1, 2=通道 2, 4=通道 3, 15=全部)
void Register_SetByCANData(uint8_t controlValue);

// 获取当前寄存器值
uint8_t Register_GetValue(void);

// 清除所有输出
void Register_Clear(void);

/* USER CODE END EFP */

/* Private defines -----------------------------------------------------------*/
/* USER CODE BEGIN Private defines */

/* USER CODE END Private defines */

#ifdef __cplusplus
}
#endif

#endif /* __REGISTER_H */
