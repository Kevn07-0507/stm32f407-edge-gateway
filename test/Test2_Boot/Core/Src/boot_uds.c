#include "boot_uds.h"
#include "boot_layout.h"
#include "boot_metadata.h"
#include "boot_flash.h"
#include "boot_crc32.h"
#include <stdio.h>

/* 当前诊断会话，默认是默认会话 0x01 */
static uint8_t s_uds_session = BOOT_UDS_SESSION_DEFAULT;

/* 是否有待执行的 ECUReset 请求 */
static uint8_t s_uds_reset_pending = 0U;

/* 当前下载上下文，供 TransferData 使用 */
static uint8_t  s_dl_active = 0U;
static uint8_t  s_dl_target_slot = APP_SLOT_NONE;
static uint32_t s_dl_target_addr = 0U;
static uint32_t s_dl_size = 0U;
static uint32_t s_dl_max_block = 0U;
static uint32_t s_dl_received = 0U;
static uint8_t  s_dl_expected_seq = 1U;

/* 函数：boot_uds_negative
 * 作用：构造 UDS 负响应 7F <SID> <NRC>。
 * 输入：
 *   sid          - 原始请求的服务 ID
 *   nrc          - 负响应码 NRC
 *   resp         - 响应输出缓冲区
 *   resp_max_len - 响应缓冲区最大长度
 * 输出/返回值：
 *   3 - 构造成功，resp 中为 7F SID NRC
 *   0 - 缓冲区为空或容量不足
 */
static uint16_t boot_uds_negative(uint8_t sid,
                                  uint8_t nrc,
                                  uint8_t *resp,
                                  uint16_t resp_max_len)
{
    if ((resp == 0) || (resp_max_len < 3U))
    {
        return 0U;
    }

    resp[0] = BOOT_UDS_SID_NEGATIVE_RESPONSE;
    resp[1] = sid;
    resp[2] = nrc;
    return 3U;
}

/* 函数：boot_uds_read_be
 * 作用：把大端字节数组转换为 32 位无符号整数。
 * 输入：
 *   data - 大端字节指针
 *   len  - 字节数（1~4）
 * 输出/返回值：转换后的数值
 */
static uint32_t boot_uds_read_be(const uint8_t *data, uint8_t len)
{
    uint32_t value = 0U;
    uint8_t i;

    for (i = 0U; i < len; ++i)
    {
        value = (value << 8) | (uint32_t)data[i];
    }

    return value;
}

/* 函数：boot_uds_init
 * 作用：初始化 UDS 模块状态，把当前会话设为默认会话，
 *       清除复位请求和下载上下文。
 * 输入：无
 * 输出/返回值：无
 */
void boot_uds_init(void)
{
    s_uds_session = BOOT_UDS_SESSION_DEFAULT;
    s_uds_reset_pending = 0U;

    s_dl_active = 0U;
    s_dl_target_slot = APP_SLOT_NONE;
    s_dl_target_addr = 0U;
    s_dl_size = 0U;
    s_dl_max_block = 0U;
    s_dl_received = 0U;
    s_dl_expected_seq = 1U;
}

/* 函数：boot_uds_get_session
 * 作用：返回当前诊断会话类型。
 * 输入：无
 * 输出/返回值：当前会话值（0x01/0x02/0x03）
 */
uint8_t boot_uds_get_session(void)
{
    return s_uds_session;
}

/* 函数：boot_uds_take_reset_request
 * 作用：检查并取走 ECUReset 请求标志。
 * 输入：无
 * 输出/返回值：
 *   1 - 有复位请求，同时清除标志
 *   0 - 当前没有复位请求
 */
int boot_uds_take_reset_request(void)
{
    if (s_uds_reset_pending != 0U)
    {
        s_uds_reset_pending = 0U;
        return 1;
    }

    return 0;
}

/* 函数：boot_uds_process
 * 作用：解析一条完整的 UDS 请求并生成响应。
 *       当前支持：
 *       0x10 DiagnosticSessionControl；
 *       0x11 ECUReset；
 *       0x34 RequestDownload；
 *       0x36 TransferData；
 *       0x3E TesterPresent；
 *       未知服务返回 0x11 负响应。
 * 输入：
 *   req          - ISO-TP 拼出的完整 UDS 请求数据
 *   req_len      - 请求有效长度
 *   resp         - 响应输出缓冲区
 *   resp_max_len - 响应缓冲区最大长度
 * 输出/返回值：
 *   响应字节数；0 表示不需要回复（如 suppress 位被置位）
 */
