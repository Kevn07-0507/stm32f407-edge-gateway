#include "param.h"
#include "crc16.h"
#include "w25q128.h"


static void put_u16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v & 0xFFU);
    p[1] = (uint8_t)((v >> 8) & 0xFFU);
}

static uint16_t get_u16(const uint8_t *p)
{
    return (uint16_t)(p[0] | ((uint16_t)p[1] << 8));
}


static uint32_t get_u32(const uint8_t *p)
{
    return ((uint32_t)p[0])        |
           ((uint32_t)p[1] << 8)   |
           ((uint32_t)p[2] << 16)  |
           ((uint32_t)p[3] << 24);
}


static void put_u32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v & 0xFFU);
    p[1] = (uint8_t)((v >> 8)  & 0xFFU);
    p[2] = (uint8_t)((v >> 16) & 0xFFU);
    p[3] = (uint8_t)((v >> 24) & 0xFFU);
}

static uint16_t param_build_record(const param_t *p,
                                   uint32_t seq,
                                   uint8_t *buf)
{
    uint16_t crc;
    uint16_t total;

    if ((p == NULL) || (buf == NULL))
    {
        return 0U;
    }

    if ((p->len == 0U) || (p->len > PARAM_MAX_PAYLOAD))
    {
        return 0U;
    }

    /* magic */
    buf[0] = (uint8_t)PARAM_MAGIC0;
    buf[1] = (uint8_t)PARAM_MAGIC1;
    buf[2] = (uint8_t)PARAM_MAGIC2;
    buf[3] = (uint8_t)PARAM_MAGIC3;

    /* version + seq + len */
    put_u16(&buf[4], (uint16_t)PARAM_VERSION);
    put_u32(&buf[6], seq);
    put_u16(&buf[10], p->len);

    /* data */
    memcpy(&buf[12], p->data, p->len);

    /* CRC: version + seq + len + data */
    crc = crc16_ccitt_false(&buf[4], (uint16_t)(8U + p->len));
    put_u16(&buf[12U + p->len], crc);

    total = (uint16_t)(12U + p->len + 2U);

    return total;
}
static HAL_StatusTypeDef param_validate_record(const uint8_t *buf,
                                               uint16_t buf_len,
                                               param_t *out)
{
    uint16_t version;
    uint32_t seq;
    uint16_t len;
    uint16_t total;
    uint16_t crc_calc;
    uint16_t crc_stored;

    if ((buf == NULL) || (out == NULL))
    {
        return HAL_ERROR;
    }

    /* 最小长度：12 字节头 + 2 字节 CRC */
    if (buf_len < (PARAM_HEADER_SIZE + 2U))
    {
        return HAL_ERROR;
    }

    /* magic */
    if ((buf[0] != (uint8_t)PARAM_MAGIC0) ||
        (buf[1] != (uint8_t)PARAM_MAGIC1) ||
        (buf[2] != (uint8_t)PARAM_MAGIC2) ||
        (buf[3] != (uint8_t)PARAM_MAGIC3))
    {
        return HAL_ERROR;
    }

    /* version */
    version = get_u16(&buf[4]);
    if (version != (uint16_t)PARAM_VERSION)
    {
        return HAL_ERROR;
    }

    /* len 范围 */
    len = get_u16(&buf[10]);
    if ((len == 0U) || (len > PARAM_MAX_PAYLOAD))
    {
        return HAL_ERROR;
    }

    /* 记录长度不能超过本次读取长度 */
    total = (uint16_t)(PARAM_HEADER_SIZE + len + 2U);
    if (total > buf_len)
    {
        return HAL_ERROR;
    }

    /* CRC */
    crc_calc = crc16_ccitt_false(&buf[4], (uint16_t)(8U + len));
    crc_stored = get_u16(&buf[12U + len]);

    if (crc_calc != crc_stored)
    {
        return HAL_ERROR;
    }

    /* 解析到 out */
    out->version = version;
    out->seq = get_u32(&buf[6]);
    out->len = len;

    memset(out->data, 0, sizeof(out->data));
    memcpy(out->data, &buf[12], len);

    return HAL_OK;
}
static HAL_StatusTypeDef param_read_slot(uint32_t addr, param_t *p)
{
    uint8_t buf[PARAM_RECORD_MAX];
    HAL_StatusTypeDef st;

    if (p == NULL)
    {
        return HAL_ERROR;
    }

    st = w25q128_read(addr, buf, sizeof(buf));
    if (st != HAL_OK)
    {
        return st;
    }

    return param_validate_record(buf, sizeof(buf), p);
}

