# My Graduation Project

基于 STM32F103C8T6 + FreeRTOS 的物联网环境监测与自动浇灌系统。

## 硬件平台

- MCU: STM32F103C8T6
- 开发环境: STM32CubeMX + CMake + GCC
- RTOS: FreeRTOS (CMSIS-RTOS v2)

## 主要外设与模块

| 模块 | 功能 |
|------|------|
| ADC1 | 土壤湿度/模拟传感器采集 |
| I2C2 | OLED 显示屏 |
| USART1 + DMA | 串口通信，ESP8266 Wi-Fi 模块 |
| DHT11 | 温湿度采集 |
| BH1750 | 光照强度采集 |
| 触摸/按键 | 人机交互 |
| 水泵 | 自动浇灌控制 |

## 软件架构

- `Core/` — STM32CubeMX 生成的 HAL 框架代码
- `App/` — 应用层业务逻辑
- `BSP/` — 板级支持包（传感器、显示、通信等驱动）
- `Drivers/` — STM32 HAL 与 CMSIS 驱动
- `Middlewares/` — FreeRTOS 中间件
- `cmake/` — CMake 构建配置

## 构建

项目使用 CMake 进行管理，支持 STM32CubeMX 生成的构建配置。使用 STM32CubeMX 或 CMake 工具链即可编译。

```bash
cmake --preset default
cmake --build build/Debug
```

## 许可证

本项目按原样提供，仅供学习参考。
