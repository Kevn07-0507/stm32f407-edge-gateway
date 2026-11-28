#ifndef __PARAM_H__
#define __PARAM_H__


#include "main.h"
#include "stdio.h"
#include "string.h"


#define PARAM_MAGIC0        'P'
#define PARAM_MAGIC1        'A'
#define PARAM_MAGIC2        'R'
#define PARAM_MAGIC3        'A'

#define PARAM_VERSION       1U
#define PARAM_MAX_PAYLOAD   64U
#define PARAM_HEADER_SIZE   12U
#define PARAM_RECORD_MAX    (PARAM_HEADER_SIZE + PARAM_MAX_PAYLOAD + 2U)  /* 78 */

#define PARAM_SLOT_A_ADDR   0x001000UL
#define PARAM_SLOT_B_ADDR   0x002000UL


typedef struct
{
    uint16_t version;
    uint32_t seq;
    uint16_t len;
    uint8_t  data[PARAM_MAX_PAYLOAD];
} param_t;

typedef enum
{
    PARAM_SRC_NONE = 0,
    PARAM_SRC_A,
    PARAM_SRC_B
} param_src_t;

HAL_StatusTypeDef param_load(param_t *p, param_src_t *src);
HAL_StatusTypeDef param_save(const param_t *p);
static HAL_StatusTypeDef param_validate_record(const uint8_t *buf,
                                               uint16_t buf_len,
                                               param_t *out);


HAL_StatusTypeDef param_save(const param_t *p);
HAL_StatusTypeDef param_load(param_t *p, param_src_t *src);
static uint16_t param_build_record(const param_t *p,
                                   uint32_t seq,
                                   uint8_t *buf);





#endif