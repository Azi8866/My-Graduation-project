/**
 ******************************************************************************
 * @file    bsp_dht11.h
 * @brief   DHT11 数字温湿度传感器驱动
 * @note    对外接口：
 *           - DHT11_Init()     — 初始化（上电后调用一次）
 *           - DHT11_ReadData() — 阻塞读取温湿度（约 25 ms），返回状态码
 *
 * ## 硬件连接
 *   - DATA 引脚需外接 4.7 kΩ – 10 kΩ 上拉电阻到 VCC。
 *   - 引脚定义（PA1）取自 main.h 中的 DHT11_DATA_Pin / DHT11_DATA_GPIO_Port。
 *
 * ## 使用示例
 *   @code
 *   #include "bsp_dht11.h"
 *
 *   int main(void) {
 *       HAL_Init();
 *       SystemClock_Config();
 *       DHT11_Init();
 *
 *       uint8_t hum, temp;
 *       if (DHT11_ReadData(&hum, &temp) == DHT11_OK) {
 *           printf("湿度: %d%%, 温度: %d°C\n", hum, temp);
 *       }
 *   }
 *   @endcode
 ******************************************************************************
 */

#ifndef __BSP_DHT11_H
#define __BSP_DHT11_H

#ifdef __cplusplus
extern "C" {
#endif

/* 头文件 --------------------------------------------------------------------*/
#include "stdint.h"

/* 对外常量 ------------------------------------------------------------------*/

/**
 * @name    DHT11_Status
 * @brief   DHT11_ReadData() 返回值定义
 */
#define DHT11_OK          0x00U   /*!< 读取成功，数据有效                */
#define DHT11_ERR_TIMEOUT 0x01U   /*!< 传感器无应答，超时               */
#define DHT11_ERR_CRC     0x02U   /*!< 校验和不匹配，数据可能损坏        */

/* 对外类型 ------------------------------------------------------------------*/

/**
 * @brief  DHT11 数据结构体（供 DHT11_Read() 批量读取接口使用）
 */
typedef struct {
    uint8_t humidity;    /*!< 相对湿度（整数，单位 %，范围 20–90）  */
    uint8_t temperature; /*!< 温度     （整数，单位 °C，范围 0–50） */
} DHT11_Data;

/* 对外函数声明 --------------------------------------------------------------*/

/**
 * @brief  初始化 DHT11 的 GPIO 与微秒延时基础设施。
 * @note   在 SystemClock_Config() 和 MX_GPIO_Init() 之后调用一次。
 *         本函数将 DATA 引脚配置为开漏输出 + 上拉，适配 DHT11 单总线协议。
 */
void DHT11_Init(void);

/**
 * @brief  从 DHT11 阻塞读取一次温湿度数据。
 * @param  humidity    : [出] 相对湿度，单位 %（0–100）
 * @param  temperature : [出] 温度，单位 °C（0–50）
 * @retval DHT11_OK           读取成功
 * @retval DHT11_ERR_TIMEOUT  传感器无应答
 * @retval DHT11_ERR_CRC      数据校验失败
 * @note   本函数阻塞约 25 ms，在约 4 ms 的数据传输窗口内关闭全局中断，
 *         以保证微秒级脉宽测量的精度。
 */
uint8_t DHT11_ReadData(uint8_t *humidity, uint8_t *temperature);

/**
 * @brief  便捷封装 —— 功能同 DHT11_ReadData()，以结构体形式返回数据。
 * @param  data : [出] 指向 DHT11_Data 结构体的指针
 * @retval 同 DHT11_ReadData()
 */
uint8_t DHT11_Read(DHT11_Data *data);

#ifdef __cplusplus
}
#endif

#endif /* __BSP_DHT11_H */
