#ifndef __BOOT_JUMP_H__
#define __BOOT_JUMP_H__

#include <stdint.h>
#include "boot_app.h"

boot_app_check_t boot_jump_to_app(uint8_t slot,
                                  uint32_t image_size,
                                  uint32_t expected_crc32);

#endif /* __BOOT_JUMP_H__ */