/**
 ******************************************************************************
 * @file    bsp_bh1750.h
 * @brief   BH1750 环境光传感器驱动（I2C 接口）
 * @note    对外接口：
 *           - BH1750_Init()     — 初始化传感器（上电后调用一次）
 *           - BH1750_Read()     — 阻塞读取光照强度，返回状态码
 *
 * ## 硬件连接
 *   - SCL → PB10（I2C2_SCL）
 *   - SDA → PB11（I2C2_SDA）
 *   - ADDR 引脚接 GND → 7 位地址 0x23
 *   - ADDR 引脚接 VCC → 7 位地址 0x5C
 *   - 默认使用地址 0x23（ADDR = 0），可通过 BH1750_ADDR 宏修改。
 *
 * ## 测量模式说明
 *   - 本驱动使用"连续高分辨率模式"（Continuously H-Resolution Mode），
 *     分辨率为 1 lx，测量时间约 120 ms。
 *   - 连续模式下，每次 BH1750_Read() 直接读取最近一次转换结果。
 *
 * ## 使用示例
 *   @code
 *   #include "bsp_bh1750.h"
 *
 *   int main(void) {
 *       HAL_Init();
 *       SystemClock_Config();
 *       MX_I2C2_Init();
 *       BH1750_Init();
 *
 *       uint16_t lux;
 *       if (BH1750_Read(&lux) == BH1750_OK) {
 *           printf("光照强度: %d lx\n", lux);
 *       }
 *   }
 *   @endcode
 ******************************************************************************
 */

#ifndef __BSP_BH1750_H
#define __BSP_BH1750_H

#ifdef __cplusplus
extern "C" {
#endif

/* 头文件 --------------------------------------------------------------------*/
#include "stdint.h"

/* 对外常量 ------------------------------------------------------------------*/

/**
 * @name    BH1750_Status
 * @brief   BH1750_Read() 返回值定义
 */
#define BH1750_OK          0x00U   /*!< 读取成功，数据有效                */
#define BH1750_ERR_I2C     0x01U   /*!< I2C 通信错误（NACK / 总线故障）   */
#define BH1750_ERR_PARAM   0x02U   /*!< 参数无效（NULL 指针）             */

/**
 * @brief  BH1750 7 位 I2C 地址（ADDR 引脚接 GND 时为 0x23，接 VCC 时为 0x5C）
 */
#define BH1750_ADDR        0x23U

/**
 * @name    BH1750 指令码
 * @brief  BH1750 内部寄存器指令定义
 * @{
 */
#define BH1750_CMD_POWER_OFF   0x00U   /*!< 断电指令                        */
#define BH1750_CMD_POWER_ON    0x01U   /*!< 上电指令                        */
#define BH1750_CMD_RESET       0x07U   /*!< 复位数据寄存器（不清除测量模式）  */
#define BH1750_CMD_CONT_HRES   0x10U   /*!< 连续高分辨率模式（1 lx，120 ms）  */
/** @} */

/* 对外类型 ------------------------------------------------------------------*/

/* 对外函数声明 --------------------------------------------------------------*/

/**
 * @brief  初始化 BH1750 传感器。
 * @note   在 MX_I2C2_Init() 之后调用一次。
 *         本函数依次发送：上电 → 复位 → 连续高分辨率模式 指令。
 */
void BH1750_Init(void);

/**
 * @brief  从 BH1750 阻塞读取光照强度。
 * @param  lux : [出] 光照强度，单位 lx
 * @retval BH1750_OK           读取成功
 * @retval BH1750_ERR_I2C      I2C 通信失败
 * @retval BH1750_ERR_PARAM    参数无效（lux 为 NULL）
 * @note   连续模式下直接读取最近一次转换结果，不触发新测量。
 *         首次调用前需确保初始化后 ≥ 180 ms 以完成第一次测量。
 */
uint8_t BH1750_Read(uint16_t *lux);

#ifdef __cplusplus
}
#endif

#endif /* __BSP_BH1750_H */
