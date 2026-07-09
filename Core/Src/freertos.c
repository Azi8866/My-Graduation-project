/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * File Name          : freertos.c
  * Description        : Code for freertos applications
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */

/* Includes ------------------------------------------------------------------*/
#include "FreeRTOS.h"
#include "task.h"
#include "main.h"
#include "cmsis_os.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "headfile.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
/* USER CODE BEGIN Variables */

/* USER CODE END Variables */
/* Definitions for OLEDShowTask */
osThreadId_t OLEDShowTaskHandle;
const osThreadAttr_t OLEDShowTask_attributes = {
  .name = "OLEDShowTask",
  .stack_size = 128 * 4,
  .priority = (osPriority_t) osPriorityLow,
};
/* Definitions for DataCollectTask */
osThreadId_t DataCollectTaskHandle;
const osThreadAttr_t DataCollectTask_attributes = {
  .name = "DataCollectTask",
  .stack_size = 128 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};
/* Definitions for KeyScanTask */
osThreadId_t KeyScanTaskHandle;
const osThreadAttr_t KeyScanTask_attributes = {
  .name = "KeyScanTask",
  .stack_size = 128 * 4,
  .priority = (osPriority_t) osPriorityAboveNormal,
};
/* Definitions for EspProcessTask */
osThreadId_t EspProcessTaskHandle;
const osThreadAttr_t EspProcessTask_attributes = {
  .name = "EspProcessTask",
  .stack_size = 512 * 4,
  .priority = (osPriority_t) osPriorityHigh,
};
/* Definitions for EspPubTask */
osThreadId_t EspPubTaskHandle;
const osThreadAttr_t EspPubTask_attributes = {
  .name = "EspPubTask",
  .stack_size = 128 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};
/* Definitions for AutoWaterTask */
osThreadId_t AutoWaterTaskHandle;
const osThreadAttr_t AutoWaterTask_attributes = {
  .name = "AutoWaterTask",
  .stack_size = 128 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};
/* Definitions for espRxQueue */
osMessageQueueId_t espRxQueueHandle;
const osMessageQueueAttr_t espRxQueue_attributes = {
  .name = "espRxQueue"
};
/* Definitions for AutoWaterTimer */
osTimerId_t AutoWaterTimerHandle;
const osTimerAttr_t AutoWaterTimer_attributes = {
  .name = "AutoWaterTimer"
};
/* Definitions for espTxMutex */
osMutexId_t espTxMutexHandle;
const osMutexAttr_t espTxMutex_attributes = {
  .name = "espTxMutex"
};
/* Definitions for espTxDoneSem */
osSemaphoreId_t espTxDoneSemHandle;
const osSemaphoreAttr_t espTxDoneSem_attributes = {
  .name = "espTxDoneSem"
};

/* Private function prototypes -----------------------------------------------*/
/* USER CODE BEGIN FunctionPrototypes */

/* USER CODE END FunctionPrototypes */

void OLED_Show_Task(void *argument);
void Data_Collect_Task(void *argument);
void Key_Scan_Task(void *argument);
void Esp_Process_Task(void *argument);
void Esp_Pub_Task(void *argument);
void Auto_Water_Task(void *argument);
void AutoWaterCallback(void *argument);

void MX_FREERTOS_Init(void); /* (MISRA C 2004 rule 8.1) */

/**
  * @brief  FreeRTOS initialization
  * @param  None
  * @retval None
  */
void MX_FREERTOS_Init(void) {
  /* USER CODE BEGIN Init */

  /* USER CODE END Init */
  /* Create the mutex(es) */
  /* creation of espTxMutex */
  espTxMutexHandle = osMutexNew(&espTxMutex_attributes);

  /* USER CODE BEGIN RTOS_MUTEX */
  /* add mutexes, ... */
  /* USER CODE END RTOS_MUTEX */

  /* Create the semaphores(s) */
  /* creation of espTxDoneSem */
  espTxDoneSemHandle = osSemaphoreNew(1, 0, &espTxDoneSem_attributes);

  /* USER CODE BEGIN RTOS_SEMAPHORES */
  /* add semaphores, ... */
  /* USER CODE END RTOS_SEMAPHORES */

  /* Create the timer(s) */
  /* creation of AutoWaterTimer */
  AutoWaterTimerHandle = osTimerNew(AutoWaterCallback, osTimerOnce, NULL, &AutoWaterTimer_attributes);

  /* USER CODE BEGIN RTOS_TIMERS */
  /* start timers, add new ones, ... */
  /* USER CODE END RTOS_TIMERS */

  /* Create the queue(s) */
  /* creation of espRxQueue */
  espRxQueueHandle = osMessageQueueNew (16, sizeof(esp_frame_t), &espRxQueue_attributes);

  /* USER CODE BEGIN RTOS_QUEUES */
  /* add queues, ... */
  /* USER CODE END RTOS_QUEUES */

  /* Create the thread(s) */
  /* creation of OLEDShowTask */
  OLEDShowTaskHandle = osThreadNew(OLED_Show_Task, NULL, &OLEDShowTask_attributes);

  /* creation of DataCollectTask */
  DataCollectTaskHandle = osThreadNew(Data_Collect_Task, NULL, &DataCollectTask_attributes);

  /* creation of KeyScanTask */
  KeyScanTaskHandle = osThreadNew(Key_Scan_Task, NULL, &KeyScanTask_attributes);

  /* creation of EspProcessTask */
  EspProcessTaskHandle = osThreadNew(Esp_Process_Task, NULL, &EspProcessTask_attributes);

  /* creation of EspPubTask */
  EspPubTaskHandle = osThreadNew(Esp_Pub_Task, NULL, &EspPubTask_attributes);

  /* creation of AutoWaterTask */
  AutoWaterTaskHandle = osThreadNew(Auto_Water_Task, NULL, &AutoWaterTask_attributes);

  /* USER CODE BEGIN RTOS_THREADS */
  /* add threads, ... */
  /* USER CODE END RTOS_THREADS */

  /* USER CODE BEGIN RTOS_EVENTS */
  /* USER CODE END RTOS_EVENTS */

}

