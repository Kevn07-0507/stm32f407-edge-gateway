#include "fault_capture.h"
#include "fault_record.h"
#include <string.h>

void fault_record_capture(uint32_t *frame, uint32_t exc_return)
{
    static fault_record_t rec;
    uint32_t sp_after_exception;

    memset(&rec, 0, sizeof(rec));

    /* 硬件异常压栈顺序：
     * frame[0]=R0, [1]=R1, [2]=R2, [3]=R3, [4]=R12,
     * frame[5]=LR, [6]=PC, [7]=xPSR
     */
    rec.r0   = frame[0];
    rec.r1   = frame[1];
    rec.r2   = frame[2];
    rec.r3   = frame[3];
    rec.r12  = frame[4];
    rec.lr   = frame[5];
    rec.pc   = frame[6];
    rec.xpsr = frame[7];

    sp_after_exception = (uint32_t)(uintptr_t)frame;

    /* EXC_RETURN 的 bit2：0=异常使用 MSP，1=异常使用 PSP */
    if ((exc_return & 0x4U) == 0U)
    {
        rec.msp = sp_after_exception + 32U;  /* 异常压栈 8 字=32 字节之前的 MSP */
        rec.psp = __get_PSP();
    }
    else
    {
        rec.psp = sp_after_exception;
        rec.msp = __get_MSP();
    }

    rec.exc_return = exc_return;

    /* 读取故障状态寄存器 */
    rec.cfsr  = SCB->CFSR;
    rec.hfsr  = SCB->HFSR;
    rec.mmfar = SCB->MMFAR;
    rec.bfar  = SCB->BFAR;

    /* 保存到备份 SRAM（magic/CRC 由 fault_record_save 处理） */
    fault_record_save(&rec);

    /* 保存完直接系统复位，重启后 Boot 会打印 FAULT 记录 */
    NVIC_SystemReset();

    while (1)
    {
    }
}

void app_trigger_hardfault(void)
{
    volatile uint32_t bad_addr = 0x08040000UL;
    void (*volatile bad_fn)(void) = (void (*)(void))(uintptr_t)bad_addr;

    bad_fn();
}

