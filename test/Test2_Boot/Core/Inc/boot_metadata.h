#ifndef __BOOT_METADATA_H__
#define __BOOT_METADATA_H__

#include <stdint.h>
#include "boot_layout.h"
#include "stm32f4xx_hal.h"

#define BOOT_META_MAGIC        0x424D4554UL   /* "BMET" */
#define BOOT_META_VERSION      1U
#define BOOT_META_RECORD_SIZE  48U
#define BOOT_META_MAX_RECORDS  (BOOT_META_SIZE / BOOT_META_RECORD_SIZE)

typedef enum
{
    BOOT_STATE_CONFIRMED = 1,
    BOOT_STATE_PENDING   = 2,
    BOOT_STATE_TRIAL     = 3
} boot_state_t;

typedef struct
{
    uint32_t seq;
    uint8_t  active_slot;
    uint8_t  pending_slot;
    uint8_t  state;
    uint8_t  flags;
    uint32_t active_size;
    uint32_t active_crc32;
    uint32_t pending_size;
    uint32_t pending_crc32;
    uint32_t fw_version;
} boot_meta_t;

typedef struct
{
    uint8_t      found;
    uint32_t     record_index;
    uint32_t     next_free;
    boot_meta_t  meta;
} boot_meta_scan_t;

void boot_meta_scan(boot_meta_scan_t *out);
int  boot_meta_record_valid(const uint8_t *rec);
void boot_meta_build(uint8_t *rec, const boot_meta_t *meta);
HAL_StatusTypeDef boot_meta_format(void);
HAL_StatusTypeDef boot_meta_write(const boot_meta_t *meta);

#endif /* __BOOT_METADATA_H__ */