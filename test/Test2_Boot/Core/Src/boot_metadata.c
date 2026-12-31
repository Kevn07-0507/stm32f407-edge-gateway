#include "boot_metadata.h"
#include "boot_crc32.h"
#include <string.h>
#include "boot_flash.h"

static uint16_t get_u16_be(const uint8_t *p)
{
    return (uint16_t)(((uint16_t)p[0] << 8) | (uint16_t)p[1]);
}

static uint32_t get_u32_be(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) |
           ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8)  |
           ((uint32_t)p[3]);
}

static void put_u16_be(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v >> 8);
    p[1] = (uint8_t)(v & 0xFFU);
}

static void put_u32_be(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);
    p[3] = (uint8_t)(v & 0xFFU);
}

static int record_is_blank(const uint8_t *rec)
{
    uint32_t i;

    for (i = 0U; i < BOOT_META_RECORD_SIZE; ++i)
    {
        if (rec[i] != 0xFFU)
        {
            return 0;
        }
    }
    return 1;
}

static uint32_t meta_slot_capacity(uint8_t slot)
{
    return (slot == APP_SLOT_A) ? APP_A_SIZE : APP_B_SIZE;
}

int boot_meta_record_valid(const uint8_t *rec)
{
    uint32_t magic;
    uint16_t version;
    uint16_t record_size;
    uint32_t crc_stored;
    uint32_t crc_calc;
    uint8_t  active_slot;
    uint8_t  pending_slot;
    uint8_t  state;
    uint32_t active_size;
    uint32_t pending_size;

    if (rec == 0)
    {
        return 0;
    }

    magic       = get_u32_be(&rec[0]);
    version     = get_u16_be(&rec[4]);
    record_size = get_u16_be(&rec[6]);

    if (magic != BOOT_META_MAGIC)
    {
        return 0;
    }
    if (version != BOOT_META_VERSION)
    {
        return 0;
    }
    if (record_size != BOOT_META_RECORD_SIZE)
    {
        return 0;
    }

    crc_stored = get_u32_be(&rec[44]);
    crc_calc   = boot_crc32_iso_hdlc(rec, 44U);
    if (crc_stored != crc_calc)
    {
        return 0;
    }

    active_slot  = rec[12];
    pending_slot = rec[13];
    state        = rec[14];
    active_size  = get_u32_be(&rec[16]);
    pending_size = get_u32_be(&rec[24]);

    if ((active_slot != APP_SLOT_A) && (active_slot != APP_SLOT_B))
    {
        return 0;
    }

    if ((pending_slot != APP_SLOT_A) &&
        (pending_slot != APP_SLOT_B) &&
        (pending_slot != APP_SLOT_NONE))
    {
        return 0;
    }

        if (state == BOOT_STATE_CONFIRMED)
    {
        if ((pending_slot != APP_SLOT_NONE) || (pending_size != 0U))
        {
            return 0;
        }
    }
    else
    {
        if ((pending_slot == APP_SLOT_NONE) || (pending_slot == active_slot))
        {
            return 0;
        }
        if ((pending_size < 8U) ||
            (pending_size > meta_slot_capacity(pending_slot)))
        {
            return 0;
        }
    }

    if ((active_size < 8U) ||
        (active_size > meta_slot_capacity(active_slot)))
    {
        return 0;
    }

    return 1;
}

void boot_meta_scan(boot_meta_scan_t *out)
{
    const uint8_t *base;
    uint32_t i;

    if (out == 0)
    {
        return;
    }

    out->found = 0U;
    out->record_index = 0U;
    out->next_free = BOOT_META_MAX_RECORDS;
    memset(&out->meta, 0, sizeof(out->meta));

    base = (const uint8_t *)BOOT_META_ADDR;

    for (i = 0U; i < BOOT_META_MAX_RECORDS; ++i)
    {
        const uint8_t *rec = base + (i * BOOT_META_RECORD_SIZE);

        if (record_is_blank(rec) != 0)
        {
            out->next_free = i;
            break;
        }

        if (boot_meta_record_valid(rec) != 0)
        {
            out->found = 1U;
            out->record_index = i;
            out->meta.seq           = get_u32_be(&rec[8]);
            out->meta.active_slot   = rec[12];
            out->meta.pending_slot  = rec[13];
            out->meta.state         = rec[14];
            out->meta.flags         = rec[15];
            out->meta.active_size   = get_u32_be(&rec[16]);
            out->meta.active_crc32  = get_u32_be(&rec[20]);
            out->meta.pending_size  = get_u32_be(&rec[24]);
            out->meta.pending_crc32 = get_u32_be(&rec[28]);
            out->meta.fw_version    = get_u32_be(&rec[32]);
        }
    }
}

void boot_meta_build(uint8_t *rec, const boot_meta_t *meta)
{
    uint32_t crc;

    if ((rec == 0) || (meta == 0))
    {
        return;
    }

    memset(rec, 0, BOOT_META_RECORD_SIZE);

    put_u32_be(&rec[0], BOOT_META_MAGIC);
    put_u16_be(&rec[4], BOOT_META_VERSION);
    put_u16_be(&rec[6], BOOT_META_RECORD_SIZE);
    put_u32_be(&rec[8], meta->seq);

    rec[12] = meta->active_slot;
    rec[13] = meta->pending_slot;
    rec[14] = meta->state;
    rec[15] = meta->flags;

    put_u32_be(&rec[16], meta->active_size);
    put_u32_be(&rec[20], meta->active_crc32);
    put_u32_be(&rec[24], meta->pending_size);
    put_u32_be(&rec[28], meta->pending_crc32);
    put_u32_be(&rec[32], meta->fw_version);

    /* rec[36..43] 保留为 0 */

    crc = boot_crc32_iso_hdlc(rec, 44U);
    put_u32_be(&rec[44], crc);
}

HAL_StatusTypeDef boot_meta_format(void)
{
    return boot_flash_erase_sector(BOOT_META_SECTOR);
}

HAL_StatusTypeDef boot_meta_write(const boot_meta_t *meta)
{
    boot_meta_scan_t scan;
    uint8_t rec[BOOT_META_RECORD_SIZE];
    uint32_t addr;

    if (meta == 0)
    {
        return HAL_ERROR;
    }

    boot_meta_scan(&scan);

    if (scan.next_free >= BOOT_META_MAX_RECORDS)
    {
        /* 日志满：本期不 GC，拒绝写入 */
        return HAL_ERROR;
    }

    boot_meta_build(rec, meta);
    
    if (boot_meta_record_valid(rec) == 0)
    {
        return HAL_ERROR;
    }

    addr = BOOT_META_ADDR + (scan.next_free * BOOT_META_RECORD_SIZE);

    return boot_flash_program_bytes(addr, rec, BOOT_META_RECORD_SIZE);
}
