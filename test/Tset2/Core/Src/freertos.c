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

static volatile uint32_t prod_count = 0;
static volatile uint32_t cons_count = 0;
static volatile uint32_t drop_count = 0;

/* USER CODE END Variables */
/* Definitions for defaultTask */
osThreadId_t defaultTaskHandle;
const osThreadAttr_t defaultTask_attributes = {
  .name = "defaultTask",
  .stack_size = 256 * 4,
  .priority = (osPriority_t) osPriorityNormal,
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
/* Definitions for ProducerTask */
osThreadId_t ProducerTaskHandle;
const osThreadAttr_t ProducerTask_attributes = {
  .name = "ProducerTask",
  .stack_size = 128 * 4,
  .priority = (osPriority_t) osPriorityBelowNormal,
};
/* Definitions for ConsumerTask */
osThreadId_t ConsumerTaskHandle;
const osThreadAttr_t ConsumerTask_attributes = {
  .name = "ConsumerTask",
  .stack_size = 256 * 4,
  .priority = (osPriority_t) osPriorityLow,
};
/* Definitions for HighTask */
osThreadId_t HighTaskHandle;
const osThreadAttr_t HighTask_attributes = {
  .name = "HighTask",
  .stack_size = 256 * 4,
  .priority = (osPriority_t) osPriorityHigh7,
};
/* Definitions for MidTask */
osThreadId_t MidTaskHandle;
const osThreadAttr_t MidTask_attributes = {
  .name = "MidTask",
  .stack_size = 256 * 4,
  .priority = (osPriority_t) osPriorityAboveNormal,
};
/* Definitions for LowTask */
osThreadId_t LowTaskHandle;
const osThreadAttr_t LowTask_attributes = {
  .name = "LowTask",
  .stack_size = 256 * 4,
  .priority = (osPriority_t) osPriorityBelowNormal,
};
/* Definitions for StackTask */
osThreadId_t StackTaskHandle;
const osThreadAttr_t StackTask_attributes = {
  .name = "StackTask",
  .stack_size = 128 * 4,
  .priority = (osPriority_t) osPriorityLow,
};
/* Definitions for DemoQueue */
osMessageQueueId_t DemoQueueHandle;
const osMessageQueueAttr_t DemoQueue_attributes = {
  .name = "DemoQueue"
};

/* Private function prototypes -----------------------------------------------*/
/* USER CODE BEGIN FunctionPrototypes */

/* USER CODE END FunctionPrototypes */

void StartDefaultTask(void *argument);
void StartLedTask(void *argument);
void StartUartTask(void *argument);
void StartProducerTask(void *argument);
void StartConsumerTask(void *argument);
void StartHighTask(void *argument);
void StartMidTask(void *argument);
void StartLowTask(void *argument);
void StartStackTask(void *argument);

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

  /* Create the queue(s) */
  /* creation of DemoQueue */
  DemoQueueHandle = osMessageQueueNew (5, sizeof(uint32_t), &DemoQueue_attributes);

  /* USER CODE BEGIN RTOS_QUEUES */
  /* add queues, ... */
  /* USER CODE END RTOS_QUEUES */

  /* Create the thread(s) */
  /* creation of defaultTask */
  defaultTaskHandle = osThreadNew(StartDefaultTask, NULL, &defaultTask_attributes);

  /* creation of LedTask */
  LedTaskHandle = osThreadNew(StartLedTask, NULL, &LedTask_attributes);

  /* creation of UartTask */
  UartTaskHandle = osThreadNew(StartUartTask, NULL, &UartTask_attributes);

  /* creation of ProducerTask */
  ProducerTaskHandle = osThreadNew(StartProducerTask, NULL, &ProducerTask_attributes);

  /* creation of ConsumerTask */
  ConsumerTaskHandle = osThreadNew(StartConsumerTask, NULL, &ConsumerTask_attributes);

  /* creation of HighTask */
  HighTaskHandle = osThreadNew(StartHighTask, NULL, &HighTask_attributes);

  /* creation of MidTask */
  MidTaskHandle = osThreadNew(StartMidTask, NULL, &MidTask_attributes);

  /* creation of LowTask */
  LowTaskHandle = osThreadNew(StartLowTask, NULL, &LowTask_attributes);

  /* creation of StackTask */
  StackTaskHandle = osThreadNew(StartStackTask, NULL, &StackTask_attributes);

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
    printf("STACK Led=%lu Uart=%lu Prod=%lu Cons=%lu High=%lu Mid=%lu Low=%lu Stack=%lu\r\n",
           (unsigned long)osThreadGetStackSpace(LedTaskHandle),
           (unsigned long)osThreadGetStackSpace(UartTaskHandle),
           (unsigned long)osThreadGetStackSpace(ProducerTaskHandle),
           (unsigned long)osThreadGetStackSpace(ConsumerTaskHandle),
           (unsigned long)osThreadGetStackSpace(HighTaskHandle),
           (unsigned long)osThreadGetStackSpace(MidTaskHandle),
           (unsigned long)osThreadGetStackSpace(LowTaskHandle),
           (unsigned long)osThreadGetStackSpace(StackTaskHandle));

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

/* USER CODE BEGIN Header_StartProducerTask */
/**
* @brief Function implementing the ProducerTask thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_StartProducerTask */
void StartProducerTask(void *argument)
{
  /* USER CODE BEGIN StartProducerTask */
  /* Infinite loop */
  uint32_t value = 0;
  uint32_t old_value;
  uint8_t  old_prio;

  (void)argument;

  for (;;)
  {
    if (osMessageQueuePut(DemoQueueHandle, &value, 0U, 0U) != osOK)
    {
      /* ���������ȶ���� */
      if (osMessageQueueGet(DemoQueueHandle, &old_value, &old_prio, 0U) == osOK)
      {
        drop_count++;
      }

      /* �ٷ��µ� */
      (void)osMessageQueuePut(DemoQueueHandle, &value, 0U, 0U);
    }

    prod_count++;
    value++;
    osDelay(100U);  }
  /* USER CODE END StartProducerTask */
}

/* USER CODE BEGIN Header_StartConsumerTask */
/**
* @brief Function implementing the ConsumerTask thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_StartConsumerTask */
void StartConsumerTask(void *argument)
{
  /* USER CODE BEGIN StartConsumerTask */
  /* Infinite loop */
  uint32_t value;
  uint8_t  prio;

  (void)argument;

  for (;;)
  {
    if (osMessageQueueGet(DemoQueueHandle, &value, &prio, 0U) == osOK)
    {
      cons_count++;

      if ((cons_count % 5U) == 0U)
      {
        /*printf("Q prod=%lu cons=%lu drop=%lu count=%lu value=%lu\r\n",
               (unsigned long)prod_count,
               (unsigned long)cons_count,
               (unsigned long)drop_count,
               (unsigned long)osMessageQueueGetCount(DemoQueueHandle),
               (unsigned long)value);   */
      }
    }

    osDelay(130U);
  }
  /* USER CODE END StartConsumerTask */
}

/* USER CODE BEGIN Header_StartHighTask */
/**
* @brief Function implementing the HighTask thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_StartHighTask */
void StartHighTask(void *argument)
{
  /* USER CODE BEGIN StartHighTask */
  /* Infinite loop */
  uint32_t t0;

  (void)argument;

  for (;;)
  {
    printf("High start tick=%lu\r\n", (unsigned long)HAL_GetTick());

    t0 = HAL_GetTick();
    while ((HAL_GetTick() - t0) < 10U)
    {
    }

    printf("High end   tick=%lu\r\n", (unsigned long)HAL_GetTick());
    osDelay(200);
  }
  /* USER CODE END StartHighTask */
}

/* USER CODE BEGIN Header_StartMidTask */
/**
* @brief Function implementing the MidTask thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_StartMidTask */
void StartMidTask(void *argument)
{
  /* USER CODE BEGIN StartMidTask */
  /* Infinite loop */
  uint32_t t0;

  (void)argument;

  for (;;)
  {
    printf("Mid  start tick=%lu\r\n", (unsigned long)HAL_GetTick());

    t0 = HAL_GetTick();
    while ((HAL_GetTick() - t0) < 50U)
    {
    }

    printf("Mid  end   tick=%lu\r\n", (unsigned long)HAL_GetTick());
    osDelay(500);
  }
  /* USER CODE END StartMidTask */
}

/* USER CODE BEGIN Header_StartLowTask */
/**
* @brief Function implementing the LowTask thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_StartLowTask */
void StartLowTask(void *argument)
{
  /* USER CODE BEGIN StartLowTask */
  /* Infinite loop */
  uint32_t t0;

  (void)argument;

  for (;;)
  {
    printf("Low  start tick=%lu\r\n", (unsigned long)HAL_GetTick());

    t0 = HAL_GetTick();
    while ((HAL_GetTick() - t0) < 300U)
    {
    }

    printf("Low  end   tick=%lu\r\n", (unsigned long)HAL_GetTick());
    osDelay(500);
  }
  /* USER CODE END StartLowTask */
}

/* USER CODE BEGIN Header_StartStackTask */
/**
* @brief Function implementing the StackTask thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_StartStackTask */
void StartStackTask(void *argument)
{
  /* USER CODE BEGIN StartStackTask */
  (void)argument;

  for (;;)
  {
    osDelay(1000);
  }
  /* USER CODE END StartStackTask */
}

/* Private application code --------------------------------------------------*/
/* USER CODE BEGIN Application */

/* USER CODE END Application */

