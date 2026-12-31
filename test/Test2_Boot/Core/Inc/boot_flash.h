#ifndef __BOOT_FLASH_H__
#define __BOOT_FLASH_H__

#include <stdint.h>
#include "stm32f4xx_hal.h"

HAL_StatusTypeDef boot_flash_erase_sector(uint32_t sector);
HAL_StatusTypeDef boot_flash_program_bytes(uint32_t addr,
                                           const uint8_t *data,
                                           uint32_t len);

#endif /* __BOOT_FLASH_H__ */