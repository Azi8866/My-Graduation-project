/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    bsp_esp8266.c
  * @brief   ESP8266 AT MQTT 业务层驱动实现。
  *
  *          状态机流程：
  *            IDLE -> RESET（ATE0 + AT 自检）
  *                 -> WIFI_CONNECTING（CWMODE=1 + CWJAP）
  *                 -> WIFI_GOT_IP
  *                 -> MQTT_CONFIG（MQTTUSERCFG）
  *                 -> MQTT_CONNECTING（MQTTCONN）
  *                 -> MQTT_CONNECTED
  *
  *          任何步骤失败会进入 ERROR 状态，等待 ESP_ERROR_RECOVER_MS 后从头开始。
  ******************************************************************************
  */
/* USER CODE END Header */

/* Includes ------------------------------------------------------------------*/
#include "bsp_esp8266.h"
#include "bsp_uart.h"
#include "cmsis_os.h"
#include "string.h"
#include "stdio.h"
#include "headfile.h"

/* Private variables ---------------------------------------------------------*/
/* CubeMX 在 freertos.c 中生成的接收队列句柄 */
extern osMessageQueueId_t espRxQueueHandle;

/* 当前状态 */
static esp_status_t s_status = ESP_STA_IDLE;

/* 进入当前状态的时间戳，用于错误恢复计时 */
static uint32_t s_stateEnterTick = 0u;

/* 调试计数器（调试用，可在调试器里查看） */
volatile uint32_t g_espSubRecvCount  = 0u;   /* 收到 +MQTTSUBRECV 的次数 */
volatile uint32_t g_espSubParseOk    = 0u;   /* 成功解析次数 */
volatile uint32_t g_espSubParseErr   = 0u;   /* 解析失败次数 */

/* 命令回传同步标志：解析并执行命令后，在 READY 状态把结果发回云端 */
static volatile uint8_t s_pubPumpFlag      = 0u;
static volatile uint8_t s_pubThresholdFlag = 0u;
static volatile uint8_t s_pubSensorFlag    = 0u;

/* 传感器数据全局变量（定义在 App/Src/app_fun.c） */
extern DHT11_Data dht11_data;
extern uint16_t   bh1750_lux;
extern uint8_t    ts_percent;
extern uint8_t    water_state;

/* Private function prototypes -----------------------------------------------*/
static int32_t ESP_ExecCmd(const char *cmd, const char *expect,
                           const char *altExpect, uint32_t timeoutMs);
static void    ESP_FlushRxQueue(void);
static void    ESP_ParseSubFrame(const uint8_t *pData, uint16_t len);
static void    ESP_PublishString(const char *topic, const char *payload);

/* Private functions ---------------------------------------------------------*/

/**
  * @brief  清空 ESP 接收队列中已有的旧帧。
  * @retval 无
  */
static void ESP_FlushRxQueue(void)
{
    esp_frame_t frame;
    while (osMessageQueueGet(espRxQueueHandle, &frame, NULL, 0u) == osOK)
    {
        /* 仅丢弃，不做任何处理 */
    }
}

/**
  * @brief  解析一条 MQTT 订阅消息帧。
  *         ESP8266 收到订阅数据时会上报：
  *           +MQTTSUBRECV:0,"TOPIC",LENGTH,DATA
  *         或
  *           +MQTTSUBRECV:0,"TOPIC",LENGTH,"DATA"
  *         本函数兼容带引号和不带引号的 DATA，根据 TOPIC 分发处理。
  * @param  pData  帧数据指针
  * @param  len    帧数据长度
  * @retval 无
  */
