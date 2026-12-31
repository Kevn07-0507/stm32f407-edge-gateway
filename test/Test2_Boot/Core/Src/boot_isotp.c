#include "boot_isotp.h"

/* 函数：boot_isotp_parse_sf
 * 作用：从一帧经典 CAN 数据中解析 ISO-TP 单帧（Single Frame），
 *       提取 PCI 字节中的有效长度和后面的有效数据。
 * 输入：
 *   frame   - CAN 数据区指针，至少包含 dlc 个字节
 *   dlc     - CAN 帧实际数据长度（0~8）
 *   payload - 输出缓冲区，用于存放解析出的有效数据，至少 7 字节
 *   out_len - 输出有效数据长度（1~7）
 * 输出/返回值：
 *   1 - 解析成功，payload 中为有效数据，*out_len 为有效长度
 *   0 - 解析失败：指针为空、DLC<1、不是单帧（PCI 高 4 位非 0）、
 *       长度不在 1~7 范围内，或 DLC 小于 1+有效长度
 */
int boot_isotp_parse_sf(const uint8_t *frame,
                        uint8_t dlc,
                        uint8_t *payload,
                        uint8_t *out_len)
{
    uint8_t pci_type;
    uint8_t len;
    uint8_t i;

    if ((frame == 0) || (payload == 0) || (out_len == 0))
    {
        return 0;
    }

    if (dlc < 1U)
    {
        return 0;
    }

    pci_type = (uint8_t)(frame[0] >> 4);
    len = (uint8_t)(frame[0] & 0x0FU);

    /* 单帧 SF：PCI 高 4 位必须为 0 */
    if (pci_type != 0U)
    {
        return 0;
    }

    /* 单帧有效长度范围 1~7，0 和大于 7 都非法 */
    if ((len == 0U) || (len > BOOT_ISOTP_SF_MAX_LEN))
    {
        return 0;
    }

    /* CAN 帧长度必须至少容纳 PCI 字节 + 有效数据 */
    if (dlc < (uint8_t)(1U + len))
    {
        return 0;
    }

    for (i = 0U; i < len; ++i)
    {
        payload[i] = frame[1U + i];
    }

    *out_len = len;
    return 1;
}

/* 函数：boot_isotp_build_sf
 * 作用：把 1~7 字节有效数据打包成一帧 ISO-TP 单帧（Single Frame），
 *       首字节 PCI 高 4 位为 0，低 4 位为有效数据长度，剩余字节补 0x00。
 * 输入：
 *   payload - 有效数据指针，长度由 len 指定
 *   len     - 有效数据长度，合法范围 1~7
 *   frame   - 输出缓冲区，至少 8 字节
 * 输出/返回值：
 *   8 - 打包成功，返回应发送的 CAN DLC（固定为 8）
 *   0 - 打包失败：指针为空，或 len 不在 1~7 范围内
 */
uint8_t boot_isotp_build_sf(const uint8_t *payload,
                            uint8_t len,
                            uint8_t *frame)
{
    uint8_t i;

    if ((payload == 0) || (frame == 0))
    {
        return 0U;
    }

    if ((len == 0U) || (len > BOOT_ISOTP_SF_MAX_LEN))
    {
        return 0U;
    }

    /* 先全部补 0，作为单帧后面的填充字节 */
    for (i = 0U; i < 8U; ++i)
    {
        frame[i] = 0U;
    }

    /* PCI：高 4 位 0 表示 SF，低 4 位表示有效数据长度 */
    frame[0] = len;

    for (i = 0U; i < len; ++i)
    {
        frame[1U + i] = payload[i];
    }

    return 8U;
}

/* 函数：boot_isotp_parse_ff
 * 作用：解析 ISO-TP 首帧（First Frame），提取 12 位总长度和前 6 个有效数据字节。
 * 输入：
 *   frame      - CAN 数据区指针，至少 8 字节
 *   dlc        - CAN 帧长度，首帧要求为 8
 *   total_len  - 输出总有效长度（>=8）
 *   first_data - 输出首帧携带的 6 个有效数据字节，至少 6 字节空间
 *   first_len  - 输出首帧实际携带的有效字节数（固定为 6）
 * 输出/返回值：
 *   1 - 解析成功
 *   0 - 解析失败：指针为空、DLC<8、PCI 高 4 位不是 1、或总长度小于 8
 */
