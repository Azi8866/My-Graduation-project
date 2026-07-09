/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    bsp_esp8266.h
  * @brief   ESP8266 AT MQTT 业务层驱动。
  *          - 连接指定 WiFi
  *          - 连接 MQTT 服务器（broker.emqx.io）
  *          - 提供状态查询接口
  *
  *          由 FreeRTOS 任务 Esp_Process_Task 周期性调用 ESP8266_Process() 驱动状态机。
  ******************************************************************************
  */
/* USER CODE END Header */

#ifndef __BSP_ESP8266_H
#define __BSP_ESP8266_H

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include <stdint.h>

/* Exported defines ----------------------------------------------------------*/
/* WiFi 参数 */
#define ESP_WIFI_SSID       "HUAzi"
#define ESP_WIFI_PASS       "huaziniubi"

/* MQTT 参数 */
#define ESP_MQTT_CLIENT_ID  "Watering_System"
#define ESP_MQTT_USERNAME   "Huazai"
#define ESP_MQTT_PASSWORD   ""
#define ESP_MQTT_HOST       "broker.emqx.io"
#define ESP_MQTT_PORT       1883
#define ESP_MQTT_RECONNECT  1

/* 命令执行参数 */
#define ESP_CMD_RETRY       3u      /* 单条命令失败重试次数 */
#define ESP_ERROR_RECOVER_MS 5000u  /* 状态机进入错误后，多少毫秒后重启 */
#define ESP_SENSOR_PUB_MS   5000u   /* 传感器数据默认上传周期 */

/* Exported types ------------------------------------------------------------*/
/**
  * @brief  ESP8266 连接状态机。
  */
typedef enum
{
    ESP_STA_IDLE = 0,           /* 初始状态 */
    ESP_STA_RESET,              /* 关闭回显并测试 AT */
    ESP_STA_WIFI_CONNECTING,    /* 设置 STA 模式并连接 WiFi */
    ESP_STA_WIFI_GOT_IP,        /* WiFi 已连接并获取 IP */
    ESP_STA_MQTT_CONFIG,        /* 配置 MQTT 用户参数 */
    ESP_STA_MQTT_CONNECTING,    /* 连接 MQTT 服务器 */
    ESP_STA_MQTT_CONNECTED,     /* MQTT 连接成功 */
    ESP_STA_MQTT_SUB1,          /* 订阅第一个主题 */
    ESP_STA_MQTT_SUB2,          /* 订阅第二个主题 */
    ESP_STA_MQTT_PUB_THRESHOLD, /* 发布初始阈值 */
    ESP_STA_MQTT_READY,         /* 订阅/发布完成，业务就绪 */
    ESP_STA_ERROR               /* 出错，等待恢复 */
} esp_status_t;

/* Exported functions prototypes ---------------------------------------------*/
void         ESP8266_Init(void);
void         ESP8266_Process(void);
esp_status_t ESP8266_GetStatus(void);
void         ESP8266_RequestPubPump(void);
void         ESP8266_RequestPubSensor(void);

#ifdef __cplusplus
}
#endif

#endif /* __BSP_ESP8266_H */