static void ESP_ParseSubFrame(const uint8_t *pData, uint16_t len)
{
    if ((pData == NULL) || (len == 0u))
    {
        return;
    }

    const char *prefix = "+MQTTSUBRECV:";
    char *pFrame = strstr((char *)pData, prefix);
    if (pFrame == NULL)
    {
        return;
    }

    g_espSubRecvCount++;

    /* 跳过前缀 */
    pFrame += strlen(prefix);

    /* 跳过可能存在的空白 */
    while ((*pFrame == ' ') || (*pFrame == '\t'))
    {
        pFrame++;
    }

    /* 解析 linkId */
    int linkId = 0;
    while ((*pFrame >= '0') && (*pFrame <= '9'))
    {
        linkId = linkId * 10 + (*pFrame - '0');
        pFrame++;
    }
    (void)linkId;

    if (*pFrame != ',')
    {
        g_espSubParseErr++;
        return;
    }
    pFrame++;

    while ((*pFrame == ' ') || (*pFrame == '\t'))
    {
        pFrame++;
    }

    /* 解析 topic（双引号之间） */
    if (*pFrame != '"')
    {
        g_espSubParseErr++;
        return;
    }
    pFrame++;

    char *topicStart = pFrame;
    char *topicEnd   = strchr(pFrame, '"');
    if (topicEnd == NULL)
    {
        g_espSubParseErr++;
        return;
    }

    char topic[64];
    size_t topicLen = (size_t)(topicEnd - topicStart);
    if (topicLen >= sizeof(topic))
    {
        topicLen = sizeof(topic) - 1u;
    }
    (void)memcpy(topic, topicStart, topicLen);
    topic[topicLen] = '\0';

    pFrame = topicEnd + 1;
    if (*pFrame != ',')
    {
        g_espSubParseErr++;
        return;
    }
    pFrame++;

    /* 跳过 dataLen */
    while ((*pFrame >= '0') && (*pFrame <= '9'))
    {
        pFrame++;
    }

    if (*pFrame != ',')
    {
        g_espSubParseErr++;
        return;
    }
    pFrame++;

    /* 解析 DATA：可能带引号，也可能不带引号 */
    char data[128];
    (void)memset(data, 0, sizeof(data));

    if (*pFrame == '"')
    {
        pFrame++;
        char *dataStart = pFrame;
        char *dataEnd   = strchr(pFrame, '"');
        if (dataEnd == NULL)
        {
            /* 没有闭合引号，取到行尾 */
            dataEnd = pFrame + strcspn(pFrame, "\r\n");
        }

        size_t dataLen2 = (size_t)(dataEnd - dataStart);
        if (dataLen2 >= sizeof(data))
        {
            dataLen2 = sizeof(data) - 1u;
        }
        (void)memcpy(data, dataStart, dataLen2);
        data[dataLen2] = '\0';
    }
    else
    {
        size_t rawLen = strcspn(pFrame, "\r\n");
        if (rawLen >= sizeof(data))
        {
            rawLen = sizeof(data) - 1u;
        }
        (void)memcpy(data, pFrame, rawLen);
        data[rawLen] = '\0';
    }

    /* 分发处理 */
    if (strcmp(topic, "esp8266/cmd/pump") == 0)
    {
        if (strcmp(data, "true") == 0)
        {
            Bump_On();
            s_pubPumpFlag = 1u;
        }
        else if (strcmp(data, "false") == 0)
        {
            Bump_Off();
            s_pubPumpFlag = 1u;
        }
        g_espSubParseOk++;
    }
    else if (strcmp(topic, "esp8266/cmd/threshold") == 0)
    {
        int soil  = 0;
        int light = 0;
        int temp  = 0;

        if (sscanf(data, "%d;%d;%d", &soil, &light, &temp) == 3)
        {
            TS_Threshold   = (uint8_t)soil;
            Lux_Threshold  = (uint16_t)light;
            Temp_Threshold = (uint8_t)temp;
            s_pubThresholdFlag = 1u;
            g_espSubParseOk++;
        }
        else
        {
            g_espSubParseErr++;
        }
    }
    else
    {
        g_espSubParseErr++;
    }
}

/**
  * @brief  向指定 MQTT 主题发布一条字符串。
  *         仅用于业务同步回传，发布失败不会触发状态机错误/重连。
  * @param  topic    主题名
  * @param  payload  载荷字符串
  * @retval 无
  */
