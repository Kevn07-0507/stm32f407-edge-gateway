#ifndef __BOOT_ISOTP_H__
#define __BOOT_ISOTP_H__

#include <stdint.h>

/* ISO-TP 单帧最多携带 7 个有效数据字节 */
#define BOOT_ISOTP_SF_MAX_LEN    7U

/* 多帧接收缓冲区大小，超过此长度的首帧会回 OVERFLOW 流控帧 */
#define BOOT_ISOTP_RX_BUF_SIZE   512U

/* 12 位长度字段能表示的最大消息长度 */
#define BOOT_ISOTP_MAX_MSG_LEN   4095U

/* 从经典 CAN 帧中解析 ISO-TP 单帧（Single Frame）。
 * 返回值：1=解析成功，0=不是单帧或格式错误。
 * payload 至少需要 7 字节空间；out_len 返回有效数据长度（1~7）。
 */
int boot_isotp_parse_sf(const uint8_t *frame,
                        uint8_t dlc,
                        uint8_t *payload,
                        uint8_t *out_len);

/* 把 1~7 字节有效数据打包成 ISO-TP 单帧（Single Frame）。
 * frame 需要 8 字节空间，剩余字节补 0x00。
 * 返回值：CAN 发送长度（固定 8）；长度非法返回 0。
 */
uint8_t boot_isotp_build_sf(const uint8_t *payload,
                            uint8_t len,
                            uint8_t *frame);

/* 解析 ISO-TP 首帧（First Frame）。
 * 输入 frame/dlc，输出 12 位总长度 total_len、首帧 6 字节数据 first_data 和 first_len。
 * 返回值：1=成功，0=失败（指针为空、DLC<8、不是 FF、总长度<8）。
 */
int boot_isotp_parse_ff(const uint8_t *frame,
                        uint8_t dlc,
                        uint16_t *total_len,
                        uint8_t *first_data,
                        uint8_t *first_len);

/* 解析 ISO-TP 连续帧（Consecutive Frame）。
 * 输入 frame/dlc 和期望序号 expected_sn；
 * 输出 data（最多 7 字节）和本帧可用数据长度 out_len。
 * 返回值：1=成功，0=失败（指针为空、DLC 非法、不是 CF、序号不匹配）。
 */
int boot_isotp_parse_cf(const uint8_t *frame,
                        uint8_t dlc,
                        uint8_t expected_sn,
                        uint8_t *data,
                        uint8_t *out_len);

/* 构造 ISO-TP 流控帧（Flow Control）。
 * fs：0=CTS 继续，1=WAIT，2=OVERFLOW；
 * bs：Block Size，0 表示后续不需要再发 FC；
 * stmin：连续帧最小间隔，0 表示 0 ms；
 * frame 至少 8 字节，返回固定 CAN DLC=8；参数非法返回 0。
 */
uint8_t boot_isotp_build_fc(uint8_t fs,
                            uint8_t bs,
                            uint8_t stmin,
                            uint8_t *frame);

/* 构造 ISO-TP 首帧（First Frame）。
 * total_len 必须为 8~4095；
 * frame 至少 8 字节，返回固定 CAN DLC=8；参数非法返回 0。
 */
uint8_t boot_isotp_build_ff(const uint8_t *payload,
                            uint16_t total_len,
                            uint8_t *frame);

/* 构造 ISO-TP 连续帧（Consecutive Frame）。
 * len 为 1~7，sn 为 0~15；
 * frame 至少 8 字节，返回固定 CAN DLC=8；参数非法返回 0。
 */
uint8_t boot_isotp_build_cf(const uint8_t *payload,
                            uint8_t len,
                            uint8_t sn,
                            uint8_t *frame);

/* 解析 ISO-TP 流控帧（Flow Control）。
 * 输出 fs（0~2）、bs、stmin；
 * 返回值：1=成功，0=失败（指针为空、DLC<3、不是 FC、FS 非法）。
 */
int boot_isotp_parse_fc(const uint8_t *frame,
                        uint8_t dlc,
                        uint8_t *fs,
                        uint8_t *bs,
                        uint8_t *stmin);

#endif /* __BOOT_ISOTP_H__ */