int boot_isotp_parse_ff(const uint8_t *frame,
                        uint8_t dlc,
                        uint16_t *total_len,
                        uint8_t *first_data,
                        uint8_t *first_len)
{
    uint16_t len;
    uint8_t i;

    if ((frame == 0) || (total_len == 0) ||
        (first_data == 0) || (first_len == 0))
    {
        return 0;
    }

    if (dlc < 8U)
    {
        return 0;
    }

    /* 首帧 PCI 高 4 位必须为 1 */
    if ((frame[0] >> 4) != 1U)
    {
        return 0;
    }

    /* 总长度由 PCI 低 4 位（高 4 位）和 Byte1（低 8 位）组成 */
    len = (uint16_t)(((uint16_t)(frame[0] & 0x0FU) << 8) | frame[1]);

    /* 只有超过 7 字节才使用首帧 */
    if (len < 8U)
    {
        return 0;
    }

    for (i = 0U; i < 6U; ++i)
    {
        first_data[i] = frame[2U + i];
    }

    *total_len = len;
    *first_len = 6U;
    return 1;
}

/* 函数：boot_isotp_parse_cf
 * 作用：解析 ISO-TP 连续帧（Consecutive Frame），校验 PCI 类型和序号，
 *       并提取本帧携带的数据字节。
 * 输入：
 *   frame       - CAN 数据区指针
 *   dlc         - CAN 帧长度（1~8）
 *   expected_sn - 期望的连续帧序号（首帧后为 1，之后按 1..15,0.. 循环）
 *   data        - 输出数据缓冲区，至少 7 字节
 *   out_len     - 输出本帧实际可用的数据字节数（最多 7）
 * 输出/返回值：
 *   1 - 解析成功，序号匹配
 *   0 - 解析失败：指针为空、DLC 非法、不是 CF、或序号不匹配
 */
int boot_isotp_parse_cf(const uint8_t *frame,
                        uint8_t dlc,
                        uint8_t expected_sn,
                        uint8_t *data,
                        uint8_t *out_len)
{
    uint8_t sn;
    uint8_t avail;
    uint8_t i;

    if ((frame == 0) || (data == 0) || (out_len == 0))
    {
        return 0;
    }

    if ((dlc < 1U) || (dlc > 8U))
    {
        return 0;
    }

    /* 连续帧 PCI 高 4 位必须为 2 */
    if ((frame[0] >> 4) != 2U)
    {
        return 0;
    }

    /* 低 4 位是序号 SN，必须等于接收方期望的序号 */
    sn = (uint8_t)(frame[0] & 0x0FU);
    if (sn != expected_sn)
    {
        return 0;
    }

    /* 去掉 PCI 字节后，本帧剩余的最多 7 个字节就是数据 */
    avail = (uint8_t)(dlc - 1U);
    if (avail > 7U)
    {
        avail = 7U;
    }

    for (i = 0U; i < avail; ++i)
    {
        data[i] = frame[1U + i];
    }

    *out_len = avail;
    return 1;
}

/* 函数：boot_isotp_build_fc
 * 作用：构造 ISO-TP 流控帧（Flow Control），用于控制发送方继续/等待/溢出。
 * 输入：
 *   fs    - 流状态：0=CTS 继续发送，1=WAIT 等待，2=OVERFLOW 溢出/中止
 *   bs    - Block Size，0 表示后续连续帧不需要再等流控帧
 *   stmin - 连续帧最小间隔，0 表示 0 ms
 *   frame - 输出缓冲区，至少 8 字节
 * 输出/返回值：
 *   8 - 构造成功，返回 CAN DLC（固定为 8）
 *   0 - 构造失败：frame 为空或 fs 不在 0~2 范围内
 */
uint8_t boot_isotp_build_fc(uint8_t fs,
                            uint8_t bs,
                            uint8_t stmin,
                            uint8_t *frame)
{
    uint8_t i;

    if ((frame == 0) || (fs > 2U))
    {
        return 0U;
    }

    for (i = 0U; i < 8U; ++i)
    {
        frame[i] = 0U;
    }

    /* Byte0：高 4 位 3 表示 FC，低 4 位为流状态 FS */
    frame[0] = (uint8_t)(0x30U | fs);
    frame[1] = bs;
    frame[2] = stmin;

    return 8U;
}

