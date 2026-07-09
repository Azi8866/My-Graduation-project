/**
 ******************************************************************************
 * @file    bsp_delay.h
 * @brief   基于 DWT 周期计数器的微秒级精确延时工具
 * @note    使用 Cortex-M3 内核自带的 DWT（数据观察点与跟踪）单元，
 *          不占用任何定时器外设。调用前需确保 HAL 已正确设置
 *          SystemCoreClock（在 SystemClock_Config() 之后）。
 *
 * ## 对外接口
 *  - Delay_Init()  — 使能 DWT 周期计数器（时钟配置完成后调用一次）
 *  - Delay_us()    — 微秒级阻塞延时
 *  - Delay_ms()    — 毫秒级阻塞延时（内部调用 HAL_Delay，免除长时间关中断）
 ******************************************************************************
 */

#ifndef __BSP_DELAY_H
#define __BSP_DELAY_H

#ifdef __cplusplus
extern "C" {
#endif

/* 头文件 --------------------------------------------------------------------*/
#include "stdint.h"

/* 对外函数声明 --------------------------------------------------------------*/

/**
 * @brief  初始化 DWT 周期计数器，用于微秒级延时。
 * @note   必须在 SystemClock_Config() 之后调用一次。
 */
void Delay_Init(void);

/**
 * @brief  微秒级阻塞延时。
 * @param  us : 延时长度（微秒），范围 1 – 0xFFFFFFFF
 * @note   72 MHz 下最长可延时约 71 秒，超限会绕回。
 *         延时期间关闭全局中断以保证时序精度。
 */
void Delay_us(uint32_t us);

/**
 * @brief  毫秒级阻塞延时。
 * @param  ms : 延时长度（毫秒）
 * @note   内部委托给 HAL_Delay() 实现，避免长时间关闭中断。
 */
void Delay_ms(uint32_t ms);

#ifdef __cplusplus
}
#endif

#endif /* __BSP_DELAY_H */