/* USER CODE BEGIN Header_OLED_Show_Task */
/**
  * @brief  Function implementing the OLEDShowTask thread.
  * @param  argument: Not used
  * @retval None
  */
/* USER CODE END Header_OLED_Show_Task */
void OLED_Show_Task(void *argument)
{
  /* USER CODE BEGIN OLED_Show_Task */
  (void)argument;
  /* Infinite loop */
  uint32_t prevWake = osKernelGetTickCount();
  for(;;)
  {
    App_Display_Fun();
    prevWake += 500;
    osDelayUntil(prevWake);
  }
  /* USER CODE END OLED_Show_Task */
}

/* USER CODE BEGIN Header_Data_Collect_Task */
/**
* @brief Function implementing the DataCollectTask thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_Data_Collect_Task */
void Data_Collect_Task(void *argument)
{
  /* USER CODE BEGIN Data_Collect_Task */
  (void)argument;
  /* Infinite loop */
  uint32_t prevWake = osKernelGetTickCount();
  for(;;)
  {
    App_Collection_Task_Fun();
    prevWake += 2000;
    osDelayUntil(prevWake);
  }
  /* USER CODE END Data_Collect_Task */
}

/* USER CODE BEGIN Header_Key_Scan_Task */
/**
* @brief Function implementing the KeyScanTask thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_Key_Scan_Task */
void Key_Scan_Task(void *argument)
{
  /* USER CODE BEGIN Key_Scan_Task */
  (void)argument;
  uint32_t prevWake = osKernelGetTickCount();
  for(;;)
  {
    App_Key_Scan_Fun();
    prevWake += KEY_SCAN_INTERVAL_MS;
    osDelayUntil(prevWake);
  }
  /* USER CODE END Key_Scan_Task */
}

/* USER CODE BEGIN Header_Esp_Process_Task */
/**
* @brief Function implementing the EspProcessTask thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_Esp_Process_Task */
void Esp_Process_Task(void *argument)
{
  /* USER CODE BEGIN Esp_Process_Task */
  (void)argument;
  uint32_t prevWake = osKernelGetTickCount();
  for(;;)
  {
    ESP8266_Process();
    prevWake += 200;
    osDelayUntil(prevWake);
  }
  /* USER CODE END Esp_Process_Task */
}

/* USER CODE BEGIN Header_Esp_Pub_Task */
/**
* @brief Function implementing the EspPubTask thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_Esp_Pub_Task */
void Esp_Pub_Task(void *argument)
{
  /* USER CODE BEGIN Esp_Pub_Task */
  (void)argument;
  uint32_t prevWake = osKernelGetTickCount();
  for(;;)
  {
    ESP8266_RequestPubSensor();
    prevWake += ESP_SENSOR_PUB_MS;
    osDelayUntil(prevWake);
  }
  /* USER CODE END Esp_Pub_Task */
}

/* USER CODE BEGIN Header_Auto_Water_Task */
/**
* @brief Function implementing the AutoWaterTask thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_Auto_Water_Task */
void Auto_Water_Task(void *argument)
{
  /* USER CODE BEGIN Auto_Water_Task */
  (void)argument;
  /* Infinite loop */
  uint32_t prevWake = osKernelGetTickCount();
  for(;;)
  {
    App_Auto_Water_Fun();
    prevWake += 1000;
    osDelayUntil(prevWake);
  }
  /* USER CODE END Auto_Water_Task */
}

/* AutoWaterCallback function */
__weak void AutoWaterCallback(void *argument)
{
  /* USER CODE BEGIN AutoWaterCallback */
  (void)argument;
  /* USER CODE END AutoWaterCallback */
}

/* Private application code --------------------------------------------------*/
/* USER CODE BEGIN Application */

/* USER CODE END Application */

