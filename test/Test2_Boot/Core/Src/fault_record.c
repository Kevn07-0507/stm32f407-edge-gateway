#include "fault_record.h"
#include "boot_crc32.h"
#include <stddef.h>

/* 备份 SRAM 基地址 0x40024000，强转为 volatile 结构体指针 */
#define FAULT_RECORD_PTR  ((volatile fault_record_t *)(uintptr_t)BKPSRAM_BASE)

static uint32_t fault_record_crc(const fault_record_t *rec)
{
    /* 只对 crc32 字段之前的内容算 CRC32 */
    return boot_crc32_iso_hdlc((const uint8_t *)rec,
                               (uint32_t)offsetof(fault_record_t, crc32));
}

void fault_record_init(void)
{
    /* 1. 打开 PWR 时钟 */
    __HAL_RCC_PWR_CLK_ENABLE();

    /* 2. 允许写备份域寄存器（DBP=1） */
    HAL_PWR_EnableBkUpAccess();

    /* 3. 打开备份 SRAM 时钟 */
    __HAL_RCC_BKPSRAM_CLK_ENABLE();

    /* 4. 使能备份调压器并等待 BRR 就绪 */
    (void)HAL_PWREx_EnableBkUpReg();
}

void fault_record_save(const fault_record_t *rec)
{
    volatile fault_record_t *dst = FAULT_RECORD_PTR;
    fault_record_t tmp;

    if (rec == 0)
    {
        return;
    }

    /* 先在普通 RAM 中准备完整记录，不要在备份 SRAM 里边写边算 CRC */
    tmp = *rec;
    tmp.magic = FAULT_RECORD_MAGIC;
    tmp.version = FAULT_RECORD_VERSION;
    tmp.crc32 = fault_record_crc(&tmp);

    /* 先把 magic 清 0，避免写到一半被复位后误判有效 */
    dst->magic = 0U;
    __DSB();

    /* 逐字段写入备份 SRAM（volatile 保证真正写入） */
    dst->version    = tmp.version;
    dst->pc         = tmp.pc;
    dst->lr         = tmp.lr;
    dst->xpsr       = tmp.xpsr;
    dst->r0         = tmp.r0;
    dst->r1         = tmp.r1;
    dst->r2         = tmp.r2;
    dst->r3         = tmp.r3;
    dst->r12        = tmp.r12;
    dst->msp        = tmp.msp;
    dst->psp        = tmp.psp;
    dst->exc_return = tmp.exc_return;
    dst->cfsr       = tmp.cfsr;
    dst->hfsr       = tmp.hfsr;
    dst->mmfar      = tmp.mmfar;
    dst->bfar       = tmp.bfar;
    dst->crc32      = tmp.crc32;

    __DSB();

    /* 所有内容写完后，最后写 magic 作为有效标志 */
    dst->magic = tmp.magic;
    __DSB();
}

int fault_record_read(fault_record_t *out)
{
    const volatile fault_record_t *src = FAULT_RECORD_PTR;
    fault_record_t tmp;
    uint32_t crc;

    if (out == 0)
    {
        return 0;
    }

    /* 从备份 SRAM 逐字段拷贝到本地 RAM */
    tmp.magic      = src->magic;
    tmp.version    = src->version;
    tmp.pc         = src->pc;
    tmp.lr         = src->lr;
    tmp.xpsr       = src->xpsr;
    tmp.r0         = src->r0;
    tmp.r1         = src->r1;
    tmp.r2         = src->r2;
    tmp.r3         = src->r3;
    tmp.r12        = src->r12;
    tmp.msp        = src->msp;
    tmp.psp        = src->psp;
    tmp.exc_return = src->exc_return;
    tmp.cfsr       = src->cfsr;
    tmp.hfsr       = src->hfsr;
    tmp.mmfar      = src->mmfar;
    tmp.bfar       = src->bfar;
    tmp.crc32      = src->crc32;

    if ((tmp.magic != FAULT_RECORD_MAGIC) ||
        (tmp.version != FAULT_RECORD_VERSION))
    {
        return 0;
    }

    crc = fault_record_crc(&tmp);
    if (crc != tmp.crc32)
    {
        return 0;
    }

    *out = tmp;
    return 1;
}

void fault_record_clear(void)
{
    FAULT_RECORD_PTR->magic = 0U;
    __DSB();
}