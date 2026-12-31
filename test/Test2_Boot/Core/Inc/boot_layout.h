#ifndef __BOOT_LAYOUT_H__
#define __BOOT_LAYOUT_H__

#include <stdint.h>

/* STM32F407ZGT6 内部 Flash：0x08000000 ~ 0x080FFFFF（1 MB） */

#define BOOT_BASE_ADDR        0x08000000UL
#define BOOT_MAX_SIZE         0x00010000UL   /* 64 KB：扇区 0~3 */

#define BOOT_META_ADDR        0x08010000UL
#define BOOT_META_SIZE        0x00010000UL   /* 64 KB：扇区 4 */
#define BOOT_META_SECTOR      4U

#define APP_A_ADDR            0x08020000UL
#define APP_A_SIZE            0x00020000UL   /* 128 KB：扇区 5 */
#define APP_A_SECTOR          5U

#define APP_B_ADDR            0x08040000UL
#define APP_B_SIZE            0x00020000UL   /* 128 KB：扇区 6 */
#define APP_B_SECTOR          6U

#define APP_SLOT_A            0U
#define APP_SLOT_B            1U

#define BOOT_SRAM_BASE        0x20000000UL
#define BOOT_SRAM_END         0x20020000UL   /* 128 KB 主 SRAM 末尾（不含） */

#define APP_SLOT_NONE         0xFFU

#endif /* __BOOT_LAYOUT_H__ */