/**
 ******************************************************************************
 * @file    bsp_ts.h
 * @brief   土壤湿度传感器驱动（ADC 接口）
 * @note    对外接口：
 *          - TS_Init()       — 初始化 ADC 并校准传感器基准
 *          - TS_ReadRaw()    — 读取 ADC 原始值
 *          - TS_ReadPercent()- 读取土壤湿度百分比（0–100 %）
 *
 * ## 硬件连接
 *   - AO 引脚 → PA2（ADC1_IN2，参见 main.h 中的 TS_DATA_Pin）
 *   - VCC → 3.3V / 5V
 *   - GND → GND
 *   - DO 引脚（数字输出）本驱动中不使用
 *
 * ## 工作原理
 *   传感器模块内部为探针电阻 + 固定电阻构成的分压电路：
 *   - 干燥土壤 : 探针电阻大 → AO 电压高 → ADC 值大（接近 4095）
 *   - 湿润土壤 : 探针电阻小 → AO 电压低 → ADC 值小（接近 0）
 *   因此 ADC 原始值与湿度呈反比关系。
 *
 *   ADC 原始值 → 湿度百分比的线性映射（反比修正）：
 *     humidity(%) = (TS_ADC_AIR - adc_avg) * 100 / (TS_ADC_AIR - TS_ADC_WATER)
 *     其中 TS_ADC_AIR 是传感器悬空（完全干燥）时的 ADC 读数，
 *         TS_ADC_WATER 是传感器浸水时的 ADC 读数。
 *
 * ## 使用示例
 *   @code
 *   #include "bsp_ts.h"
 *
 *   int main(void) {
 *       HAL_Init();
 *       SystemClock_Config();
 *       MX_ADC1_Init();
 *       TS_Init();
 *
 *       uint8_t moisture;
 *       if (TS_ReadPercent(&moisture) == TS_OK) {
 *           printf("土壤湿度: %d%%\n", moisture);
 *       }
 *   }
 *   @endcode
 ******************************************************************************
 */

#ifndef __BSP_TS_H
#define __BSP_TS_H

#ifdef __cplusplus
extern "C" {
#endif

/* 头文件 --------------------------------------------------------------------*/
#include "stdint.h"

/* 对外常量 ------------------------------------------------------------------*/

/**
 * @name    TS_Status
 * @brief   TS_ReadRaw() / TS_ReadPercent() 返回值定义
 */
#define TS_OK          0x00U   /*!< 读取成功，数据有效                */
#define TS_ERR_PARAM   0x01U   /*!< 参数无效（NULL 指针）             */
#define TS_ERR_ADC     0x02U   /*!< ADC 转换超时或失败               */

/**
 * @name    TS 校准基准值
 * @brief  用于 ADC 原始值 → 湿度百分比的线性映射。
 *         传感器模块 AO 输出与湿度呈反比：干燥 → ADC 高，浸水 → ADC 低。
 *         实际使用时应根据具体传感器标定后修改这两个值。
 * @{
 */
#define TS_ADC_AIR     4095U   /*!< 悬空（完全干燥）时的 ADC 原始值         */
#define TS_ADC_WATER    1000U  /*!< 浸水时的 ADC 原始值（典型值，需实测）   */
/** @} */

/**
 * @name    TS 采样参数
 * @{
 */
#define TS_SAMPLE_COUNT 8U     /*!< 单次读取的采样次数（取平均）           */
/** @} */

/**
 * @name    TS 百分比限幅
 * @brief  ADC 值可能因传感器差异超出 [DRY, WET] 范围，将百分比钳制在 0–100。
 * @{
 */
#define TS_PERCENT_MIN  0U     /*!< 湿度百分比下限                          */
#define TS_PERCENT_MAX  100U   /*!< 湿度百分比上限                          */
/** @} */

/* 对外类型 ------------------------------------------------------------------*/

/* 对外函数声明 --------------------------------------------------------------*/

/**
 * @brief  初始化土壤湿度传感器。
 * @note   在 MX_ADC1_Init() 之后调用一次。
 *         本函数对 ADC 进行自校准以提高精度。
 *         如需修改 TS_ADC_AIR / TS_ADC_WATER 基准值，请在调用本函数前
 *         通过宏定义覆盖。
 */
void TS_Init(void);

/**
 * @brief  读取 ADC 原始值（多次采样取平均）。
 * @param  raw : [出] 平均后的 ADC 原始值（12 位，范围 0–4095）
 * @retval TS_OK           读取成功
 * @retval TS_ERR_PARAM    参数无效（raw 为 NULL）
 * @retval TS_ERR_ADC      ADC 转换失败
 * @note   阻塞式，约 n × (采样时间 + 转换时间 + 处理时间)，
 *         n = TS_SAMPLE_COUNT（默认 8 次）。
 */
uint8_t TS_ReadRaw(uint16_t *raw);

/**
 * @brief  读取土壤湿度百分比（多次采样取平均后线性映射）。
 * @param  percent : [出] 土壤湿度百分比（0–100 %，钳制后）
 * @retval TS_OK           读取成功
 * @retval TS_ERR_PARAM    参数无效（percent 为 NULL）
 * @retval TS_ERR_ADC      ADC 转换失败
 * @note   百分比 = (TS_ADC_AIR - raw) * 100 / (TS_ADC_AIR - TS_ADC_WATER)
 *         结果自动钳制在 [0, 100] 范围。
 */
uint8_t TS_ReadPercent(uint8_t *percent);

#ifdef __cplusplus
}
#endif

#endif /* __BSP_TS_H */
