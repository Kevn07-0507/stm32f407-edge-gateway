#ifndef __FAULT_RECORD_H__
#define __FAULT_RECORD_H__

#include <stdint.h>
#include "stm32f4xx_hal.h"

#define FAULT_RECORD_MAGIC    0x4641554CUL   /* ASCII "FAUL" */
#define FAULT_RECORD_VERSION  1U

typedef struct
{
    uint32_t magic;
    uint32_t version;

    uint32_t pc;
    uint32_t lr;
    uint32_t xpsr;

    uint32_t r0;
    uint32_t r1;
    uint32_t r2;
    uint32_t r3;
    uint32_t r12;

    uint32_t msp;
    uint32_t psp;
    uint32_t exc_return;

    uint32_t cfsr;
    uint32_t hfsr;
    uint32_t mmfar;
    uint32_t bfar;

    uint32_t crc32;
} fault_record_t;

/* 使能备份域/备份 SRAM 访问和备份调压器；使用前在 HAL_Init 之后调用 */
void fault_record_init(void);

/* 把记录写入备份 SRAM（内部处理 magic 和 CRC32，magic 最后写） */
void fault_record_save(const fault_record_t *rec);

/* 从备份 SRAM 读取并校验；有效返回 1 并填 out，无效返回 0 */
int fault_record_read(fault_record_t *out);

/* 清除记录（把 magic 清 0） */
void fault_record_clear(void);

#endif /* __FAULT_RECORD_H__ */