#include "boot_jump.h"
#include "boot_app.h"
#include "main.h"
#include "usart.h"
#include "can.h"

extern TIM_HandleTypeDef htim7;

/* ARMCC5 embedded assembler:
 *   r0 = msp
 *   r1 = reset
 */
__asm void boot_jump_asm(uint32_t msp, uint32_t reset)
{
    MSR MSP, r0
    CPSIE I
    BX  r1
}

boot_app_check_t boot_jump_to_app(uint8_t slot,
                                  uint32_t image_size,
                                  uint32_t expected_crc32)
{
    uint32_t base;
    uint32_t msp = 0U;
    uint32_t reset = 0U;
    uint32_t i;
    boot_app_check_t check;

    /* 1. 跳转前再校验一次，防止调用者传错参数或镜像已被改动 */
    check = boot_app_check_slot(slot, image_size, expected_crc32);
    if (check != BOOT_APP_OK)
    {
        return check;
    }

    boot_app_get_vectors(slot, &msp, &reset);
    base = (slot == APP_SLOT_A) ? APP_A_ADDR : APP_B_ADDR;

    /* 2. 关全局可屏蔽中断（PRIMASK = 1） */
    __disable_irq();

    /* 3. 停 SysTick 并清 SysTick/PendSV pending */
    SysTick->CTRL = 0U;
    SysTick->LOAD = 0U;
    SysTick->VAL  = 0U;
    SCB->ICSR = SCB_ICSR_PENDSTCLR_Msk | SCB_ICSR_PENDSVCLR_Msk;

    /* 4. 停 Boot 的 HAL 时基 TIM7，并清中断标志和 NVIC pending */
    HAL_TIM_Base_Stop_IT(&htim7);
    __HAL_TIM_CLEAR_FLAG(&htim7, TIM_FLAG_UPDATE);
    HAL_NVIC_DisableIRQ(TIM7_IRQn);
    HAL_NVIC_ClearPendingIRQ(TIM7_IRQn);

    /* 5. 反初始化 Boot 用过的 UART1 和 CAN2 */
    (void)HAL_UART_DeInit(&huart1);
    (void)HAL_CAN_DeInit(&hcan2);

    /* 6. 关闭 NVIC 中所有外设中断并清所有 pending */
    for (i = 0U; i < 8U; i++)
    {
        NVIC->ICER[i] = 0xFFFFFFFFUL;
        NVIC->ICPR[i] = 0xFFFFFFFFUL;
    }

    /* 7. 向量表重定位到 App 槽起始地址 */
    SCB->VTOR = base;
    __DSB();
    __ISB();

    /* 8. 设置 App 的 MSP，开总中断，跳到 Reset_Handler（不返回） */
    boot_jump_asm(msp, reset);

    /* 9. 正常情况下不会走到这里 */
    while (1)
    {
    }
}