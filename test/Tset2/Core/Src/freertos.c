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
#include <stdio.h>
#include "mpu6050.h"

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

typedef struct
{
    uint32_t tick;
    int16_t  ax;
    int16_t  ay;
    int16_t  az;
    int16_t  temp;
    int16_t  gx;
    int16_t  gy;
    int16_t  gz;
} sensor_msg_t;

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
/* USER CODE BEGIN Variables */

static volatile uint32_t prod_count = 0;
static volatile uint32_t cons_count = 0;
static volatile uint32_t drop_count = 0;

static volatile uint32_t ctrl_count = 0;
static volatile uint32_t can_count = 0;
static volatile uint32_t sensor_count = 0;
static volatile uint32_t diag_count = 0;
static volatile uint32_t monitor_count = 0;
static volatile uint32_t sensor_drop  = 0;

static osMessageQueueId_t SensorQueueHandle;


/* USER CODE END Variables */
/* Definitions for defaultTask */
osThreadId_t defaultTaskHandle;
const osThreadAttr_t defaultTask_attributes = {
  .name = "defaultTask",
  .stack_size = 256 * 4,
  .priority = (osPriority_t) osPriorityLow,
};
/* Definitions for LedTask */
osThreadId_t LedTaskHandle;
const osThreadAttr_t LedTask_attributes = {
  .name = "LedTask",
  .stack_size = 128 * 4,
  .priority = (osPriority_t) osPriorityLow,
};
/* Definitions for UartTask */
osThreadId_t UartTaskHandle;
const osThreadAttr_t UartTask_attributes = {
  .name = "UartTask",
  .stack_size = 256 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};
/* Definitions for CtrlTask */
osThreadId_t CtrlTaskHandle;
const osThreadAttr_t CtrlTask_attributes = {
  .name = "CtrlTask",
  .stack_size = 256 * 4,
  .priority = (osPriority_t) osPriorityHigh,
};
/* Definitions for CanTask */
osThreadId_t CanTaskHandle;
const osThreadAttr_t CanTask_attributes = {
  .name = "CanTask",
  .stack_size = 256 * 4,
  .priority = (osPriority_t) osPriorityAboveNormal,
};
/* Definitions for SensorTask */
osThreadId_t SensorTaskHandle;
const osThreadAttr_t SensorTask_attributes = {
  .name = "SensorTask",
  .stack_size = 256 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};
/* Definitions for DiagTask */
osThreadId_t DiagTaskHandle;
const osThreadAttr_t DiagTask_attributes = {
  .name = "DiagTask",
  .stack_size = 256 * 4,
  .priority = (osPriority_t) osPriorityBelowNormal,
};
/* Definitions for MonitorTask */
osThreadId_t MonitorTaskHandle;
const osThreadAttr_t MonitorTask_attributes = {
  .name = "MonitorTask",
  .stack_size = 256 * 4,
  .priority = (osPriority_t) osPriorityLow,
};

/* Private function prototypes -----------------------------------------------*/
/* USER CODE BEGIN FunctionPrototypes */

/* USER CODE END FunctionPrototypes */

void StartDefaultTask(void *argument);
void StartLedTask(void *argument);
void StartUartTask(void *argument);
void StartCtrlTask(void *argument);
void StartCanTask(void *argument);
void StartSensorTask(void *argument);
void StartDiagTask(void *argument);
void StartMonitorTask(void *argument);

void MX_FREERTOS_Init(void); /* (MISRA C 2004 rule 8.1) */

/* Hook prototypes */
void vApplicationStackOverflowHook(TaskHandle_t xTask, signed char *pcTaskName);

/* USER CODE BEGIN 4 */
void vApplicationStackOverflowHook(TaskHandle_t xTask, signed char *pcTaskName)
{
    (void)xTask;
  (void)pcTaskName;

  /* 点亮红灯并停机，等待调试器 */
  HAL_GPIO_WritePin(Led_R_GPIO_Port, Led_R_Pin, GPIO_PIN_RESET);

  for (;;)
  {
  }
    
   /* Run time stack overflow checking is performed if
   configCHECK_FOR_STACK_OVERFLOW is defined to 1 or 2. This hook function is
   called if a stack overflow is detected. */
}
/* USER CODE END 4 */

