#include "app_boot_confirm.h"
#include "boot_layout.h"
#include "boot_metadata.h"
#include <stdio.h>

/* 通过 VTOR 判断当前运行在哪个槽：
 * Boot 跳转前把 SCB->VTOR 设为槽起始地址，
 * App 的 SystemInit 没有定义 USER_VECT_TAB_ADDRESS，不会改它。
 */
static uint8_t app_current_slot(void)
{
    uint32_t vtor = SCB->VTOR;

    if (vtor == APP_A_ADDR)
    {
        return APP_SLOT_A;
    }
    if (vtor == APP_B_ADDR)
    {
        return APP_SLOT_B;
    }
    return APP_SLOT_NONE;
}

void app_boot_confirm_try(void)
{
    boot_meta_scan_t scan;
    boot_meta_t next;
    uint8_t cur_slot;
    HAL_StatusTypeDef st;

    boot_meta_scan(&scan);
    if (scan.found == 0U)
    {
        return;
    }

    /* 只有试运行 TRIAL 状态才需要确认 */
    if (scan.meta.state != BOOT_STATE_TRIAL)
    {
        return;
    }

    cur_slot = app_current_slot();

    /* 必须真的是在 pending 槽里运行，才允许确认 */
    if ((cur_slot == APP_SLOT_NONE) ||
        (cur_slot != scan.meta.pending_slot))
    {
        printf("APP CONFIRM: skip cur=%u pending=%u\r\n",
               (unsigned)cur_slot,
               (unsigned)scan.meta.pending_slot);
        return;
    }

    /* 由 TRIAL(B) 生成 CONFIRMED(B) */
    next = scan.meta;
    next.seq           = scan.meta.seq + 1U;
    next.state         = BOOT_STATE_CONFIRMED;
    next.active_slot   = scan.meta.pending_slot;
    next.active_size   = scan.meta.pending_size;
    next.active_crc32  = scan.meta.pending_crc32;
    next.pending_slot  = APP_SLOT_NONE;
    next.pending_size  = 0U;
    next.pending_crc32 = 0U;

    st = boot_meta_write(&next);
    printf("APP CONFIRM: slot=%c seq=%lu state=CONFIRMED -> %s\r\n",
           (next.active_slot == APP_SLOT_A) ? 'A' : 'B',
           (unsigned long)next.seq,
           (st == HAL_OK) ? "OK" : "FAIL");
}