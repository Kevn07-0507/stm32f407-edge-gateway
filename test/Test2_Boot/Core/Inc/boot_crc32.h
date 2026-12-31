#ifndef __BOOT_CRC32_H__
#define __BOOT_CRC32_H__

#include <stdint.h>

uint32_t boot_crc32_iso_hdlc(const uint8_t *data, uint32_t len);

#endif /* __BOOT_CRC32_H__ */