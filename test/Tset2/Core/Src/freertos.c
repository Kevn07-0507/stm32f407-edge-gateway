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
#include "w6_d3.h"
#include "protocol.h"
#include "w6_can.h"
#include "tim.h"
#include "at24c02.h"
#include <string.h>
#include "app_boot_confirm.h"
#include "app_watchdog.h"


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
#define UART_PREVIEW_PERIOD_MS  500U
#define MONITOR_TICK_FLAG  (1U << 0)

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

extern volatile uint32_t g_report_period_ms;

static sensor_msg_t s_latest_sample;
static uint8_t s_latest_valid = 0U;
static osMutexId_t s_snap_mutex;
extern volatile uint32_t pwm_freq;

static osMutexId_t s_i2c_mutex;
extern volatile uint32_t g_i2c_errors;

static osTimerId_t s_monitor_timer;

extern volatile uint32_t g_device_id;

static volatile uint8_t s_can_ready = 0U;
static volatile uint8_t s_uart_ready = 0U;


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

static void monitor_timer_cb(void *argument)
{
    (void)argument;

    if (MonitorTaskHandle != NULL)
    {
        (void)osThreadFlagsSet(MonitorTaskHandle, MONITOR_TICK_FLAG);
    }
}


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
    s_snap_mutex = osMutexNew(NULL);

  if (s_snap_mutex == NULL)
  {
    printf("SNAP mutex create failed\r\n");
  }
  
    s_i2c_mutex = osMutexNew(NULL);

  if (s_i2c_mutex == NULL)
  {
    printf("I2C mutex create failed\r\n");
  }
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
  s_monitor_timer = osTimerNew(monitor_timer_cb, osTimerPeriodic, NULL, NULL);

  if (s_monitor_timer != NULL)
  {
    (void)osTimerStart(s_monitor_timer, 1000U);
  }
  else
  {
    printf("MON timer create failed\r\n");
  }
  
  /* USER CODE END RTOS_THREADS */

  /* USER CODE BEGIN RTOS_EVENTS */
  #if W6_D3_DEMO_ENABLE
  W6_D3_Init();
  #endif
  
  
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
    if (AppUartRx_Start() != HAL_OK)
    {
        printf("UART RX: start failed\r\n");
        osThreadExit();
    }
        protocol_init();
    printf("UART RX: ready\r\n");
    
        s_uart_ready = 1U;
  /* Infinite loop */
  for(;;)
  {
      uint8_t byte, first = 0U;
        unsigned int count = 0U;
        uint32_t flags = osThreadFlagsWait(UART_RX_DATA_FLAG,
                                          osFlagsWaitAny, osWaitForever);
        if ((flags & osFlagsError) != 0U)
        {
            printf("UART RX: wait error=0x%08lX\r\n", (unsigned long)flags);
            osDelay(100U);
            continue;
        }
        while (AppUartRx_ReadByte(&byte) == 0)
        {
             protocol_feed(byte);

            if (count == 0U) first = byte;
            count++;
        }
        if (count != 0U)
        {
            printf("UART RX: drained=%u, first=0x%02X, good=%lu, crc=%lu\r\n",
                   (unsigned int)count,
                   (unsigned int)first,
                   (unsigned long)protocol_good_frames(),
                   (unsigned long)protocol_crc_errors());
        }
     /* printf("UART task tick=%lu\r\n",
           (unsigned long)HAL_GetTick());   */
    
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
      uint32_t period = g_report_period_ms;
        
        if (s_snap_mutex != NULL)
      {
        (void)osMutexAcquire(s_snap_mutex, osWaitForever);
        s_latest_sample = msg;
        s_latest_valid = 1U;
        (void)osMutexRelease(s_snap_mutex);
      }


      ctrl_count++;

      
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
     
  uint16_t tx_seq = 0U;
    uint32_t next_tick;
    uint32_t last_tx = osKernelGetTickCount();
  (void)argument;
    
   if (W6_CanInit() != HAL_OK)
  {
    printf("CAN init FAIL\r\n");
    for (;;)
    {
      osDelay(1000);
    }
  }

  printf("CAN init OK, 500k normal\r\n");
  
      s_can_ready = 1U;
  next_tick = osKernelGetTickCount();
  last_tx = next_tick;
  

  for (;;)
  {
    uint32_t now = osKernelGetTickCount();
    uint32_t period ;
      next_tick += 10U;
      if ((int32_t)(next_tick - now) > 0)
    {
      osDelayUntil(next_tick);
    }
    else
    {
      next_tick = now;
    }

    now = osKernelGetTickCount();
    period = g_report_period_ms;

    if ((uint32_t)(now - last_tx) >= period)
    {
      
      sensor_msg_t snap = {0};
      uint8_t valid = 0U;
      uint8_t data[8];
      uint16_t pot_raw = 0U;
      uint16_t temp_raw = 0U;
      uint16_t pot_mv = 0U;
      uint16_t temp_t10 = 0U;
      uint16_t duty;
      uint32_t freq;

      last_tx = now;

      if (s_snap_mutex != NULL)
      {
        (void)osMutexAcquire(s_snap_mutex, osWaitForever);
        snap = s_latest_sample;
        valid = s_latest_valid;
        (void)osMutexRelease(s_snap_mutex);
      }

      if (valid != 0U)
      {
        tx_seq++;

        data[0] = (uint8_t)((uint16_t)snap.ax >> 8);
        data[1] = (uint8_t)((uint16_t)snap.ax & 0xFFU);
        data[2] = (uint8_t)((uint16_t)snap.ay >> 8);
        data[3] = (uint8_t)((uint16_t)snap.ay & 0xFFU);
        data[4] = (uint8_t)((uint16_t)snap.az >> 8);
        data[5] = (uint8_t)((uint16_t)snap.az & 0xFFU);
        data[6] = (uint8_t)(tx_seq >> 8);
        data[7] = (uint8_t)(tx_seq & 0xFFU);

        if (W6_CanSendFrame(0x123U, data, 8U) != HAL_OK)
        {
          printf("CAN tx 0x123 fail/timeout\r\n");
        }
      }
      if (AppAdc_Read(&pot_raw, &temp_raw) != 0U)
      {
        uint32_t mv_pot = ((uint32_t)pot_raw * 3300U + 2047U) / 4095U;
        uint32_t mv_temp = ((uint32_t)temp_raw * 3300U + 2047U) / 4095U;
        int32_t t10 = ((int32_t)mv_temp - 760) * 4 + 250;

        pot_mv = (uint16_t)mv_pot;
        temp_t10 = (uint16_t)(int16_t)t10;
      }
      
      freq = pwm_freq;
      if (freq > 65535U)
      {
        freq = 65535U;
      }

      duty = (uint16_t)__HAL_TIM_GET_COMPARE(&htim1, TIM_CHANNEL_1);

      data[0] = (uint8_t)(pot_mv >> 8);
      data[1] = (uint8_t)(pot_mv & 0xFFU);
      data[2] = (uint8_t)(temp_t10 >> 8);
      data[3] = (uint8_t)(temp_t10 & 0xFFU);
      data[4] = (uint8_t)(freq >> 8);
      data[5] = (uint8_t)(freq & 0xFFU);
      data[6] = (uint8_t)(duty >> 8);
      data[7] = (uint8_t)(duty & 0xFFU);

      if (W6_CanSendFrame(0x122U, data, 8U) != HAL_OK)
      {
        printf("CAN tx 0x122 fail/timeout\r\n");
      }
      
      
    }

    W6_CanPollRx();
    can_count++;
    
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
  sensor_msg_t oldest;
  uint8_t  prio;
  osStatus_t put_status;
  HAL_StatusTypeDef read_status;

  (void)argument;

  

  next = osKernelGetTickCount();

  for (;;)
  {
      
     if (s_i2c_mutex != NULL)
    {
      (void)osMutexAcquire(s_i2c_mutex, osWaitForever);
      read_status = mpu6050_read_raw(&raw);

      if (read_status != HAL_OK)
      {
        g_i2c_errors++;
      }

      (void)osMutexRelease(s_i2c_mutex);
    }
    else
    {
      read_status = HAL_ERROR;
    }
    if (read_status == HAL_OK)
    {
      msg.tick = osKernelGetTickCount();
      msg.ax   = raw.ax;
      msg.ay   = raw.ay;
      msg.az   = raw.az;
      msg.temp = raw.temp;
      msg.gx   = raw.gx;
      msg.gy   = raw.gy;
      msg.gz   = raw.gz;

      put_status = osMessageQueuePut(SensorQueueHandle, &msg, 0U, 0U);
      if (put_status == osErrorResource)
      {
        if (osMessageQueueGet(SensorQueueHandle, &oldest, NULL, 0U) == osOK)
        {
          sensor_drop++;
        }
        put_status = osMessageQueuePut(SensorQueueHandle, &msg, 0U, 0U);
      }

    #if W6_D3_DEMO_ENABLE
          if (put_status == osOK)
          {
            W6_D3_MarkSensorReady();
          }
    #endif
          sensor_count++;
    }
    else
    {
      next = osKernelGetTickCount();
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
    sensor_msg_t snap = {0};
  uint8_t valid;
      uint8_t devbuf[8];
    
  (void)argument;

 for (;;)
  {
    diag_count++;
    valid = 0U;

    if (s_snap_mutex != NULL)
    {
      (void)osMutexAcquire(s_snap_mutex, osWaitForever);
      snap = s_latest_sample;
      valid = s_latest_valid;
      (void)osMutexRelease(s_snap_mutex);
    }
    
        if (s_i2c_mutex != NULL)
    {
      (void)osMutexAcquire(s_i2c_mutex, osWaitForever);

      if (at24c02_read(0x00U, devbuf, 8U) != HAL_OK)
      {
        g_i2c_errors++;
      }
      else
      {
        uint32_t id = ((uint32_t)devbuf[4] << 24) |
                      ((uint32_t)devbuf[5] << 16) |
                      ((uint32_t)devbuf[6] << 8)  |
                      ((uint32_t)devbuf[7]);

        if ((memcmp(devbuf, "DEV1", 4U) != 0) || (id != g_device_id))
        {
          g_i2c_errors++;
        }
      }

      (void)osMutexRelease(s_i2c_mutex);
    }

    if (valid != 0U)
    {
      printf("S t=%lu a=%d,%d,%d g=%d,%d,%d temp=%d\r\n",
             (unsigned long)snap.tick,
             snap.ax, snap.ay, snap.az,
             snap.gx, snap.gy, snap.gz,
             snap.temp);
    }

    osDelay(UART_PREVIEW_PERIOD_MS);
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
    uint32_t flags;
    uint8_t confirm_valid;
    uint32_t last_sensor_count = 0U;
    uint32_t last_ctrl_count = 0U;
    uint32_t last_can_count = 0U;
    uint32_t cur_sensor_count;
    uint32_t cur_ctrl_count;
    uint32_t cur_can_count;

   (void)argument;

  for (;;)
  {
    flags = osThreadFlagsWait(MONITOR_TICK_FLAG, osFlagsWaitAny, osWaitForever);

    if ((flags & osFlagsError) != 0U)
    {
      osDelay(100U);
      continue;
    }

    monitor_count++;
    
     /* 读取最新样本是否有效（用快照互斥量保护） */
    confirm_valid = 0U;
    if (s_snap_mutex != NULL)
    {
      (void)osMutexAcquire(s_snap_mutex, osWaitForever);
      confirm_valid = s_latest_valid;
      (void)osMutexRelease(s_snap_mutex);
    }

    /* 自检：有效采样 + CAN 初始化成功 + UART 接收就绪 */
    if ((s_can_ready != 0U) &&
        (s_uart_ready != 0U) &&
        (confirm_valid != 0U))
    {
      app_boot_confirm_try();
    }
    
    /* 读取关键任务计数器（每秒一次） */
    cur_sensor_count = sensor_count;
    cur_ctrl_count   = ctrl_count;
    cur_can_count    = can_count;

    /* 健康喂狗条件：
     * 1) CAN 初始化成功、UART 接收就绪、有有效样本；
     * 2) SensorTask / CtrlTask / CanTask 计数在这一秒内都有增长，
     *    说明关键任务真的在推进，而不是只有定时器在跑。
     */
    if ((s_can_ready != 0U) &&
        (s_uart_ready != 0U) &&
        (confirm_valid != 0U) &&
        (cur_sensor_count != last_sensor_count) &&
        (cur_ctrl_count != last_ctrl_count) &&
        (cur_can_count != last_can_count))
    {
      app_watchdog_feed();
    }

    last_sensor_count = cur_sensor_count;
    last_ctrl_count   = cur_ctrl_count;
    last_can_count    = cur_can_count;

    if ((monitor_count % 5U) == 0U)
    {
      printf("MON cnt=%lu stack Ctrl=%lu Can=%lu Sensor=%lu Diag=%lu Mon=%lu q=%lu drop=%lu i2c=%lu\r\n",
             (unsigned long)monitor_count,
             (unsigned long)osThreadGetStackSpace(CtrlTaskHandle),
             (unsigned long)osThreadGetStackSpace(CanTaskHandle),
             (unsigned long)osThreadGetStackSpace(SensorTaskHandle),
             (unsigned long)osThreadGetStackSpace(DiagTaskHandle),
             (unsigned long)osThreadGetStackSpace(MonitorTaskHandle),
             (unsigned long)osMessageQueueGetCount(SensorQueueHandle),
             (unsigned long)sensor_drop,
             (unsigned long)g_i2c_errors);
    }
  }
  /* USER CODE END StartMonitorTask */
}

/* Private application code --------------------------------------------------*/
/* USER CODE BEGIN Application */



/* USER CODE END Application */

