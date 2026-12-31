#ifndef __BOOT_REQUEST_H__
#define __BOOT_REQUEST_H__

#include <stdint.h>
#include "stm32f4xx_hal.h"

#define BOOT_REQUEST_MAGIC          0x42524551UL   /* ASCII "BREQ" */
#define BOOT_REQUEST_VERSION        1U
#define BOOT_REQUEST_REASON_UPGRADE 1U

typedef struct
{
    uint32_t magic;
    uint32_t version;
    uint32_t reason;
    uint32_t crc32;
} boot_request_t;

/* App writes a request; caller should then call NVIC_SystemReset(). */
void boot_request_set(uint32_t reason);

/* Boot reads and validates; if valid, returns 1 and clears the request. */
int boot_request_take(boot_request_t *out);

/* Clear the request magic. */
void boot_request_clear(void);

#endif /* __BOOT_REQUEST_H__ */