/**
  * @brief  FreeRTOS initialization
  * @param  None
  * @retval None
  */
void MX_FREERTOS_Init(void) {
  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* USER CODE BEGIN RTOS_MUTEX */
  /* add mutexes, ... */
  /* USER CODE END RTOS_MUTEX */

  /* USER CODE BEGIN RTOS_SEMAPHORES */
  /* add semaphores, ... */
  /* USER CODE END RTOS_SEMAPHORES */

  /* USER CODE BEGIN RTOS_TIMERS */
  /* start timers, add new ones, ... */
  /* USER CODE END RTOS_TIMERS */

  /* USER CODE BEGIN RTOS_QUEUES */
  /* add queues, ... */
    SensorQueueHandle = osMessageQueueNew(10U, sizeof(sensor_msg_t), NULL);

    if (SensorQueueHandle == NULL)
    {
        printf("SensorQueue create fail\r\n");
    }
    
    
    
    
  /* USER CODE END RTOS_QUEUES */

  /* Create the thread(s) */
  /* creation of defaultTask */
  defaultTaskHandle = osThreadNew(StartDefaultTask, NULL, &defaultTask_attributes);

  /* creation of LedTask */
  LedTaskHandle = osThreadNew(StartLedTask, NULL, &LedTask_attributes);

  /* creation of UartTask */
  UartTaskHandle = osThreadNew(StartUartTask, NULL, &UartTask_attributes);

  /* creation of CtrlTask */
  CtrlTaskHandle = osThreadNew(StartCtrlTask, NULL, &CtrlTask_attributes);

  /* creation of CanTask */
  CanTaskHandle = osThreadNew(StartCanTask, NULL, &CanTask_attributes);

  /* creation of SensorTask */
  SensorTaskHandle = osThreadNew(StartSensorTask, NULL, &SensorTask_attributes);

  /* creation of DiagTask */
  DiagTaskHandle = osThreadNew(StartDiagTask, NULL, &DiagTask_attributes);

  /* creation of MonitorTask */
  MonitorTaskHandle = osThreadNew(StartMonitorTask, NULL, &MonitorTask_attributes);

  /* USER CODE BEGIN RTOS_THREADS */
  /* add threads, ... */
  /* USER CODE END RTOS_THREADS */

  /* USER CODE BEGIN RTOS_EVENTS */
  /* add events, ... */
  /* USER CODE END RTOS_EVENTS */

}

/* USER CODE BEGIN Header_StartDefaultTask */
/**
  * @brief  Function implementing the defaultTask thread.
  * @param  argument: Not used
  * @retval None
  */
/* USER CODE END Header_StartDefaultTask */
void StartDefaultTask(void *argument)
{
  /* USER CODE BEGIN StartDefaultTask */
  /* Infinite loop */
  (void)argument;

  for (;;)
  {
   

    osDelay(1000);
  }
  /* USER CODE END StartDefaultTask */
}

/* USER CODE BEGIN Header_StartLedTask */
/**
* @brief Function implementing the LedTask thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_StartLedTask */
void StartLedTask(void *argument)
{
  /* USER CODE BEGIN StartLedTask */
    (void)argument;
  /* Infinite loop */
  for(;;)
  {
      HAL_GPIO_TogglePin(Led_R_GPIO_Port, Led_R_Pin);
    osDelay(500);
      
      
    
  }
  /* USER CODE END StartLedTask */
}

/* USER CODE BEGIN Header_StartUartTask */
/**
* @brief Function implementing the UartTask thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_StartUartTask */
void StartUartTask(void *argument)
{
  /* USER CODE BEGIN StartUartTask */
    (void)argument;
  /* Infinite loop */
  for(;;)
  {
     /* printf("UART task tick=%lu\r\n",
           (unsigned long)HAL_GetTick());   */
    osDelay(500);
  }
  /* USER CODE END StartUartTask */
}

