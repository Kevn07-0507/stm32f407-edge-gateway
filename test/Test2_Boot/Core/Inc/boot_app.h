#ifndef __BOOT_APP_H__
#define __BOOT_APP_H__

#include <stdint.h>
#include "boot_layout.h"

typedef enum
{
    BOOT_APP_OK = 0,
    BOOT_APP_ERR_SLOT,
    BOOT_APP_ERR_SIZE,
    BOOT_APP_ERR_MSP,
    BOOT_APP_ERR_RESET,
    BOOT_APP_ERR_CRC
} boot_app_check_t;

void boot_app_get_vectors(uint8_t slot, uint32_t *msp, uint32_t *reset);

boot_app_check_t boot_app_check_slot(uint8_t slot,
                                     uint32_t image_size,
                                     uint32_t expected_crc32);

const char *boot_app_check_text(boot_app_check_t result);

#endif /* __BOOT_APP_H__ */