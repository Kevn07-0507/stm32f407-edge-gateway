#include "boot_slot.h"
#include "boot_flash.h"
#include "boot_crc32.h"

static uint32_t slot_base(uint8_t slot)
{
    return (slot == APP_SLOT_A) ? APP_A_ADDR : APP_B_ADDR;
}

static uint32_t slot_capacity(uint8_t slot)
{
    return (slot == APP_SLOT_A) ? APP_A_SIZE : APP_B_SIZE;
}

static uint32_t slot_sector(uint8_t slot)
{
    return (slot == APP_SLOT_A) ? APP_A_SECTOR : APP_B_SECTOR;
}

boot_slot_result_t boot_slot_write(uint8_t target_slot,
                                   uint8_t active_slot,
                                   const uint8_t *data,
                                   uint32_t len,
                                   uint32_t expected_crc32)
{
    uint32_t base;
    uint32_t capacity;
    uint32_t sector;
    uint32_t src_crc;
    uint32_t flash_crc;
    HAL_StatusTypeDef st;

    /* 1. 目标槽必须是 A 或 B */
    if ((target_slot != APP_SLOT_A) && (target_slot != APP_SLOT_B))
    {
        return BOOT_SLOT_ERR_SLOT;
    }

    /* 2. 当前活动槽也必须是 A 或 B */
    if ((active_slot != APP_SLOT_A) && (active_slot != APP_SLOT_B))
    {
        return BOOT_SLOT_ERR_SLOT;
    }

    /* 3. 绝不允许写当前活动槽 */
    if (target_slot == active_slot)
    {
        return BOOT_SLOT_ERR_ACTIVE;
    }

    /* 4. 长度不能为 0，也不能超过目标槽容量 */
    base = slot_base(target_slot);
    capacity = slot_capacity(target_slot);
    if ((len == 0U) || (len > capacity))
    {
        return BOOT_SLOT_ERR_SIZE;
    }

    /* 5. 源数据指针不能为空 */
    if (data == 0)
    {
        return BOOT_SLOT_ERR_DATA;
    }

    /* 6. 擦除前先校验源数据 CRC32，源数据不对就不擦 Flash */
    src_crc = boot_crc32_iso_hdlc(data, len);
    if (src_crc != expected_crc32)
    {
        return BOOT_SLOT_ERR_DATA;
    }

    /* 7. 只擦除非活动槽对应扇区（B = 扇区 6） */
    sector = slot_sector(target_slot);
    st = boot_flash_erase_sector(sector);
    if (st != HAL_OK)
    {
        return BOOT_SLOT_ERR_ERASE;
    }

    /* 8. 写入目标槽；boot_flash_program_bytes 内部会逐字节读回比较 */
    st = boot_flash_program_bytes(base, data, len);
    if (st != HAL_OK)
    {
        return BOOT_SLOT_ERR_PROGRAM;
    }

    /* 9. 再对槽内整包数据读回算 CRC32，确认整包一致 */
    flash_crc = boot_crc32_iso_hdlc(
        (const uint8_t *)(uintptr_t)base, len);
    if (flash_crc != expected_crc32)
    {
        return BOOT_SLOT_ERR_VERIFY;
    }

    return BOOT_SLOT_OK;
}

const char *boot_slot_result_text(boot_slot_result_t result)
{
    switch (result)
    {
    case BOOT_SLOT_OK:
        return "OK";
    case BOOT_SLOT_ERR_SLOT:
        return "bad slot";
    case BOOT_SLOT_ERR_ACTIVE:
        return "refuse active slot";
    case BOOT_SLOT_ERR_SIZE:
        return "bad size";
    case BOOT_SLOT_ERR_DATA:
        return "source CRC mismatch";
    case BOOT_SLOT_ERR_ERASE:
        return "erase failed";
    case BOOT_SLOT_ERR_PROGRAM:
        return "program/verify failed";
    case BOOT_SLOT_ERR_VERIFY:
        return "readback CRC mismatch";
    default:
        return "unknown";
    }
}