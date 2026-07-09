/**
 ******************************************************************************
 * @file    bsp_key.h
 * @brief   独立按键驱动 —— 状态机轮询 + 软件消抖
 *
 * ## 硬件连接
 *   - PB0（OLED_Display_Switch_Key_Pin）→ 按键一脚
 *   - 按键另一脚 → GND
 *   - 内部上拉使能（MX_GPIO_Init 已配置）
 *
 * ## 工作原理
 *   按键未按下：上拉电阻将 PB0 拉至高电平 → 读到 1
 *   按键按下  ：PB0 被拉低至 GND           → 读到 0（低电平有效）
 *
 * ## 消抖策略
 *   采用非阻塞状态机，在 Key_Scan() 中每 10 ms 采样一次：
 *   - 按下消抖：连续 2 次（20 ms）检测到 0 → 确认为有效按下
 *   - 释放消抖：连续 2 次（20 ms）检测到 1 → 确认为有效释放
 *   该方案不占用 CPU 延时，适合在 FreeRTOS 任务中周期性调用。
 *
 * ## 使用示例
 *   @code
 *   // 在 KeyScanTask 中每 10 ms 调用
 *   Key_Scan();
 *   if (Key_GetShortPress()) {
 *       App_Display_Toggle();   // 切换 OLED 显示界面
 *   }
 *   @endcode
 ******************************************************************************
 */

#ifndef __BSP_KEY_H
#define __BSP_KEY_H

#ifdef __cplusplus
extern "C" {
#endif

/* 头文件 --------------------------------------------------------------------*/
#include "stdint.h"

/* 按键参数配置 --------------------------------------------------------------*/
#define KEY_SCAN_INTERVAL_MS    10U     /*!< 扫描间隔，单位 ms（与任务周期一致）*/
#define KEY_DEBOUNCE_COUNT      2U      /*!< 消抖次数：2 × 10 ms = 20 ms       */
#define KEY_LONG_PRESS_COUNT    300U    /*!< 长按阈值：300 × 10 ms = 3000 ms   */

/* 对外函数声明 --------------------------------------------------------------*/

/**
 * @brief  初始化按键驱动状态机。
 * @note   需在 MX_GPIO_Init() 之后调用一次，清空内部消抖缓存与事件标志。
 */
void Key_Init(void);

/**
 * @brief  按键扫描状态机，需在固定周期（建议 10 ms）任务中调用。
 * @note   本函数非阻塞，仅读取引脚电平并更新内部状态。
 *         检测到有效短按时会置位内部标志，可通过 Key_GetShortPress() 获取。
 */
void Key_Scan(void);

/**
 * @brief  获取短按事件并自动清零。
 * @retval 1 — 自上次调用后发生了一次有效短按
 * @retval 0 — 无新短按事件
 * @note   本函数为“读即清”语义，连续两次调用不会重复报告同一事件。
 *         若按键最终触发了长按，则不再产生短按事件（短按/长按互斥）。
 */
uint8_t Key_GetShortPress(void);

/**
 * @brief  获取长按事件并自动清零。
 * @retval 1 — 自上次调用后发生了一次有效长按（按住达到 3 s）
 * @retval 0 — 无新长按事件
 * @note   长按在按住过程中即触发（无需等待释放），且同一次按下仅触发一次。
 */
uint8_t Key_GetLongPress(void);

#ifdef __cplusplus
}
#endif

#endif /* __BSP_KEY_H */