/* USER CODE BEGIN Header_StartCtrlTask */
/**
* @brief Function implementing the CtrlTask thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_StartCtrlTask */
void StartCtrlTask(void *argument)
{
  /* USER CODE BEGIN StartCtrlTask */
  /* Infinite loop */
  sensor_msg_t msg;

  (void)argument;

  for (;;)
  {
    if (osMessageQueueGet(SensorQueueHandle, &msg, NULL, osWaitForever) == osOK)
    {
      ctrl_count++;

      if ((ctrl_count % 10U) == 0U)
      {
        printf("S t=%lu a=%d,%d,%d g=%d,%d,%d temp=%d\r\n",
               (unsigned long)msg.tick,
               msg.ax, msg.ay, msg.az,
               msg.gx, msg.gy, msg.gz,
               msg.temp);
      }
    }
  }
  /* USER CODE END StartCtrlTask */
}

/* USER CODE BEGIN Header_StartCanTask */
/**
* @brief Function implementing the CanTask thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_StartCanTask */
void StartCanTask(void *argument)
{
  /* USER CODE BEGIN StartCanTask */
  /* Infinite loop */
  (void)argument;

  for (;;)
  {
    can_count++;
    osDelay(1000);
  }
  /* USER CODE END StartCanTask */
}

/* USER CODE BEGIN Header_StartSensorTask */
/**
* @brief Function implementing the SensorTask thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_StartSensorTask */
void StartSensorTask(void *argument)
{
  /* USER CODE BEGIN StartSensorTask */
  /* Infinite loop */
  sensor_msg_t msg;
  mpu6050_raw_t raw;
  uint32_t next;
  uint32_t oldest;
  uint8_t  prio;

  (void)argument;

  (void)mpu6050_read_raw(&raw);

  next = osKernelGetTickCount();

  for (;;)
  {
    if (mpu6050_read_raw(&raw) == HAL_OK)
    {
      msg.tick = osKernelGetTickCount();
      msg.ax   = raw.ax;
      msg.ay   = raw.ay;
      msg.az   = raw.az;
      msg.temp = raw.temp;
      msg.gx   = raw.gx;
      msg.gy   = raw.gy;
      msg.gz   = raw.gz;

      if (osMessageQueuePut(SensorQueueHandle, &msg, 0U, 0U) != osOK)
      {
        if (osMessageQueueGet(SensorQueueHandle, &oldest, &prio, 0U) == osOK)
        {
          sensor_drop++;
        }

        (void)osMessageQueuePut(SensorQueueHandle, &msg, 0U, 0U);
      }

      sensor_count++;
    }

    next += 10U;
    osDelayUntil(next);
  }
  /* USER CODE END StartSensorTask */
}

/* USER CODE BEGIN Header_StartDiagTask */
/**
* @brief Function implementing the DiagTask thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_StartDiagTask */
void StartDiagTask(void *argument)
{
  /* USER CODE BEGIN StartDiagTask */
  /* Infinite loop */
  (void)argument;

  for (;;)
  {
    diag_count++;
    osDelay(1000);
  }
  /* USER CODE END StartDiagTask */
}

/* USER CODE BEGIN Header_StartMonitorTask */
/**
* @brief Function implementing the MonitorTask thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_StartMonitorTask */
void StartMonitorTask(void *argument)
{
  /* USER CODE BEGIN StartMonitorTask */
  /* Infinite loop */
   (void)argument;

  for (;;)
  {
    monitor_count++;

    printf("COUNT Ctrl=%lu Can=%lu Sensor=%lu Diag=%lu Mon=%lu\r\n",
           (unsigned long)ctrl_count,
           (unsigned long)can_count,
           (unsigned long)sensor_count,
           (unsigned long)diag_count,
           (unsigned long)monitor_count);

    printf("STACK Ctrl=%lu Can=%lu Sensor=%lu Diag=%lu Mon=%lu\r\n",
           (unsigned long)osThreadGetStackSpace(CtrlTaskHandle),
           (unsigned long)osThreadGetStackSpace(CanTaskHandle),
           (unsigned long)osThreadGetStackSpace(SensorTaskHandle),
           (unsigned long)osThreadGetStackSpace(DiagTaskHandle),
           (unsigned long)osThreadGetStackSpace(MonitorTaskHandle));
           
    printf("SENSOR q=%lu drop=%lu\r\n",
       (unsigned long)osMessageQueueGetCount(SensorQueueHandle),
       (unsigned long)sensor_drop);

    osDelay(1000);
  }
  /* USER CODE END StartMonitorTask */
}

/* Private application code --------------------------------------------------*/
/* USER CODE BEGIN Application */

/* USER CODE END Application */

