#include "protocol.h"
#include "crc16.h"

typedef enum
{
    S_AA = 0,
    S_55,
    S_LEN,
    S_BODY,
    S_CRC_H,
    S_CRC_L
} proto_state_t;

static proto_state_t s_state;
static uint8_t  s_len;
static uint16_t s_idx;
static uint8_t  s_frame[PROTO_MAX_LEN + 1U];
static uint8_t  s_crc_h;

static volatile uint32_t s_good_frames;
static volatile uint32_t s_crc_errors;
static volatile uint32_t s_len_errors;

static void protocol_reset(void)
{
    s_state = S_AA;
    s_len = 0;
    s_idx = 0;
    s_crc_h = 0;
}

void protocol_init(void)
{
    s_good_frames = 0;
    s_crc_errors = 0;
    s_len_errors = 0;
    protocol_reset();
}

void protocol_feed(uint8_t byte)
{
    switch (s_state)
    {
    case S_AA:
        if (byte == PROTO_HEAD1)
            s_state = S_55;
        break;

    case S_55:
        if (byte == PROTO_HEAD2)
            s_state = S_LEN;
        else if (byte != PROTO_HEAD1)
            s_state = S_AA;
        break;

    case S_LEN:
        if ((byte >= PROTO_MIN_LEN) && (byte <= PROTO_MAX_LEN))
        {
            s_len = byte;
            s_frame[0] = byte;
            s_idx = 1;
            s_state = S_BODY;
        }
        else
        {
            s_len_errors++;
            protocol_reset();
        }
        break;

    case S_BODY:
        s_frame[s_idx++] = byte;
        if (s_idx >= (uint16_t)(s_len + 1U))
            s_state = S_CRC_H;
        break;

    case S_CRC_H:
        s_crc_h = byte;
        s_state = S_CRC_L;
        break;

    case S_CRC_L:
    {
        uint16_t crc_rx = ((uint16_t)s_crc_h << 8) | byte;
        uint16_t crc_calc = crc16_ccitt_false(s_frame, (uint16_t)(s_len + 1U));

        if (crc_rx == crc_calc)
        {
            s_good_frames++;
            protocol_on_frame(s_frame, s_len);
        }
        else
        {
            s_crc_errors++;
        }

        protocol_reset();
        break;
    }

    default:
        protocol_reset();
        break;
    }
}

void protocol_feed_bytes(const uint8_t *data, uint16_t len)
{
    while (len--)
    {
        protocol_feed(*data++);
    }
}

uint32_t protocol_good_frames(void)
{
    return s_good_frames;
}

uint32_t protocol_crc_errors(void)
{
    return s_crc_errors;
}

uint32_t protocol_len_errors(void)
{
    return s_len_errors;
}

__weak void protocol_on_frame(const uint8_t *frame, uint8_t len)
{
    (void)frame;
    (void)len;
}
