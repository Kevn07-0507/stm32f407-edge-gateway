#include "boot_request.h"
#include "boot_crc32.h"
#include <stddef.h>

/* Backup SRAM base is 0x40024000:
 * 0x40024000 is used by fault_record;
 * 0x40024100 is reserved for boot_request.
 */
#define BOOT_REQUEST_PTR \
    ((volatile boot_request_t *)(uintptr_t)(BKPSRAM_BASE + 0x100UL))

static uint32_t boot_request_crc(const boot_request_t *req)
{
    return boot_crc32_iso_hdlc((const uint8_t *)req,
                               (uint32_t)offsetof(boot_request_t, crc32));
}

void boot_request_set(uint32_t reason)
{
    volatile boot_request_t *dst = BOOT_REQUEST_PTR;
    boot_request_t tmp;

    tmp.magic   = BOOT_REQUEST_MAGIC;
    tmp.version = BOOT_REQUEST_VERSION;
    tmp.reason  = reason;
    tmp.crc32   = boot_request_crc(&tmp);

    /* Invalidate first, then write fields and publish magic last. */
    dst->magic = 0U;
    __DSB();

    dst->version = tmp.version;
    dst->reason  = tmp.reason;
    dst->crc32   = tmp.crc32;

    __DSB();
    dst->magic = tmp.magic;
    __DSB();
}

int boot_request_take(boot_request_t *out)
{
    const volatile boot_request_t *src = BOOT_REQUEST_PTR;
    boot_request_t tmp;
    uint32_t crc;

    if (out == 0)
    {
        return 0;
    }

    tmp.magic   = src->magic;
    tmp.version = src->version;
    tmp.reason  = src->reason;
    tmp.crc32   = src->crc32;

    if ((tmp.magic != BOOT_REQUEST_MAGIC) ||
        (tmp.version != BOOT_REQUEST_VERSION))
    {
        return 0;
    }

    crc = boot_request_crc(&tmp);
    if (crc != tmp.crc32)
    {
        return 0;
    }

    *out = tmp;
    boot_request_clear();
    return 1;
}

void boot_request_clear(void)
{
    BOOT_REQUEST_PTR->magic = 0U;
    __DSB();
}