static void ESP_PublishString(const char *topic, const char *payload)
{
    if ((topic == NULL) || (payload == NULL))
    {
        return;
    }

    char cmdBuf[256];
    (void)snprintf(cmdBuf, sizeof(cmdBuf),
                   "AT+MQTTPUB=0,\"%s\",\"%s\",0,0\r\n",
                   topic, payload);

    /* 同步回传允许失败，不影响主状态机 */
    (void)ESP_ExecCmd(cmdBuf, "OK", NULL, 3000u);
}

/**
  * @brief  执行一条 AT 命令，并等待期望响应。
  *         会在发送前清空接收队列，避免匹配到历史数据。
  * @param  cmd        完整 AT 命令字符串（已包含 \r\n）
  * @param  expect     期望在响应中出现的子串，如 "OK"
  * @param  altExpect  备用期望子串，如 "WIFI GOT IP"；不需要时传 NULL
  * @param  timeoutMs  等待响应的总超时时间（毫秒）
  * @retval 0 成功匹配 expect 或 altExpect，非 0 失败
  */
static int32_t ESP_ExecCmd(const char *cmd, const char *expect,
                           const char *altExpect, uint32_t timeoutMs)
{
    if ((cmd == NULL) || (expect == NULL))
    {
        return -1;
    }

    for (uint8_t retry = 0u; retry < ESP_CMD_RETRY; retry++)
    {
        /* 清空旧数据，避免匹配到历史帧 */
        ESP_FlushRxQueue();

        /* 发送命令 */
        if (BSP_UART1_SendString(cmd, 1000u) != 0)
        {
            osDelay(200u);
            continue;
        }

        /* 等待响应 */
        uint32_t startTick = osKernelGetTickCount();
        esp_frame_t frame;

        while ((osKernelGetTickCount() - startTick) < timeoutMs)
        {
            if (osMessageQueueGet(espRxQueueHandle, &frame, NULL, 100u) == osOK)
            {
                /* 给帧末尾加 \0，方便使用字符串函数。
                   注意：当前帧数据位于 DMA 缓冲区，下一次接收会覆盖它，
                   因此这里只做临时终止，不长期保存。 */
                if (frame.len < ESP_RX_BUF_SIZE)
                {
                    frame.pData[frame.len] = '\0';
                }
                else
                {
                    frame.pData[ESP_RX_BUF_SIZE - 1u] = '\0';
                }

                if (strstr((char *)frame.pData, expect) != NULL)
                {
                    return 0;
                }

                if ((altExpect != NULL) &&
                    (strstr((char *)frame.pData, altExpect) != NULL))
                {
                    return 0;
                }
            }
        }
    }

    return -3;
}

/* Exported functions --------------------------------------------------------*/

/**
  * @brief  初始化 ESP8266 状态机。
  * @retval 无
  */
void ESP8266_Init(void)
{
    s_status         = ESP_STA_IDLE;
    s_stateEnterTick = osKernelGetTickCount();
}

/**
  * @brief  获取 ESP8266 当前连接状态。
  * @retval 当前状态
  */
esp_status_t ESP8266_GetStatus(void)
{
    return s_status;
}

/**
  * @brief  请求在下次 READY 状态时把水泵当前状态回传到云端。
  *         供按键等其他模块调用，避免跨文件直接操作内部标志。
  * @retval 无
  */
void ESP8266_RequestPubPump(void)
{
    s_pubPumpFlag = 1u;
}

/**
  * @brief  请求在下次 READY 状态时把传感器数据上传到云端。
  * @retval 无
  */
void ESP8266_RequestPubSensor(void)
{
    s_pubSensorFlag = 1u;
}

/**
  * @brief  驱动 ESP8266 连接状态机。
  *         由 FreeRTOS 任务周期性调用，建议周期 100~200ms。
  * @retval 无
  */
