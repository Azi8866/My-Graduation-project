/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    bsp_uart.h
  * @brief   USART1 驱动，用于连接 ESP8266（AT MQTT 固件）。
  *
  *          - 接收：DMA 循环模式 + UART 空闲中断，帧信息推入 CubeMX 中创建的
  *                  espRxQueue。
  *          - 发送：DMA 正常模式 + 二值信号量 + 互斥量。
  *
  *          注意：USART1 及其 DMA 通道的中断优先级必须处于 FreeRTOS 可调用
  *                系统服务的中断优先级范围内。本项目已将 USART1 优先级降到 6，
  *                建议把 DMA1_Channel4/5 优先级也设置为 6。
  ******************************************************************************
  */
/* USER CODE END Header */

#ifndef __BSP_UART_H
#define __BSP_UART_H

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include <stdint.h>

/* Exported defines ----------------------------------------------------------*/
#define ESP_RX_BUF_SIZE    1024u   /* DMA 接收缓冲区大小，必须大于等于最大 MQTT 帧 */

/* Exported types ------------------------------------------------------------*/
/**
  * @brief  从 UART 中断传给 ESP 处理任务的帧描述符。
  *         pData 指向 DMA 接收缓冲区；处理任务需要尽快解析或拷贝数据，
  *         因为下一帧会覆盖同一缓冲区。
  */
typedef struct
{
    uint8_t  *pData;
    uint16_t len;
} esp_frame_t;

/* Exported functions prototypes ---------------------------------------------*/
void    BSP_UART1_Init(void);
int32_t BSP_UART1_Send(const uint8_t *pData, uint16_t len, uint32_t timeoutMs);
int32_t BSP_UART1_SendString(const char *str, uint32_t timeoutMs);
void    BSP_UART1_IRQHandler(void);

#ifdef __cplusplus
}
#endif

#endif /* __BSP_UART_H */