uint16_t boot_uds_process(const uint8_t *req,
                          uint16_t req_len,
                          uint8_t *resp,
                          uint16_t resp_max_len)
{
    uint8_t sid;
    uint8_t sub;
    uint8_t suppress;
    uint8_t dfi;
    uint8_t alfid;
    uint8_t addr_len;
    uint8_t size_len;
    uint8_t target_slot;
    uint8_t target_sector;
    HAL_StatusTypeDef flash_st;
    uint32_t target_addr;
    uint32_t target_size;
    uint32_t slot_addr;
    uint32_t slot_capacity;
    uint32_t expected_crc;
    uint32_t actual_crc;
    uint16_t data_len;
    uint16_t i;
    boot_meta_scan_t scan;
    boot_meta_t next_meta;

    if ((req == 0) || (resp == 0) || (req_len == 0U))
    {
        return 0U;
    }

    sid = req[0];

    if (sid == BOOT_UDS_SID_DIAG_SESSION_CTRL)
    {
        if (req_len != 2U)
        {
            return boot_uds_negative(
                sid,
                BOOT_UDS_NRC_INCORRECT_LENGTH_OR_FORMAT,
                resp,
                resp_max_len);
        }

        sub = (uint8_t)(req[1] & 0x7FU);
        suppress = (uint8_t)(req[1] & 0x80U);

        if ((sub < BOOT_UDS_SESSION_DEFAULT) ||
            (sub > BOOT_UDS_SESSION_EXTENDED))
        {
            return boot_uds_negative(
                sid,
                BOOT_UDS_NRC_SUBFUNCTION_NOT_SUPPORTED,
                resp,
                resp_max_len);
        }

        s_uds_session = sub;

        if (suppress != 0U)
        {
            return 0U;
        }

        if (resp_max_len < 6U)
        {
            return 0U;
        }

        /* 正响应：50 <sub> 00 32 01 F4 */
        resp[0] = 0x50U;
        resp[1] = sub;
        resp[2] = 0x00U;
        resp[3] = 0x32U;
        resp[4] = 0x01U;
        resp[5] = 0xF4U;
        return 6U;
    }

    if (sid == BOOT_UDS_SID_ECU_RESET)
    {
        if (req_len != 2U)
        {
            return boot_uds_negative(
                sid,
                BOOT_UDS_NRC_INCORRECT_LENGTH_OR_FORMAT,
                resp,
                resp_max_len);
        }

        sub = (uint8_t)(req[1] & 0x7FU);
        suppress = (uint8_t)(req[1] & 0x80U);

        if ((sub != BOOT_UDS_RESET_HARD) &&
            (sub != BOOT_UDS_RESET_SOFT))
        {
            return boot_uds_negative(
                sid,
                BOOT_UDS_NRC_SUBFUNCTION_NOT_SUPPORTED,
                resp,
                resp_max_len);
        }

        s_uds_reset_pending = 1U;

        if (suppress != 0U)
        {
            return 0U;
        }

        if (resp_max_len < 2U)
        {
            return 0U;
        }

        /* 正响应：51 <sub> */
        resp[0] = 0x51U;
        resp[1] = sub;
        return 2U;
    }

    if (sid == BOOT_UDS_SID_REQUEST_DOWNLOAD)
    {
        /* 1. 必须已经进入编程会话 */
        if (s_uds_session != BOOT_UDS_SESSION_PROGRAMMING)
        {
            return boot_uds_negative(
                sid,
                BOOT_UDS_NRC_SERVICE_NOT_SUPPORTED_IN_ACTIVE_SESSION,
                resp,
                resp_max_len);
        }

        /* 2. 至少要有 SID、DFI、ALFID 三个字节 */
        if (req_len < 3U)
        {
            return boot_uds_negative(
                sid,
                BOOT_UDS_NRC_INCORRECT_LENGTH_OR_FORMAT,
                resp,
                resp_max_len);
        }

        dfi = req[1];
        alfid = req[2];
        addr_len = (uint8_t)(alfid & 0x0FU);
        size_len = (uint8_t)((alfid >> 4) & 0x0FU);

        /* 3. 当前只支持不压缩不加密，地址/长度各占 1~4 字节 */
        if ((dfi != 0U) ||
            (addr_len < 1U) || (addr_len > 4U) ||
            (size_len < 1U) || (size_len > 4U))
        {
            return boot_uds_negative(
                sid,
                BOOT_UDS_NRC_REQUEST_OUT_OF_RANGE,
                resp,
                resp_max_len);
        }

        /* 4. 检查实际请求长度是否与 ALFID 声明一致 */
        if (req_len != (uint16_t)(3U + addr_len + size_len))
        {
            return boot_uds_negative(
                sid,
                BOOT_UDS_NRC_INCORRECT_LENGTH_OR_FORMAT,
                resp,
                resp_max_len);
        }

        /* 5. 大端解析目标地址和目标长度 */
        target_addr = boot_uds_read_be(&req[3], addr_len);
        target_size = boot_uds_read_be(&req[3U + addr_len], size_len);

        if (target_size == 0U)
        {
            return boot_uds_negative(
                sid,
                BOOT_UDS_NRC_REQUEST_OUT_OF_RANGE,
                resp,
                resp_max_len);
        }

        /* 6. 读取元数据，确定当前活动槽 */
        boot_meta_scan(&scan);
        if (scan.found == 0U)
        {
            return boot_uds_negative(
                sid,
                BOOT_UDS_NRC_CONDITIONS_NOT_CORRECT,
                resp,
                resp_max_len);
        }

        /* 只允许下载到非活动槽 */
        if (scan.meta.active_slot == APP_SLOT_A)
        {
            target_slot = APP_SLOT_B;
            slot_addr = APP_B_ADDR;
            slot_capacity = APP_B_SIZE;
            target_sector = APP_B_SECTOR;
        }
        else if (scan.meta.active_slot == APP_SLOT_B)
        {
            target_slot = APP_SLOT_A;
            slot_addr = APP_A_ADDR;
            slot_capacity = APP_A_SIZE;
            target_sector = APP_A_SECTOR;
        }
        else
        {
            return boot_uds_negative(
                sid,
                BOOT_UDS_NRC_CONDITIONS_NOT_CORRECT,
                resp,
                resp_max_len);
        }

        /* 7. 地址必须等于非活动槽起始地址，长度不能超过槽容量 */
        if ((target_addr != slot_addr) ||
            (target_size > slot_capacity))
        {
            return boot_uds_negative(
                sid,
                BOOT_UDS_NRC_REQUEST_OUT_OF_RANGE,
                resp,
                resp_max_len);
        }

        /* 8. 校验全部通过后才擦除非活动槽 */
        flash_st = boot_flash_erase_sector((uint32_t)target_sector);
        if (flash_st != HAL_OK)
        {
            printf("UDS 34: erase slot %c FAIL\r\n",
                   (target_slot == APP_SLOT_A) ? 'A' : 'B');

            return boot_uds_negative(
                sid,
                BOOT_UDS_NRC_GENERAL_PROGRAMMING_FAILURE,
                resp,
                resp_max_len);
        }

        printf("UDS 34: erase slot %c OK\r\n",
               (target_slot == APP_SLOT_A) ? 'A' : 'B');

        /* 9. 保存下载上下文，下一步 TransferData 使用 */
        s_dl_active = 1U;
        s_dl_target_slot = target_slot;
        s_dl_target_addr = target_addr;
        s_dl_size = target_size;
        s_dl_max_block = BOOT_UDS_MAX_BLOCK_DATA;
        s_dl_received = 0U;
        s_dl_expected_seq = 1U;

        printf("UDS 34: target=%c addr=0x%08lX size=%lu max_block=%lu\r\n",
               (target_slot == APP_SLOT_A) ? 'A' : 'B',
               (unsigned long)target_addr,
               (unsigned long)target_size,
               (unsigned long)s_dl_max_block);

        if (resp_max_len < 4U)
        {
            return 0U;
        }

        /* 9. 正响应：74 20 01 00（LFI=0x20，maxBlock=0x0100=256） */
        resp[0] = 0x74U;
        resp[1] = 0x20U;
        resp[2] = (uint8_t)((s_dl_max_block >> 8) & 0xFFU);
        resp[3] = (uint8_t)(s_dl_max_block & 0xFFU);
        return 4U;
    }

    if (sid == BOOT_UDS_SID_TRANSFER_DATA)
    {
        /* 1. 必须已经进入编程会话 */
        if (s_uds_session != BOOT_UDS_SESSION_PROGRAMMING)
        {
            return boot_uds_negative(
                sid,
                BOOT_UDS_NRC_SERVICE_NOT_SUPPORTED_IN_ACTIVE_SESSION,
                resp,
                resp_max_len);
        }

        /* 2. 必须已经执行过 RequestDownload */
        if (s_dl_active == 0U)
        {
            return boot_uds_negative(
                sid,
                BOOT_UDS_NRC_REQUEST_SEQUENCE_ERROR,
                resp,
                resp_max_len);
        }

        /* 3. 至少包含 SID、块序号和 1 字节数据 */
        if (req_len < 3U)
        {
            return boot_uds_negative(
                sid,
                BOOT_UDS_NRC_INCORRECT_LENGTH_OR_FORMAT,
                resp,
                resp_max_len);
        }

        data_len = (uint16_t)(req_len - 2U);

        /* 4. 本块数据长度不能超过 RequestDownload 声明的最大块大小 */
        if ((uint16_t)data_len > (uint16_t)s_dl_max_block)
        {
            return boot_uds_negative(
                sid,
                BOOT_UDS_NRC_INCORRECT_LENGTH_OR_FORMAT,
                resp,
                resp_max_len);
        }

        /* 5. 检查块序号是否连续 */
        if (req[1] != s_dl_expected_seq)
        {
            return boot_uds_negative(
                sid,
                BOOT_UDS_NRC_WRONG_BLOCK_SEQUENCE_COUNTER,
                resp,
                resp_max_len);
        }

        /* 6. 累计长度不能超过 RequestDownload 声明的总长度 */
        if ((s_dl_received > s_dl_size) ||
            ((uint32_t)data_len > (s_dl_size - s_dl_received)))
        {
            return boot_uds_negative(
                sid,
                BOOT_UDS_NRC_REQUEST_OUT_OF_RANGE,
                resp,
                resp_max_len);
        }

        /* 7. 把本块数据写入目标槽对应地址 */
        flash_st = boot_flash_program_bytes(
            (uint32_t)(s_dl_target_addr + s_dl_received),
            &req[2],
            (uint32_t)data_len);

        if (flash_st != HAL_OK)
        {
            printf("UDS 36: program FAIL addr=0x%08lX len=%u\r\n",
                   (unsigned long)(s_dl_target_addr + s_dl_received),
                   (unsigned)data_len);

            s_dl_active = 0U;

            return boot_uds_negative(
                sid,
                BOOT_UDS_NRC_GENERAL_PROGRAMMING_FAILURE,
                resp,
                resp_max_len);
        }

        printf("UDS 36: write addr=0x%08lX len=%u\r\n",
               (unsigned long)(s_dl_target_addr + s_dl_received),
               (unsigned)data_len);

        /* 8. 更新接收状态 */
        s_dl_received = (uint32_t)(s_dl_received + (uint32_t)data_len);
        s_dl_expected_seq = (uint8_t)(req[1] + 1U);

        /* 打印本块信息，最多显示前 8 个数据字节 */
        printf("UDS 36: seq=%u len=%u total=%lu/%lu data=",
               (unsigned)req[1],
               (unsigned)data_len,
               (unsigned long)s_dl_received,
               (unsigned long)s_dl_size);

        for (i = 0U; (i < data_len) && (i < 8U); ++i)
        {
            printf("%02X ", (unsigned)req[2U + i]);
        }
        if (data_len > 8U)
        {
            printf("...");
        }
        printf("\r\n");

        if (resp_max_len < 2U)
        {
            return 0U;
        }

        /* 8. 正响应：76 <BlockSequenceCounter> */
        resp[0] = 0x76U;
        resp[1] = req[1];
        return 2U;
    }

    if (sid == BOOT_UDS_SID_REQUEST_TRANSFER_EXIT)
    {
        /* 1. 必须已经进入编程会话 */
        if (s_uds_session != BOOT_UDS_SESSION_PROGRAMMING)
        {
            return boot_uds_negative(
                sid,
                BOOT_UDS_NRC_SERVICE_NOT_SUPPORTED_IN_ACTIVE_SESSION,
                resp,
                resp_max_len);
        }

        /* 2. 必须已经执行过 RequestDownload 且正在传输 */
        if (s_dl_active == 0U)
        {
            return boot_uds_negative(
                sid,
                BOOT_UDS_NRC_REQUEST_SEQUENCE_ERROR,
                resp,
                resp_max_len);
        }

        /* 3. 37 + 4 字节 CRC32（大端），共 5 字节 */
        if (req_len != 5U)
        {
            return boot_uds_negative(
                sid,
                BOOT_UDS_NRC_INCORRECT_LENGTH_OR_FORMAT,
                resp,
                resp_max_len);
        }

        /* 4. 必须已经收齐 RequestDownload 声明的总长度 */
        if (s_dl_received != s_dl_size)
        {
            return boot_uds_negative(
                sid,
                BOOT_UDS_NRC_REQUEST_SEQUENCE_ERROR,
                resp,
                resp_max_len);
        }

        /* 5. 解析上位机给的期望 CRC32 */
        expected_crc = boot_uds_read_be(&req[1], 4U);

        /* 6. 从目标 Flash 读回整包，计算实际 CRC32 */
        actual_crc = boot_crc32_iso_hdlc(
            (const uint8_t *)(uintptr_t)s_dl_target_addr,
            s_dl_size);

        if (actual_crc != expected_crc)
        {
            printf("UDS 37: CRC mismatch flash=0x%08lX expected=0x%08lX\r\n",
                   (unsigned long)actual_crc,
                   (unsigned long)expected_crc);

            s_dl_active = 0U;

            return boot_uds_negative(
                sid,
                BOOT_UDS_NRC_GENERAL_PROGRAMMING_FAILURE,
                resp,
                resp_max_len);
        }

        /* 7. CRC 正确后追加 PENDING 元数据 */
        boot_meta_scan(&scan);
        if ((scan.found == 0U) ||
            (scan.meta.active_slot == s_dl_target_slot))
        {
            printf("UDS 37: metadata scan/active check FAIL\r\n");
            return boot_uds_negative(
                sid,
                BOOT_UDS_NRC_CONDITIONS_NOT_CORRECT,
                resp,
                resp_max_len);
        }

        next_meta = scan.meta;
        next_meta.seq           = scan.meta.seq + 1U;
        next_meta.state         = BOOT_STATE_PENDING;
        next_meta.pending_slot  = s_dl_target_slot;
        next_meta.pending_size  = s_dl_size;
        next_meta.pending_crc32 = expected_crc;

        if (boot_meta_write(&next_meta) != HAL_OK)
        {
            printf("UDS 37: write PENDING metadata FAIL\r\n");
            return boot_uds_negative(
                sid,
                BOOT_UDS_NRC_GENERAL_PROGRAMMING_FAILURE,
                resp,
                resp_max_len);
        }

        printf("UDS 37: PENDING metadata seq=%lu -> OK\r\n",
               (unsigned long)next_meta.seq);

        /* 8. 关闭下载上下文并返回 77 */
        s_dl_active = 0U;

        printf("UDS 37: received=%lu/%lu flash_crc=0x%08lX expected=0x%08lX exit OK\r\n",
               (unsigned long)s_dl_received,
               (unsigned long)s_dl_size,
               (unsigned long)actual_crc,
               (unsigned long)expected_crc);

        if (resp_max_len < 1U)
        {
            return 0U;
        }

        resp[0] = 0x77U;
        return 1U;
    }

    if (sid == BOOT_UDS_SID_TESTER_PRESENT)
    {
        if (req_len != 2U)
        {
            return boot_uds_negative(
                sid,
                BOOT_UDS_NRC_INCORRECT_LENGTH_OR_FORMAT,
                resp,
                resp_max_len);
        }

        sub = (uint8_t)(req[1] & 0x7FU);
        suppress = (uint8_t)(req[1] & 0x80U);

        if (sub != 0U)
        {
            return boot_uds_negative(
                sid,
                BOOT_UDS_NRC_SUBFUNCTION_NOT_SUPPORTED,
                resp,
                resp_max_len);
        }

        if (suppress != 0U)
        {
            return 0U;
        }

        if (resp_max_len < 2U)
        {
            return 0U;
        }

        /* TesterPresent 正响应：7E 00 */
        resp[0] = 0x7EU;
        resp[1] = 0x00U;
        return 2U;
    }

    /* 其他服务暂不支持 */
    return boot_uds_negative(
        sid,
        BOOT_UDS_NRC_SERVICE_NOT_SUPPORTED,
        resp,
        resp_max_len);
}