HAL_StatusTypeDef param_load(param_t *p, param_src_t *src)
{
    param_t a;
    param_t b;
    HAL_StatusTypeDef sa;
    HAL_StatusTypeDef sb;

    if ((p == NULL) || (src == NULL))
    {
        return HAL_ERROR;
    }

    *src = PARAM_SRC_NONE;

    sa = param_read_slot(PARAM_SLOT_A_ADDR, &a);
    sb = param_read_slot(PARAM_SLOT_B_ADDR, &b);

    if ((sa == HAL_OK) && (sb == HAL_OK))
    {
        /* 用有符号差值，处理 seq 回绕 */
        if ((int32_t)(a.seq - b.seq) > 0)
        {
            *p = a;
            *src = PARAM_SRC_A;
        }
        else
        {
            *p = b;
            *src = PARAM_SRC_B;
        }
        return HAL_OK;
    }

    if (sa == HAL_OK)
    {
        *p = a;
        *src = PARAM_SRC_A;
        return HAL_OK;
    }

    if (sb == HAL_OK)
    {
        *p = b;
        *src = PARAM_SRC_B;
        return HAL_OK;
    }

    return HAL_ERROR;
}

HAL_StatusTypeDef param_save(const param_t *p)
{
    param_t a;
    param_t b;
    param_t verify;
    uint8_t record[PARAM_RECORD_MAX];
    HAL_StatusTypeDef sa;
    HAL_StatusTypeDef sb;
    HAL_StatusTypeDef st;
    uint32_t seq;
    uint32_t target;
    uint16_t len;

    if (p == NULL)
    {
        return HAL_ERROR;
    }

    if ((p->len == 0U) || (p->len > PARAM_MAX_PAYLOAD))
    {
        return HAL_ERROR;
    }

    sa = param_read_slot(PARAM_SLOT_A_ADDR, &a);
    sb = param_read_slot(PARAM_SLOT_B_ADDR, &b);

    if ((sa == HAL_OK) && (sb == HAL_OK))
    {
        if ((int32_t)(a.seq - b.seq) > 0)
        {
            /* A 更新，目标写 B */
            seq    = a.seq + 1U;
            target = PARAM_SLOT_B_ADDR;
        }
        else
        {
            /* B 更新，目标写 A */
            seq    = b.seq + 1U;
            target = PARAM_SLOT_A_ADDR;
        }
    }
    else if (sa == HAL_OK)
    {
        /* 只有 A 有效，目标写 B */
        seq    = a.seq + 1U;
        target = PARAM_SLOT_B_ADDR;
    }
    else if (sb == HAL_OK)
    {
        /* 只有 B 有效，目标写 A */
        seq    = b.seq + 1U;
        target = PARAM_SLOT_A_ADDR;
    }
    else
    {
        /* 都无效，第一次保存 */
        seq    = 1U;
        target = PARAM_SLOT_A_ADDR;
    }

    len = param_build_record(p, seq, record);
    if (len == 0U)
    {
        return HAL_ERROR;
    }

    st = w25q128_sector_erase(target);
    if (st != HAL_OK)
    {
        return st;
    }

    st = w25q128_page_program(target, record, len);
    if (st != HAL_OK)
    {
        return st;
    }

    /* 回读校验 */
    memset(record, 0, sizeof(record));
    st = w25q128_read(target, record, sizeof(record));
    if (st != HAL_OK)
    {
        return st;
    }

    if (param_validate_record(record, sizeof(record), &verify) != HAL_OK)
    {
        return HAL_ERROR;
    }

    if ((verify.seq != seq) ||
        (verify.len != p->len) ||
        (memcmp(verify.data, p->data, p->len) != 0))
    {
        return HAL_ERROR;
    }

    return HAL_OK;
}








