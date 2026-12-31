#ifndef __BOOT_SLOT_H__
#define __BOOT_SLOT_H__

#include <stdint.h>
#include "boot_layout.h"

typedef enum
{
    BOOT_SLOT_OK = 0,
    BOOT_SLOT_ERR_SLOT,
    BOOT_SLOT_ERR_ACTIVE,
    BOOT_SLOT_ERR_SIZE,
    BOOT_SLOT_ERR_DATA,
    BOOT_SLOT_ERR_ERASE,
    BOOT_SLOT_ERR_PROGRAM,
    BOOT_SLOT_ERR_VERIFY
} boot_slot_result_t;

boot_slot_result_t boot_slot_write(uint8_t target_slot,
                                   uint8_t active_slot,
                                   const uint8_t *data,
                                   uint32_t len,
                                   uint32_t expected_crc32);

const char *boot_slot_result_text(boot_slot_result_t result);

#endif /* __BOOT_SLOT_H__ */