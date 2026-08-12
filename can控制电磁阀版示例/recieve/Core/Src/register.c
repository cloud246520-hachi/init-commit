/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : register.c
  * @brief          : 74HC595 移位寄存器控制文件
  *                   通过 CAN 数据控制 4 个通道的高电平输出
  ******************************************************************************
  */
/* USER CODE END Header */

/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "register.h"
#include "can.h"

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

// 宏定义：SI 引脚操作
#define SI_HIGH()   HAL_GPIO_WritePin(SI_GPIO_PORT, SI_PIN, GPIO_PIN_SET)
#define SI_LOW()    HAL_GPIO_WritePin(SI_GPIO_PORT, SI_PIN, GPIO_PIN_RESET)

// 宏定义：SCK 引脚操作
#define SCK_HIGH()  HAL_GPIO_WritePin(SCK_GPIO_PORT, SCK_PIN, GPIO_PIN_SET)
#define SCK_LOW()   HAL_GPIO_WritePin(SCK_GPIO_PORT, SCK_PIN, GPIO_PIN_RESET)

// 宏定义：RCK 引脚操作
#define RCK_HIGH()  HAL_GPIO_WritePin(RCK_GPIO_PORT, RCK_PIN, GPIO_PIN_SET)
#define RCK_LOW()   HAL_GPIO_WritePin(RCK_GPIO_PORT, RCK_PIN, GPIO_PIN_RESET)

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
/* USER CODE BEGIN PV */

// 当前寄存器值
static uint8_t registerValue = 0x00;

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
/* USER CODE BEGIN PFP */

// 简单的延时函数
static void Delay_us(uint32_t us);

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/**
  * @brief  简单的微秒延时
  * @param  us: 延时微秒数
  * @retval None
  */
static void Delay_us(uint32_t us)
{
    volatile uint32_t count = us * (SystemCoreClock / 8000000);
    while(count--);
}

/**
  * @brief  初始化移位寄存器控制引脚
  * @param  None
  * @retval None
  */
void Register_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};
    
    // 使能 GPIO 时钟
    __HAL_RCC_GPIOA_CLK_ENABLE();
    
    // 配置 SI, SCK, RCK 引脚为推挽输出
    GPIO_InitStruct.Pin = SI_PIN | SCK_PIN | RCK_PIN;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(SI_GPIO_PORT, &GPIO_InitStruct);
    
    // 初始化所有引脚为低电平
    SI_LOW();
    SCK_LOW();
    RCK_LOW();
    
    // 清除寄存器值
    registerValue = 0x00;
}

/**
  * @brief  发送一个字节到移位寄存器
  * @param  data: 要发送的数据
  * @retval None
  */
void Register_SendByte(uint8_t data)
{
    uint8_t i;
    
    // 8 位数据，从最高位开始发送
    for(i = 0; i < 8; i++)
    {
        // 设置 SI 引脚
        if(data & 0x80)
        {
            SI_HIGH();
        }
        else
        {
            SI_LOW();
        }
        
        // 左移一位，准备发送下一位
        data <<= 1;
        
        // SCK 上升沿，数据移入寄存器
        SCK_HIGH();
        Delay_us(1);  // 短暂延时
        SCK_LOW();
        Delay_us(1);
    }
}

/**
  * @brief  更新移位寄存器输出 (RCK 上升沿)
  * @param  None
  * @retval None
  */
void Register_Update(void)
{
    // RCK 上升沿，将移位寄存器数据锁存到输出
    RCK_HIGH();
    Delay_us(1);
    RCK_LOW();
    Delay_us(1);
}

/**
  * @brief  设置指定通道的状态
  * @param  channel: 通道号 (1-4)
  * @param  state: 状态 (0=低电平，1=高电平)
  * @retval None
  */
void Register_SetChannel(uint8_t channel, uint8_t state)
{
    if(channel < 1 || channel > 4)
    {
        return;  // 无效的通道号
    }
    uint8_t bit = 1 << (channel - 1);
    
    if(state)
    {
        // 设置高电平
        registerValue |= bit;
    }
    else
    {
        // 设置低电平
        registerValue &= ~bit;
    }
    
    // 发送更新后的值到移位寄存器
    Register_SendByte(registerValue);
    Register_Update();
}

/**
  * @brief  根据 CAN 数据设置输出
  * 
  * 控制逻辑：
  * controlValue = 1  -> 只有通道 1 高电平 (QA=1)
  * controlValue = 2  -> 只有通道 2 高电平 (QB=1)
  * controlValue = 3  -> 通道 1,2 高电平 (QA=1, QB=1)
  * controlValue = 4  -> 只有通道 3 高电平 (QC=1)
  * controlValue = 5  -> 通道 1,3 高电平 (QA=1, QC=1)
  * controlValue = 6  -> 通道 2,3 高电平 (QB=1, QC=1)
  * controlValue = 7  -> 通道 1,2,3 高电平 (QA=1, QB=1, QC=1)
  * controlValue = 8  -> 只有通道 4 高电平 (QD=1)
  * ...
  * controlValue = 15 -> 所有通道高电平 (QA=1, QB=1, QC=1, QD=1)
  * 
  * @param  controlValue: 控制值 (0-15)
  * @retval None
  */
void Register_SetByCANData(uint8_t controlValue)
{
    // 只取低 4 位 (0-15)
    registerValue = controlValue & 0x0F;
    
    // 发送数据到移位寄存器
    Register_SendByte(registerValue);
    Register_Update();
}

/**
  * @brief  获取当前寄存器值
  * @param  None
  * @retval 当前寄存器值
  */
uint8_t Register_GetValue(void)
{
    return registerValue;
}

/**
  * @brief  清除所有输出 (全部低电平)
  * @param  None
  * @retval None
  */
void Register_Clear(void)
{
    registerValue = 0x00;
    Register_SendByte(registerValue);
    Register_Update();
}

/* USER CODE END 0 */