void ESP8266_Process(void)
{
    uint32_t nowTick = osKernelGetTickCount();
    char     cmdBuf[256];
    int32_t  ret;

    switch (s_status)
    {
        case ESP_STA_IDLE:
        {
            /* 首次进入，直接跳到 RESET */
            s_status         = ESP_STA_RESET;
            s_stateEnterTick = nowTick;
            break;
        }

        case ESP_STA_RESET:
        {
            /* 先清除之前的连接状态：清除 MQTT 会话、断开 WiFi。
               返回值忽略：如果本来就没连接，命令可能返回 ERROR，
               但这不影响我们后续重新建立连接。 */
            (void)ESP_ExecCmd("AT+MQTTCLEAN=0\r\n", "OK", "ERROR", 3000u);
            (void)ESP_ExecCmd("AT+CWQAP\r\n", "OK", "ERROR", 3000u);

            /* 关闭回显并测试模块在线 */
            ret = ESP_ExecCmd("ATE0\r\n", "OK", NULL, 3000u);
            if (ret != 0)
            {
                ret = ESP_ExecCmd("AT\r\n", "OK", NULL, 3000u);
            }

            if (ret == 0)
            {
                s_status         = ESP_STA_WIFI_CONNECTING;
                s_stateEnterTick = nowTick;
            }
            else
            {
                s_status = ESP_STA_ERROR;
            }
            break;
        }

        case ESP_STA_WIFI_CONNECTING:
        {
            /* 设置为 STA 模式 */
            if (ESP_ExecCmd("AT+CWMODE=1\r\n", "OK", NULL, 3000u) != 0)
            {
                s_status = ESP_STA_ERROR;
                break;
            }

            /* 连接 WiFi */
            (void)snprintf(cmdBuf, sizeof(cmdBuf),
                           "AT+CWJAP=\"%s\",\"%s\"\r\n",
                           ESP_WIFI_SSID, ESP_WIFI_PASS);

            if (ESP_ExecCmd(cmdBuf, "OK", "WIFI GOT IP", 20000u) == 0)
            {
                s_status         = ESP_STA_WIFI_GOT_IP;
                s_stateEnterTick = nowTick;
            }
            else
            {
                s_status = ESP_STA_ERROR;
            }
            break;
        }

        case ESP_STA_WIFI_GOT_IP:
        {
            /* WiFi 已连接，直接进入 MQTT 配置 */
            s_status         = ESP_STA_MQTT_CONFIG;
            s_stateEnterTick = nowTick;
            break;
        }

        case ESP_STA_MQTT_CONFIG:
        {
            /* 配置 MQTT 用户参数。
               参数格式：AT+MQTTUSERCFG=0,1,"CLIENT_ID","USER","PASS",0,0,"" */
            (void)snprintf(cmdBuf, sizeof(cmdBuf),
                           "AT+MQTTUSERCFG=0,1,\"%s\",\"%s\",\"%s\",0,0,\"\"\r\n",
                           ESP_MQTT_CLIENT_ID,
                           ESP_MQTT_USERNAME,
                           ESP_MQTT_PASSWORD);

            if (ESP_ExecCmd(cmdBuf, "OK", NULL, 5000u) == 0)
            {
                s_status         = ESP_STA_MQTT_CONNECTING;
                s_stateEnterTick = nowTick;
            }
            else
            {
                s_status = ESP_STA_ERROR;
            }
            break;
        }

        case ESP_STA_MQTT_CONNECTING:
        {
            /* 连接 MQTT 服务器 */
            (void)snprintf(cmdBuf, sizeof(cmdBuf),
                           "AT+MQTTCONN=0,\"%s\",%d,%d\r\n",
                           ESP_MQTT_HOST,
                           (int)ESP_MQTT_PORT,
                           (int)ESP_MQTT_RECONNECT);

            if (ESP_ExecCmd(cmdBuf, "OK", NULL, 15000u) == 0)
            {
                s_status         = ESP_STA_MQTT_CONNECTED;
                s_stateEnterTick = nowTick;
            }
            else
            {
                s_status = ESP_STA_ERROR;
            }
            break;
        }

        case ESP_STA_MQTT_CONNECTED:
        {
            /* MQTT 连接成功，开始订阅主题 */
            s_status         = ESP_STA_MQTT_SUB1;
            s_stateEnterTick = nowTick;
            break;
        }

        case ESP_STA_MQTT_SUB1:
        {
            /* 订阅第一个命令主题 */
            if (ESP_ExecCmd("AT+MQTTSUB=0,\"esp8266/cmd/pump\",0\r\n", "OK", NULL, 5000u) == 0)
            {
                s_status         = ESP_STA_MQTT_SUB2;
                s_stateEnterTick = nowTick;
            }
            else
            {
                s_status = ESP_STA_ERROR;
            }
            break;
        }

        case ESP_STA_MQTT_SUB2:
        {
            /* 订阅第二个命令主题 */
            if (ESP_ExecCmd("AT+MQTTSUB=0,\"esp8266/cmd/threshold\",0\r\n", "OK", NULL, 5000u) == 0)
            {
                s_status         = ESP_STA_MQTT_PUB_THRESHOLD;
                s_stateEnterTick = nowTick;
            }
            else
            {
                s_status = ESP_STA_ERROR;
            }
            break;
        }

        case ESP_STA_MQTT_PUB_THRESHOLD:
        {
            /* 发布初始阈值到云端。
               格式：TS_Threshold;Lux_Threshold;Temp_Threshold */
            char payload[32];
            (void)snprintf(payload, sizeof(payload), "%d;%d;%d",
                           (int)TS_Threshold,
                           (int)Lux_Threshold,
                           (int)Temp_Threshold);

            (void)snprintf(cmdBuf, sizeof(cmdBuf),
                           "AT+MQTTPUB=0,\"esp8266/data/threshold\",\"%s\",0,0\r\n",
                           payload);

            if (ESP_ExecCmd(cmdBuf, "OK", NULL, 5000u) == 0)
            {
                s_status         = ESP_STA_MQTT_READY;
                s_stateEnterTick = nowTick;
            }
            else
            {
                s_status = ESP_STA_ERROR;
            }
            break;
        }

        case ESP_STA_MQTT_READY:
        {
            /* 订阅/发布完成，持续接收并解析订阅消息。
               使用非阻塞方式一次性取完队列中所有帧。 */
            esp_frame_t frame;
            while (osMessageQueueGet(espRxQueueHandle, &frame, NULL, 0u) == osOK)
            {
                if (frame.len < ESP_RX_BUF_SIZE)
                {
                    frame.pData[frame.len] = '\0';
                }
                else
                {
                    frame.pData[ESP_RX_BUF_SIZE - 1u] = '\0';
                }
                ESP_ParseSubFrame(frame.pData, frame.len);
            }

            /* 如果本周期有命令被成功执行，把最新状态回传到云端。
               发布失败只当作同步回传失败，不触发状态机重连。 */
            if (s_pubPumpFlag != 0u)
            {
                const char *pumpState = (BUMP_State == BUMP_ON) ? "true" : "false";
                ESP_PublishString("esp8266/sensor/pump", pumpState);
                s_pubPumpFlag = 0u;
            }

            if (s_pubThresholdFlag != 0u)
            {
                char payload[32];
                (void)snprintf(payload, sizeof(payload), "%d;%d;%d",
                               (int)TS_Threshold,
                               (int)Lux_Threshold,
                               (int)Temp_Threshold);
                ESP_PublishString("esp8266/data/threshold", payload);
                s_pubThresholdFlag = 0u;
            }

            /* 周期性上传传感器数据。
               发布失败只当作同步上传失败，不触发状态机重连。 */
            if (s_pubSensorFlag != 0u)
            {
                char payload[64];
                (void)snprintf(payload, sizeof(payload),
                               "%d;%d;%d;%d;%d",
                               (int)dht11_data.temperature,
                               (int)dht11_data.humidity,
                               (int)bh1750_lux,
                               (int)ts_percent,
                               (int)water_state);
                ESP_PublishString("esp8266/sensor/data", payload);
                s_pubSensorFlag = 0u;
            }

            break;
        }

        case ESP_STA_ERROR:
        {
            /* 出错后等待一段时间再从头开始 */
            if ((nowTick - s_stateEnterTick) >= ESP_ERROR_RECOVER_MS)
            {
                s_status         = ESP_STA_RESET;
                s_stateEnterTick = nowTick;
            }
            break;
        }

        default:
        {
            s_status = ESP_STA_ERROR;
            break;
        }
    }
}
