#ifndef __PROTOCOL_H
#define __PROTOCOL_H

#include <stdint.h>

#define PROTO_HEAD1    0xAAU
#define PROTO_HEAD2    0x55U
#define PROTO_MIN_LEN  2U
#define PROTO_MAX_LEN  255U

void protocol_init(void);
void protocol_feed(uint8_t byte);
void protocol_feed_bytes(const uint8_t *data, uint16_t len);

uint32_t protocol_good_frames(void);
uint32_t protocol_crc_errors(void);
uint32_t protocol_len_errors(void);

void protocol_on_frame(const uint8_t *frame, uint8_t len);

#endif
