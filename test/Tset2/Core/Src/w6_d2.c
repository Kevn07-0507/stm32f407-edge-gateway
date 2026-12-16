#include "w6_d2.h"
#include "cmsis_os2.h"
#include <stdio.h>

#define D2_LOW_HAS_LOCK  (1U << 0)
#define D2_START_MEDIUM   (1U << 1)
#define D2_MEDIUM_TICKS  200U   /* 先跑对照组，第二次改成 200U */

static osThreadId_t s_medium;
                                                 
static osThreadId_t s_high;

#if W6_D2_USE_MUTEX
static osMutexId_t s_lock;
static const osMutexAttr_t s_lock_attr = {
    .name = "D2Lock",
    .attr_bits = osMutexPrioInherit,
};
#else
static osSemaphoreId_t s_lock;
#endif

static osStatus_t D2_LockAcquire(uint32_t timeout)
{
#if W6_D2_USE_MUTEX
    return osMutexAcquire(s_lock, timeout);
#else
    return osSemaphoreAcquire(s_lock, timeout);
#endif
}

static osStatus_t D2_LockRelease(void)
{
#if W6_D2_USE_MUTEX
    return osMutexRelease(s_lock);
#else
    return osSemaphoreRelease(s_lock);
#endif
}


static const osThreadAttr_t s_low_attr = {
    .name = "D2Low",
    .stack_size = 1024U,
    .priority = osPriorityLow,
};

static const osThreadAttr_t s_high_attr = {
    .name = "D2High",
    .stack_size = 1024U,
    .priority = osPriorityHigh,
};


static const osThreadAttr_t s_medium_attr = {
    .name = "D2Medium",
    .stack_size = 1024U,
    .priority = osPriorityNormal,
};

static void D2_MediumTask(void *argument)
{
    uint32_t flags, start;

    (void)argument;
    flags = osThreadFlagsWait(D2_START_MEDIUM, osFlagsWaitAny, osWaitForever);
    if ((flags & osFlagsError) != 0U)
    {
        osThreadExit();
    }

    start = osKernelGetTickCount();
    //printf("Medium task start\r\n") ;
    while ((osKernelGetTickCount() - start) < D2_MEDIUM_TICKS)
    {
        /* Intentionally keep the CPU busy for this experiment. */
    }

    osThreadExit();
}


static void D2_HighTask(void *argument)
{
    uint32_t flags, count, start, waited;

    (void)argument;

    flags = osThreadFlagsWait(D2_LOW_HAS_LOCK, osFlagsWaitAny, 1000U);
    if ((flags & osFlagsError) != 0U)
    {
        printf("D2 High: no Low notification\r\n");
        osThreadExit();
    }

    //count = osSemaphoreGetCount(s_lock);
    (void)osThreadFlagsSet(s_medium, D2_START_MEDIUM);
    
    start = osKernelGetTickCount();

    if (D2_LockAcquire(500U) != osOK)
    {
        printf("D2 High: lock timeout/error\r\n");
        osThreadExit();
    }

    waited = osKernelGetTickCount() - start;
    (void)D2_LockRelease();
    printf("D2 High: wait=%lu ticks\r\n",
            (unsigned long)waited);

    osThreadExit();
}

static void D2_LowTask(void *argument)
{
    uint32_t count = 0;
    (void)argument;

    if (D2_LockAcquire( 0U) != osOK)
    {
        printf("D2 Low: acquire failed\r\n");
        osThreadExit();
    }

    (void)osThreadFlagsSet(s_high, D2_LOW_HAS_LOCK);
    volatile uint32_t i;
    for (i = 0U; i < 1000000U; ++i)
    {
        /* Simulate CPU work while holding the token. */
    }
    //count = osKernelGetTickCount();
    //printf("Low Task count = %lu\r\n", (unsigned long)count);
    (void)D2_LockRelease();

    osThreadExit();
}

void W6_D2_Init(void)
{
    #if W6_D2_USE_MUTEX
    s_lock = osMutexNew(&s_lock_attr);
    #else
    s_lock = osSemaphoreNew(1U, 1U, NULL);
    #endif
    if (s_lock == NULL)
    {
        printf("D2: semaphore create failed\r\n");
        return;
    }
    
    s_medium = osThreadNew(D2_MediumTask, NULL, &s_medium_attr);
    if (s_medium == NULL)
    {
        printf("D2: Medium task create failed\r\n");
        return;
    }

    s_high = osThreadNew(D2_HighTask, NULL, &s_high_attr);
    if (s_high == NULL)
    {
        printf("D2: High task create failed\r\n");
        return;
    }

    if (osThreadNew(D2_LowTask, NULL, &s_low_attr) == NULL)
    {
        printf("D2: Low task create failed\r\n");
    }
}