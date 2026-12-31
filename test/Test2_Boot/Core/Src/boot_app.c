#include "boot_app.h"
#include "boot_crc32.h"
#include <string.h>

static uint32_t slot_base(uint8_t slot)
{
    return (slot == APP_SLOT_A) ? APP_A_ADDR : APP_B_ADDR;
}

static uint32_t slot_size(uint8_t slot)
{
    return (slot == APP_SLOT_A) ? APP_A_SIZE : APP_B_SIZE;
}

void boot_app_get_vectors(uint8_t slot, uint32_t *msp, uint32_t *reset)
{
    uint32_t base;
    const uint8_t *img;

    if ((msp == 0) || (reset == 0))
    {
        return;
    }

    if ((slot != APP_SLOT_A) && (slot != APP_SLOT_B))
    {
        *msp = 0U;
        *reset = 0U;
        return;
    }

    base = slot_base(slot);
    img = (const uint8_t *)(uintptr_t)base;

    memcpy(msp, img, 4U);
    memcpy(reset, img + 4U, 4U);
}

boot_app_check_t boot_app_check_slot(uint8_t slot,
                                     uint32_t image_size,
                                     uint32_t expected_crc32)
{
    uint32_t base;
    uint32_t max_size;
    uint32_t msp;
    uint32_t reset;
    uint32_t crc;
    const uint8_t *img;

    if ((slot != APP_SLOT_A) && (slot != APP_SLOT_B))
    {
        return BOOT_APP_ERR_SLOT;
    }

    base = slot_base(slot);
    max_size = slot_size(slot);

    if ((image_size == 0U) || (image_size > max_size))
    {
        return BOOT_APP_ERR_SIZE;
    }

    img = (const uint8_t *)(uintptr_t)base;

    memcpy(&msp, img, 4U);
    memcpy(&reset, img + 4U, 4U);

    if ((msp <= BOOT_SRAM_BASE) ||
        (msp > BOOT_SRAM_END) ||
        ((msp & 7U) != 0U))
    {
        return BOOT_APP_ERR_MSP;
    }

    if (((reset & 1U) == 0U) ||
        (reset < base) ||
        (reset >= (base + image_size)))
    {
        return BOOT_APP_ERR_RESET;
    }

    crc = boot_crc32_iso_hdlc(img, image_size);
    if (crc != expected_crc32)
    {
        return BOOT_APP_ERR_CRC;
    }

    return BOOT_APP_OK;
}

const char *boot_app_check_text(boot_app_check_t result)
{
    switch (result)
    {
    case BOOT_APP_OK:
        return "PASS";
    case BOOT_APP_ERR_SLOT:
        return "bad slot";
    case BOOT_APP_ERR_SIZE:
        return "bad size";
    case BOOT_APP_ERR_MSP:
        return "MSP out of SRAM or unaligned";
    case BOOT_APP_ERR_RESET:
        return "Reset_Handler out of image or no Thumb bit";
    case BOOT_APP_ERR_CRC:
        return "CRC32 mismatch";
    default:
        return "unknown";
    }
}