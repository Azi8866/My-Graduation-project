/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    bsp_uart.c
  * @brief   USART1 DMA + 空闲中断收发驱动实现。
  ******************************************************************************
  */
/* USER CODE END Header */

/* Includes ------------------------------------------------------------------*/
#include "bsp_uart.h"
#include "usart.h"
#include "cmsis_os.h"
#include "string.h"

/* Private variables ---------------------------------------------------------*/
/* DMA 接收缓冲区。声明为 static，esp_frame_t 中的 pData 始终指向本缓冲区。
   处理任务需要尽快消费帧数据，因为下一次空闲中断会重新从缓冲区开头开始接收。 */
static uint8_t s_rxBuf[ESP_RX_BUF_SIZE];

/* CubeMX 在 freertos.c 中生成的 RTOS 对象句柄 */
extern osMessageQueueId_t espRxQueueHandle;
extern osMutexId_t        espTxMutexHandle;
extern osSemaphoreId_t    espTxDoneSemHandle;

/* Exported functions --------------------------------------------------------*/

/**
  * @brief  初始化 UART1 接收：使能空闲中断并启动 DMA 接收。
  * @retval 无
  */
void BSP_UART1_Init(void)
{
    __HAL_UART_ENABLE_IT(&huart1, UART_IT_IDLE);
    HAL_UART_Receive_DMA(&huart1, s_rxBuf, ESP_RX_BUF_SIZE);
}

/**
  * @brief  UART1 中断处理扩展函数，由 USART1_IRQHandler 调用。
  *         检测到空闲线后，把接收到的帧推入 espRxQueue。
  * @retval 无
  */
void BSP_UART1_IRQHandler(void)
{
    if (__HAL_UART_GET_FLAG(&huart1, UART_FLAG_IDLE) != RESET)
    {
        __HAL_UART_CLEAR_IDLEFLAG(&huart1);

        /* 在循环模式下，DMA 计数器从 ESP_RX_BUF_SIZE 递减到 0 后重新加载。
           下面计算的是从上一次重启以来当前周期内已接收的字节数。 */
        uint16_t rxLen = (uint16_t)(ESP_RX_BUF_SIZE - __HAL_DMA_GET_COUNTER(huart1.hdmarx));

        if ((rxLen > 0u) && (rxLen <= ESP_RX_BUF_SIZE))
        {
            esp_frame_t frame;
            frame.pData = s_rxBuf;
            frame.len   = rxLen;

            /* 处于中断上下文：timeout 必须为 0，不能阻塞。 */
            (void)osMessageQueuePut(espRxQueueHandle, &frame, 0u, 0u);
        }

        /* 重新从缓冲区开头启动接收。这样实现简单：每一帧都始于 s_rxBuf[0]，
           处理任务无需处理缓冲区回绕。 */
        (void)HAL_UART_AbortReceive(&huart1);
        (void)HAL_UART_Receive_DMA(&huart1, s_rxBuf, ESP_RX_BUF_SIZE);
    }
}

/**
  * @brief  通过 UART1 发送数据，使用 DMA，并用互斥量和二值信号量保护/同步。
  * @param  pData      待发送数据缓冲区
  * @param  len        数据长度（字节）
  * @param  timeoutMs  等待互斥量和信号量的最大时间（毫秒）
  * @retval 0 成功，负数为错误码
  */
int32_t BSP_UART1_Send(const uint8_t *pData, uint16_t len, uint32_t timeoutMs)
{
    if ((pData == NULL) || (len == 0u))
    {
        return -1;
    }

    if (osMutexAcquire(espTxMutexHandle, timeoutMs) != osOK)
    {
        return -2;  /* 获取发送互斥量失败 */
    }

    if (HAL_UART_Transmit_DMA(&huart1, (uint8_t *)pData, len) != HAL_OK)
    {
        (void)osMutexRelease(espTxMutexHandle);
        return -3;  /* DMA 启动失败 */
    }

    if (osSemaphoreAcquire(espTxDoneSemHandle, timeoutMs) != osOK)
    {
        /* 发送超时或 DMA 出错，强制终止发送并释放互斥量，避免其他任务永久阻塞。 */
        (void)HAL_UART_AbortTransmit(&huart1);
        (void)osMutexRelease(espTxMutexHandle);
        return -4;  /* 等待发送完成超时 */
    }

    (void)osMutexRelease(espTxMutexHandle);
    return 0;
}

/**
  * @brief  发送以 '\0' 结尾的字符串（方便发送 AT 命令）。
  * @param  str        字符串指针
  * @param  timeoutMs  最大等待时间（毫秒）
  * @retval 0 成功，负数为错误码
  */
int32_t BSP_UART1_SendString(const char *str, uint32_t timeoutMs)
{
    if (str == NULL)
    {
        return -1;
    }
    return BSP_UART1_Send((const uint8_t *)str, (uint16_t)strlen(str), timeoutMs);
}

/* HAL callbacks -------------------------------------------------------------*/

/**
  * @brief  UART 发送完成回调，释放发送完成信号量。
  * @param  huart UART 句柄
  * @retval 无
  */
void HAL_UART_TxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART1)
    {
        (void)osSemaphoreRelease(espTxDoneSemHandle);
    }
}

/**
  * @brief  UART 错误回调。如果 USART1 接收出错，则重新启动接收。
  * @param  huart UART 句柄
  * @retval 无
  */
void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART1)
    {
        (void)HAL_UART_AbortReceive(huart);
        (void)HAL_UART_Receive_DMA(huart, s_rxBuf, ESP_RX_BUF_SIZE);
    }
}
