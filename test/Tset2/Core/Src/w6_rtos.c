#include "w6_rtos.h"
#include "main.h"
#include "cmsis_os.h"
#include "adc.h"
#include "dma.h"
#include "i2c.h"
#include "spi.h"
#include "tim.h"
#include "usart.h"
#include "gpio.h"
#include "stdio.h"

static osSemaphoreId_t s_bin;
static osSemaphoreId_t s_cnt;
static osThreadId_t s_task;
static volatile uint32_t s_isr_count;
static uint32_t s_div;
static uint32_t s_take_count;
static uint32_t s_cnt_take;
static volatile uint32_t s_t_isr;



static const osThreadAttr_t s_task_attr = {
    .name = "SemTask",
    .stack_size = 384U * 4U,
    .priority = (osPriority_t)osPriorityNormal,
};

static void StartSemTask(void *argument)
{
    (void)argument;
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0U;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;

    HAL_TIM_Base_Start_IT(&htim6);
    
    osDelay(2000U);

    printf("after 2s: isr=%lu bin=%lu cnt=%lu\r\n",
           (unsigned long)s_isr_count,
           (unsigned long)osSemaphoreGetCount(s_bin),
           (unsigned long)osSemaphoreGetCount(s_cnt));

    for (;;)
    {
        if (osSemaphoreAcquire(s_bin, osWaitForever) == osOK)
        {
            s_take_count++;
            uint32_t t_task = DWT->CYCCNT;
            uint32_t cycles = t_task - s_t_isr;
            uint32_t us = cycles / (SystemCoreClock / 1000000U);

            if ((s_take_count % 10U) == 0U)
            {
                printf("B take=%lu cnt_take=%lu isr=%lu tick=%lu tim=%lu \r\n",
                       (unsigned long)s_take_count,
                       (unsigned long)s_cnt_take,
                       (unsigned long)s_isr_count,
                       (unsigned long)osKernelGetTickCount(),(unsigned long)us);
            }
        }

        while (osSemaphoreAcquire(s_cnt, 0U) == osOK)
        {
            s_cnt_take++;
        }
    }
}

void W6_RtosInit(void)
{
    s_bin = osSemaphoreNew(1U, 0U, NULL);
    s_cnt = osSemaphoreNew(32U, 0U, NULL);

    if ((s_bin == NULL) || (s_cnt == NULL))
    {
        printf("W6 sem create fail\r\n");
        return;
    }

    s_task = osThreadNew(StartSemTask, NULL, &s_task_attr);

    if (s_task == NULL)
    {
        printf("W6 task create fail\r\n");
        return;
    }

    printf("W6 init done\r\n");
}

void W6_RtosTimerISR(void)
{
    if (++s_div < 100U)
    {
        return;
    }

    s_div = 0U;
    s_isr_count++;
    s_t_isr = DWT->CYCCNT;      // ¼ÇÂ¼ÖÐ¶ÏÊ±¿Ì
    (void)osSemaphoreRelease(s_bin);
    (void)osSemaphoreRelease(s_cnt);
}

