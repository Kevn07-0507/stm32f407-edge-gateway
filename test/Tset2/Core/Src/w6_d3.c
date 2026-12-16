#include "w6_d3.h"
#include "cmsis_os2.h"
#include <stdio.h>

#define D3_SENSOR_READY  (1U << 0)
#define D3_PARAM_READY   (1U << 1)
#define D3_COMM_READY    (1U << 2)
#define D3_ALL_READY     (D3_SENSOR_READY | D3_PARAM_READY | D3_COMM_READY)

static osEventFlagsId_t s_ready_group;

void W6_D3_MarkSensorReady(void)
{
    static uint8_t sent = 0U;
    uint32_t result;

    if ((s_ready_group == NULL) || (sent != 0U))
    {
        return;
    }

    result = osEventFlagsSet(s_ready_group, D3_SENSOR_READY);
    if ((result & osFlagsError) == 0U)
    {
        sent = 1U;
        printf("D3: SENSOR_READY from first queued sample\r\n");
    }
}


static const osThreadAttr_t s_probe_attr = {
    .name = "D3Probe",
    .stack_size = 1024U,
    .priority = osPriorityNormal,
};

static const osThreadAttr_t s_setter_attr = {
    .name = "D3Setter",
    .stack_size = 1024U,
    .priority = osPriorityAboveNormal,
};

static void D3_SetterTask(void *argument)
{
    static const uint32_t steps[] = {
        D3_PARAM_READY,
        D3_COMM_READY
    };
    uint32_t i, group;

    (void)argument;

    for (i = 0U; i < sizeof(steps) / sizeof(steps[0]); ++i) 
    {
        osDelay(300U);
        group = osEventFlagsSet(s_ready_group, steps[i]);

        if ((group & osFlagsError) != 0U)
        {
            printf("D3: set error=0x%08lX\r\n", (unsigned long)group);
            osThreadExit();
        }

        printf("D3: set=0x%02lX, group=0x%02lX\r\n",
               (unsigned long)steps[i], (unsigned long)group);
    }

    osThreadExit();
}


static void D3_ProbeTask(void *argument)
{
    uint32_t result;

    (void)argument;

    printf("D3: waiting for 0x07\r\n");

    result = osEventFlagsWait(s_ready_group,
                              D3_ALL_READY,
                              osFlagsWaitAll | osFlagsNoClear,
                              2000U);

    if (result == osFlagsErrorTimeout)
    {
        printf("D3: timeout, group=0x%02lX\r\n",
               (unsigned long)osEventFlagsGet(s_ready_group));
    }
    else if ((result & osFlagsError) != 0U)
    {
        printf("D3: wait error=0x%08lX\r\n", (unsigned long)result);
    }
    else
    {
       printf("D3: all ready, returned=0x%02lX, current=0x%02lX\r\n",
       (unsigned long)result,
       (unsigned long)osEventFlagsGet(s_ready_group));
    }

    osThreadExit();
}

void W6_D3_Init(void)
{
    s_ready_group = osEventFlagsNew(NULL);
    if (s_ready_group == NULL)
    {
        printf("D3: event group create failed\r\n");
        return;
    }

    if (osThreadNew(D3_ProbeTask, NULL, &s_probe_attr) == NULL)
    {
        printf("D3: probe task create failed\r\n");
    }
    
       if (osThreadNew(D3_SetterTask, NULL, &s_setter_attr) == NULL)
    {
        printf("D3: setter task create failed\r\n");
    }
    
    
}