/* 函数：boot_isotp_build_ff
 * 作用：把长度大于 7 字节的有效数据打包成 ISO-TP 首帧（First Frame），
 *       首帧携带总长度和前面 6 个有效数据字节。
 * 输入：
 *   payload   - 完整有效数据指针
 *   total_len - 总有效长度，合法范围 8~4095
 *   frame     - 输出缓冲区，至少 8 字节
 * 输出/返回值：
 *   8 - 打包成功，返回 CAN DLC（固定为 8）
 *   0 - 打包失败：指针为空，或 total_len 不在 8~4095 范围内
 */
uint8_t boot_isotp_build_ff(const uint8_t *payload,
                            uint16_t total_len,
                            uint8_t *frame)
{
    uint8_t i;

    if ((payload == 0) || (frame == 0))
    {
        return 0U;
    }

    if ((total_len < 8U) || (total_len > BOOT_ISOTP_MAX_MSG_LEN))
    {
        return 0U;
    }

    /* PCI：高 4 位 1 表示 FF，低 4 位是总长度的高 4 位 */
    frame[0] = (uint8_t)(0x10U | ((total_len >> 8) & 0x0FU));
    frame[1] = (uint8_t)(total_len & 0xFFU);

    for (i = 0U; i < 6U; ++i)
    {
        frame[2U + i] = payload[i];
    }

    return 8U;
}

/* 函数：boot_isotp_build_cf
 * 作用：把本帧的 1~7 个有效数据字节打包成 ISO-TP 连续帧（Consecutive Frame）。
 * 输入：
 *   payload - 本帧有效数据指针
 *   len     - 本帧有效数据长度，合法范围 1~7
 *   sn      - 连续帧序号，使用低 4 位（0~15）
 *   frame   - 输出缓冲区，至少 8 字节
 * 输出/返回值：
 *   8 - 打包成功，返回 CAN DLC（固定为 8）
 *   0 - 打包失败：指针为空，或 len 不在 1~7 范围内
 */
uint8_t boot_isotp_build_cf(const uint8_t *payload,
                            uint8_t len,
                            uint8_t sn,
                            uint8_t *frame)
{
    uint8_t i;

    if ((payload == 0) || (frame == 0))
    {
        return 0U;
    }

    if ((len == 0U) || (len > BOOT_ISOTP_SF_MAX_LEN))
    {
        return 0U;
    }

    for (i = 0U; i < 8U; ++i)
    {
        frame[i] = 0U;
    }

    /* PCI：高 4 位 2 表示 CF，低 4 位为序号 SN */
    frame[0] = (uint8_t)(0x20U | (sn & 0x0FU));

    for (i = 0U; i < len; ++i)
    {
        frame[1U + i] = payload[i];
    }

    return 8U;
}

/* 函数：boot_isotp_parse_fc
 * 作用：解析 ISO-TP 流控帧（Flow Control），提取流状态 FS、块大小 BS 和最小间隔 STmin。
 * 输入：
 *   frame - CAN 数据区指针
 *   dlc   - CAN 帧长度，至少 3 字节
 *   fs    - 输出流状态：0=CTS 继续发送，1=WAIT 等待，2=OVERFLOW 溢出/中止
 *   bs    - 输出 Block Size
 *   stmin - 输出连续帧最小间隔
 * 输出/返回值：
 *   1 - 解析成功
 *   0 - 解析失败：指针为空、DLC<3、不是 FC，或 FS 大于 2
 */
int boot_isotp_parse_fc(const uint8_t *frame,
                        uint8_t dlc,
                        uint8_t *fs,
                        uint8_t *bs,
                        uint8_t *stmin)
{
    uint8_t f;

    if ((frame == 0) || (fs == 0) || (bs == 0) || (stmin == 0))
    {
        return 0;
    }

    if ((dlc < 3U) || (dlc > 8U))
    {
        return 0;
    }

    /* 流控帧 PCI 高 4 位必须为 3 */
    if ((frame[0] >> 4) != 3U)
    {
        return 0;
    }

    f = (uint8_t)(frame[0] & 0x0FU);
    if (f > 2U)
    {
        return 0;
    }

    *fs = f;
    *bs = frame[1];
    *stmin = frame[2];
    return 1;
}
