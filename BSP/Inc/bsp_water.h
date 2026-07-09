/**
 ******************************************************************************
 * @file    bsp_water.h
 * @brief   非接触式水位/液位检测传感器驱动（电感感应，GPIO 数字输入接口）
 * @note    对外接口：
 *          - WATER_Init()           — 初始化 GPIO 并读取初始状态
 *          - WATER_Read()           — 读取当前水位状态（带消抖）
 *          - WATER_IsWaterDetected()- 快速返回是否检测到水（无消抖）
 *
 * ## 硬件连接
 *   - DO（数字输出）引脚 → PC15（WATER_DETECT_Pin，参见 main.h）
 *   - VCC → 3.3V / 5V
 *   - GND → GND
 *
 * ## 工作原理
 *   传感器基于**电感/电容感应**原理，通过高频电磁场穿透非金属容器壁
 *   来检测内部液位变化：
 *   - 传感器紧贴容器外壁安装（感应距离约 3–4.5 mm）
 *   - 容器内有液体时，介质的介电常数变化 → 电磁场被吸收/扰动
 *     → 内部检测电路触发 → DO 输出低电平（LED 亮）
 *   - 容器内无液体时，电磁场保持基准值 → DO 输出高电平（上拉）
 *   因此：DO = 0 表示检测到液体，DO = 1 表示无液体。
 *
 *   ⚠ 金属容器不可用 —— 金属会屏蔽电磁场，传感器无法穿透。
 *
 *   ## 优势
 *   - 非接触式安装，无需在容器上开孔，不接触液体
 *   - 无电化学腐蚀风险，适合长期连续监测
 *   - 灵敏度可通过板载电位器调节，适配不同壁厚与液种
 *
 * ## 消抖机制
 *   WATER_Read() 对输入引脚进行多次采样（默认 5 次，间隔 1 ms），
 *   只有当所有采样结果一致时才返回该状态，否则保持上一次有效值。
 *   这能有效抑制液面波动、电磁干扰等瞬时抖动。
 *
 * ## 使用示例
 *   @code
 *   #include "bsp_water.h"
 *
 *   int main(void) {
 *       HAL_Init();
 *       SystemClock_Config();
 *       MX_GPIO_Init();
 *       WATER_Init();
 *
 *       uint8_t state;
 *       if (WATER_Read(&state) == WATER_OK) {
 *           if (state == WATER_DETECTED) {
 *               printf("检测到液体\n");
 *           } else {
 *               printf("当前无液体\n");
 *           }
 *       }
 *
 *       // 快速查询版本
 *       if (WATER_IsWaterDetected()) {
 *           // 执行加水 / 报警 ...
 *       }
 *   }
 *   @endcode
 ******************************************************************************
 */

#ifndef __BSP_WATER_H
#define __BSP_WATER_H

#ifdef __cplusplus
extern "C" {
#endif

/* 头文件 --------------------------------------------------------------------*/
#include "stdint.h"

/* 对外常量 ------------------------------------------------------------------*/

/**
 * @name    WATER_Status
 * @brief   WATER_Read() 返回值定义
 */
#define WATER_OK          0x00U   /*!< 读取成功，数据有效                */
#define WATER_ERR_PARAM   0x01U   /*!< 参数无效（NULL 指针）             */

/**
 * @name    WATER 检测状态
 * @brief  WATER_Read() / WATER_IsWaterDetected() 返回的水位状态
 * @{
 */
#define WATER_DRY         0x00U   /*!< 无液体                          */
#define WATER_DETECTED    0x01U   /*!< 检测到液体                      */
/** @} */

/**
 * @name    WATER 消抖参数
 * @{
 */
#define WATER_DEBOUNCE_COUNT    5U      /*!< 消抖采样次数                      */
#define WATER_DEBOUNCE_INTERVAL 1U      /*!< 采样间隔（毫秒）                  */
/** @} */

/* 对外类型 ------------------------------------------------------------------*/

/* 对外函数声明 --------------------------------------------------------------*/

/**
 * @brief  初始化水位检测传感器。
 * @note   必须在 MX_GPIO_Init() 之后调用一次。
 *         本函数将 PC15（WATER_DETECT_Pin）配置为带上拉的输入模式，
 *         并读取初始水位状态写入内部缓存。
 */
void WATER_Init(void);

/**
 * @brief  读取水位状态（带消抖滤波）。
 * @param  state : [出] 水位状态
 *               - WATER_DETECTED（0x01）— 检测到液体
 *               - WATER_DRY      （0x00）— 无液体
 * @retval WATER_OK           读取成功
 * @retval WATER_ERR_PARAM    参数无效（state 为 NULL）
 * @note   本函数对输入引脚连续采样 WATER_DEBOUNCE_COUNT 次（默认 5 次），
 *         间隔 WATER_DEBOUNCE_INTERVAL 毫秒。
 *         - 若所有采样一致 → 更新内部状态并返回该值
 *         - 若采样不一致 → 返回上一次有效状态（过滤瞬时抖动）
 *
 *         阻塞时间约 WATER_DEBOUNCE_COUNT × WATER_DEBOUNCE_INTERVAL ms。
 */
uint8_t WATER_Read(uint8_t *state);

/**
 * @brief  快速查询是否检测到液体（无消抖，直接读引脚）。
 * @retval 1 — 检测到液体
 * @retval 0 — 无液体
 * @note   本函数直接读取 PC15 输入引脚，不经过消抖滤波。
 *         适合在中断或实时性要求高的场景下快速判断，
 *         或作为轮询循环中的轻量级预检。
 *         逻辑：DO 低电平 → 有液体 → 返回 1；DO 高电平 → 无液体 → 返回 0。
 */
uint8_t WATER_IsWaterDetected(void);

#ifdef __cplusplus
}
#endif

#endif /* __BSP_WATER_H */
