#include "app_watchdog.h"
#include "stm32f4xx_hal.h"

/* IWDG 由 Boot 在进入试运行前启动；
 * App 这里只负责喂狗，不调用 HAL_IWDG_Init()（避免重新配置看门狗）。
 */
static IWDG_HandleTypeDef s_hiwdg;

void app_watchdog_feed(void)
{
    /* HAL_IWDG_Refresh() 只使用 Instance 写 KR=0xAAAA，不需要重新填 Prescaler/Reload */
    s_hiwdg.Instance = IWDG;
    (void)HAL_IWDG_Refresh(&s_hiwdg);
}