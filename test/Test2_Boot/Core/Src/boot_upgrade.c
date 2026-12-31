#include "boot_upgrade.h"
#include "boot_isotp.h"
#include "boot_uds.h"
#include "can.h"
#include <stdio.h>

#define BOOT_UPGRADE_RX_ID      0x7E0U
#define BOOT_UPGRADE_TX_ID      0x7E8U

/* 多帧接收状态和缓冲区，放在静态区避免占用微库栈空间 */
static uint8_t  s_isotp_rx_buf[BOOT_ISOTP_RX_BUF_SIZE];
static uint16_t s_isotp_total_len;
static uint16_t s_isotp_received_len;
static uint8_t  s_isotp_next_sn;
static uint8_t  s_isotp_receiving;

/* 清空多帧接收状态 */
static void boot_upgrade_isotp_reset(void)
{
    s_isotp_total_len = 0U;
    s_isotp_received_len = 0U;
    s_isotp_next_sn = 1U;
    s_isotp_receiving = 0U;
}

/* 配置 CAN2 过滤器并启动 CAN2，用于 Boot 升级模式 */
static HAL_StatusTypeDef boot_upgrade_can_start(void)
{
    CAN_FilterTypeDef filter;
    HAL_StatusTypeDef st;

    /* CAN2 使用过滤器组 14~27，这里用组 14 精确匹配标准 ID 0x7E0 */
    filter.FilterBank = 14U;
    filter.FilterMode = CAN_FILTERMODE_IDMASK;
    filter.FilterScale = CAN_FILTERSCALE_32BIT;
    filter.FilterIdHigh = (uint32_t)(BOOT_UPGRADE_RX_ID << 5);
    filter.FilterIdLow = 0U;
    filter.FilterMaskIdHigh = (uint32_t)(0x7FFU << 5);
    filter.FilterMaskIdLow = 0U;
    filter.FilterFIFOAssignment = CAN_FILTER_FIFO0;
    filter.FilterActivation = ENABLE;
    filter.SlaveStartFilterBank = 14U;

    st = HAL_CAN_ConfigFilter(&hcan2, &filter);
    if (st != HAL_OK)
    {
        return st;
    }

    return HAL_CAN_Start(&hcan2);
}

/* 发送一帧标准数据帧到 0x7E8 */
static HAL_StatusTypeDef boot_upgrade_send_can(uint8_t *data, uint32_t dlc)
{
    CAN_TxHeaderTypeDef tx;
    uint32_t mailbox = 0U;
    uint32_t start;

    /* 等待至少一个发送邮箱空闲，最多等 100 ms */
    start = HAL_GetTick();
    while (HAL_CAN_GetTxMailboxesFreeLevel(&hcan2) == 0U)
    {
        if ((HAL_GetTick() - start) >= 100U)
        {
            return HAL_TIMEOUT;
        }
    }

    tx.StdId = BOOT_UPGRADE_TX_ID;
    tx.ExtId = 0U;
    tx.IDE = CAN_ID_STD;
    tx.RTR = CAN_RTR_DATA;
    tx.DLC = dlc;
    tx.TransmitGlobalTime = DISABLE;

    if (HAL_CAN_AddTxMessage(&hcan2, &tx, data, &mailbox) != HAL_OK)
    {
        return HAL_ERROR;
    }

    /* 等待发送完成（总线收到 ACK），最多等 100 ms */
    start = HAL_GetTick();
    while (HAL_CAN_GetTxMailboxesFreeLevel(&hcan2) < 3U)
    {
        if ((HAL_GetTick() - start) >= 100U)
        {
            return HAL_TIMEOUT;
        }
    }

    return HAL_OK;
}

/*
 * 等待 PCAN 在 0x7E0 上回 Flow Control 帧。
 * 输入：
 *   *fs/*bs/*stmin - 输出解析后的流控参数
 *   timeout_ms     - 等待超时时间（毫秒）
 * 输出/返回值：
 *   1 - 收到合法 Flow Control 帧
 *   0 - 等待超时，或没有收到合法的 FC
 */
static int boot_upgrade_wait_fc(uint8_t *fs,
                                uint8_t *bs,
                                uint8_t *stmin,
                                uint32_t timeout_ms)
{
    CAN_RxHeaderTypeDef rx;
    uint8_t data[8];
    uint8_t i;
    uint32_t start;

    start = HAL_GetTick();

    while ((HAL_GetTick() - start) < timeout_ms)
    {
        if (HAL_CAN_GetRxFifoFillLevel(&hcan2, CAN_RX_FIFO0) > 0U)
        {
            if (HAL_CAN_GetRxMessage(&hcan2, CAN_RX_FIFO0, &rx, data) == HAL_OK)
            {
                /* 打印等待期间收到的原始 CAN 帧，便于排查 */
                printf("UPGRADE RX: id=0x%03lX ide=%s rtr=%s dlc=%lu data=",
                       (unsigned long)rx.StdId,
                       (rx.IDE == CAN_ID_STD) ? "STD" : "EXT",
                       (rx.RTR == CAN_RTR_DATA) ? "DATA" : "REMOTE",
                       (unsigned long)rx.DLC);

                for (i = 0U; (i < rx.DLC) && (i < 8U); ++i)
                {
                    printf("%02X ", (unsigned)data[i]);
                }
                printf("\r\n");

                /* 只接受 0x7E0 上的标准数据帧，并且必须是合法 FC */
                if ((rx.StdId == BOOT_UPGRADE_RX_ID) &&
                    (rx.IDE == CAN_ID_STD) &&
                    (rx.RTR == CAN_RTR_DATA) &&
                    (rx.DLC >= 3U) &&
                    (rx.DLC <= 8U))
                {
                    if (boot_isotp_parse_fc(data,
                                            (uint8_t)rx.DLC,
                                            fs,
                                            bs,
                                            stmin) != 0)
                    {
                        printf("ISOTP FC RX: fs=%u bs=%u stmin=%u\r\n",
                               (unsigned)*fs,
                               (unsigned)*bs,
                               (unsigned)*stmin);
                        return 1;
                    }
                }

                printf("ISOTP: waiting FC but got other frame\r\n");
            }
        }
    }

    return 0;
}

/*
 * 按 ISO-TP 发送一条完整有效数据：
 * - len <= 7：直接发 Single Frame；
 * - len > 7 ：先发 First Frame，等待对方 Flow Control，
 *             再按 BS/STmin 发送 Consecutive Frame。
 * 输入：
 *   payload - 有效数据指针
 *   len     - 有效数据长度（1~4095）
 * 输出/返回值：
 *   HAL_OK      - 发送完成
 *   HAL_ERROR   - 参数/帧构造失败或收到 OVERFLOW
 *   HAL_TIMEOUT - 等待 Flow Control 超时
 */
static HAL_StatusTypeDef boot_upgrade_send_isotp(const uint8_t *payload,
                                                 uint16_t len)
{
    uint8_t frame[8];
    uint8_t tx_len;
    uint8_t fs;
    uint8_t bs;
    uint8_t stmin;
    uint8_t sn;
    uint8_t block_count;
    uint8_t chunk_len;
    uint16_t offset;
    uint16_t remain;
    uint8_t j;

    if ((payload == 0) || (len == 0U))
    {
        return HAL_ERROR;
    }

    /* 短消息：直接用 Single Frame 发送 */
    if (len <= BOOT_ISOTP_SF_MAX_LEN)
    {
        tx_len = boot_isotp_build_sf(payload, (uint8_t)len, frame);
        if (tx_len == 0U)
        {
            return HAL_ERROR;
        }

        if (boot_upgrade_send_can(frame, tx_len) != HAL_OK)
        {
            printf("ISOTP SF TX: FAIL\r\n");
            return HAL_ERROR;
        }

        printf("ISOTP SF TX: id=0x%03lX dlc=%u data=",
               (unsigned long)BOOT_UPGRADE_TX_ID,
               (unsigned)tx_len);

        for (j = 0U; j < tx_len; ++j)
        {
            printf("%02X ", (unsigned)frame[j]);
        }
        printf("\r\n");

        return HAL_OK;
    }

    if (len > BOOT_ISOTP_MAX_MSG_LEN)
    {
        return HAL_ERROR;
    }

    /* 长消息第一步：发送 First Frame，携带总长度和前 6 个有效字节 */
    tx_len = boot_isotp_build_ff(payload, len, frame);
    if ((tx_len == 0U) ||
        (boot_upgrade_send_can(frame, tx_len) != HAL_OK))
    {
        printf("ISOTP TX FF: FAIL\r\n");
        return HAL_ERROR;
    }

    printf("ISOTP TX FF: id=0x%03lX dlc=%u total=%u data=",
           (unsigned long)BOOT_UPGRADE_TX_ID,
           (unsigned)tx_len,
           (unsigned)len);

    for (j = 0U; j < tx_len; ++j)
    {
        printf("%02X ", (unsigned)frame[j]);
    }
    printf("\r\n");

    /* 首帧已携带前 6 个字节，后续从 offset=6 开始，CF 序号从 1 开始 */
    offset = 6U;
    sn = 1U;

    while (offset < len)
    {
        /* 发送连续帧前等待对方发来 Flow Control */
        do
        {
            if (boot_upgrade_wait_fc(&fs, &bs, &stmin, 10000U) == 0)
            {
                printf("ISOTP TX: wait FC timeout\r\n");
                return HAL_TIMEOUT;
            }

            if (fs == 2U)
            {
                printf("ISOTP TX: peer overflow\r\n");
                return HAL_ERROR;
            }

            if (fs == 1U)
            {
                printf("ISOTP TX: peer wait, wait next FC\r\n");
            }
        } while (fs == 1U);

        /* fs==0 CTS：按 BS 的限制发送连续帧；BS=0 表示一次发完剩余帧 */
        block_count = 0U;

        while ((offset < len) &&
               ((bs == 0U) || (block_count < bs)))
        {
            remain = (uint16_t)(len - offset);
            chunk_len = (uint8_t)((remain > 7U) ? 7U : remain);

            tx_len = boot_isotp_build_cf(payload + offset,
                                         chunk_len,
                                         sn,
                                         frame);

            if ((tx_len == 0U) ||
                (boot_upgrade_send_can(frame, tx_len) != HAL_OK))
            {
                printf("ISOTP TX CF: FAIL\r\n");
                return HAL_ERROR;
            }

            printf("ISOTP TX CF: sn=%u data=", (unsigned)sn);
            for (j = 0U; j < chunk_len; ++j)
            {
                printf("%02X ", (unsigned)frame[1U + j]);
            }
            printf("\r\n");

            offset = (uint16_t)(offset + chunk_len);
            sn = (uint8_t)((sn + 1U) & 0x0FU);
            block_count++;

            /* 简化实现：STmin 0~127 按毫秒延时，其他编码暂不处理 */
            if ((stmin > 0U) && (stmin <= 127U) && (offset < len))
            {
                HAL_Delay((uint32_t)stmin);
            }
        }
    }

    return HAL_OK;
}

/*
 * 处理一条完整的 UDS 请求：
 * - 打印收到的 UDS 请求；
 * - 调用 boot_uds_process() 生成响应；
 * - 如果响应非空，打印响应并通过 ISO-TP 发回 0x7E8。
 * 输入：
 *   req     - 完整 UDS 请求数据
 *   req_len - 请求有效长度
 */
static void boot_upgrade_uds_response(const uint8_t *req, uint16_t req_len)
{
    uint8_t resp[BOOT_UDS_RESP_MAX_LEN];
    uint16_t resp_len;
    uint16_t i;

    printf("UDS RX: len=%u data=", (unsigned)req_len);
    for (i = 0U; i < req_len; ++i)
    {
        printf("%02X ", (unsigned)req[i]);
    }
    printf("\r\n");

    resp_len = boot_uds_process(req,
                                req_len,
                                resp,
                                BOOT_UDS_RESP_MAX_LEN);

    if (resp_len == 0U)
    {
        printf("UDS: no response (suppressed)\r\n");
    }
    else
    {
        printf("UDS TX: len=%u data=", (unsigned)resp_len);
        for (i = 0U; i < resp_len; ++i)
        {
            printf("%02X ", (unsigned)resp[i]);
        }
        printf("\r\n");

        if (boot_upgrade_send_isotp(resp, resp_len) != HAL_OK)
        {
            printf("UDS TX: ISO-TP send FAIL\r\n");
        }
    }

    /* ECUReset：等正响应发送完成后再执行软件复位 */
    if (boot_uds_take_reset_request() != 0)
    {
        printf("UDS ECU RESET: system reset\r\n");
        HAL_Delay(100U);
        NVIC_SystemReset();
    }
}

/*
 * Boot 升级等待主循环。
 *
 * 整体流程：
 * 1. 启动 CAN2，只接收标准 ID 0x7E0 的请求帧；
 * 2. 读取一帧 CAN 数据后，根据 Byte0 高 4 位的 PCI 类型分类处理：
 *    - 0（SF）：短消息，解析后交给 UDS 处理，再通过 ISO-TP 回复 0x7E8；
 *    - 1（FF）：长消息首帧，保存前 6 字节，回 CTS 流控帧；
 *    - 2（CF）：长消息连续帧，按 SN 拼接到接收缓冲区；
 *    - 3（FC）：流控帧，本循环作为接收方不需要主动处理；
 * 3. 多帧收齐后，把完整数据打印出来，并调用 boot_upgrade_uds_response()
 *    交给 UDS 处理，响应再通过 ISO-TP 自动选择单帧或多帧发回 0x7E8；
 * 4. 多帧发送时，Boot 发完 FF 后等待对方在 0x7E0 上回 FC，
 *    收到 CTS 后再发送 CF；如果收到 OVERFLOW 或超时则放弃；
 * 5. 主循环使用 HAL_GetTick() 每 500 ms 翻转 LED，
 *    不使用阻塞式 HAL_Delay，保证 CAN 接收轮询及时。
 */
void boot_upgrade_loop(void)
{
    CAN_RxHeaderTypeDef rx;                   /* 当前收到的 CAN 帧头 */
    uint8_t data[8];                          /* 当前收到的 CAN 原始 8 字节 */
    uint8_t payload[BOOT_ISOTP_SF_MAX_LEN];   /* SF 有效数据，最大 7 字节 */
    uint8_t tx_frame[8];                      /* 发送 FC 等控制帧的缓冲区 */
    uint8_t first_data[6];                    /* FF 携带的前 6 个有效字节 */
    uint8_t cf_data[7];                       /* CF 携带的最多 7 个字节 */
    uint16_t total_len;                       /* 多帧消息的总有效长度 */
    uint16_t need_len;                        /* 当前 CF 还差多少字节 */
    uint8_t payload_len;                      /* SF 有效数据长度 */
    uint8_t first_len;                        /* FF 携带的有效字节数 */
    uint8_t cf_len;                           /* CF 实际可用字节数 */
    uint8_t expected_sn;                      /* 当前期望的 CF 序号 */
    uint8_t pci_type;                         /* Byte0 高 4 位，帧类型 */
    uint8_t tx_len;                           /* 待发送帧长度 */
    uint8_t i;                                /* 原始帧打印循环变量 */
    uint8_t j;                                /* 有效数据/拷贝循环变量 */
    uint16_t k;                               /* 完整多帧数据打印循环变量 */
    uint32_t last_led;                        /* 上一次翻转 LED 的时间 */

    /* 启动 CAN2 过滤器并开始接收 */
    if (boot_upgrade_can_start() == HAL_OK)
    {
        printf("UPGRADE: CAN2 ready, wait frame\r\n");
    }
    else
    {
        printf("UPGRADE: CAN2 start FAIL\r\n");
    }

    /* 初始化多帧接收状态，并记录 LED 起始时间 */
    boot_upgrade_isotp_reset();
    boot_uds_init();
    last_led = HAL_GetTick();

    while (1)
    {
        /* 第一步：检查 CAN2 接收 FIFO0 是否有新帧 */
        if (HAL_CAN_GetRxFifoFillLevel(&hcan2, CAN_RX_FIFO0) > 0U)
        {
            /* 第二步：从 FIFO0 取出一帧原始 CAN 数据 */
            if (HAL_CAN_GetRxMessage(&hcan2, CAN_RX_FIFO0, &rx, data) == HAL_OK)
            {
                /* 多帧接收时 CF 帧数量多，逐帧打印会阻塞 UART 导致 CAN FIFO 溢出；
                 * 这里只打印非 CF 帧的原始数据，CF 在整条消息收齐后统一打印。 */
                if (!((rx.DLC >= 1U) && ((data[0] >> 4) == 2U)))
                {
                    printf("UPGRADE RX: id=0x%03lX ide=%s rtr=%s dlc=%lu data=",
                           (unsigned long)rx.StdId,
                           (rx.IDE == CAN_ID_STD) ? "STD" : "EXT",
                           (rx.RTR == CAN_RTR_DATA) ? "DATA" : "REMOTE",
                           (unsigned long)rx.DLC);

                    for (i = 0U; (i < rx.DLC) && (i < 8U); ++i)
                    {
                        printf("%02X ", (unsigned)data[i]);
                    }
                    printf("\r\n");
                }
                /* 只处理 0x7E0 的标准数据帧，且 DLC 必须在 1~8 之间 */
                if ((rx.StdId == BOOT_UPGRADE_RX_ID) &&
                    (rx.IDE == CAN_ID_STD) &&
                    (rx.RTR == CAN_RTR_DATA) &&
                    (rx.DLC >= 1U) &&
                    (rx.DLC <= 8U))
                {
                    /* 第三步：取 Byte0 高 4 位判断 ISO-TP 帧类型 */
                    pci_type = (uint8_t)(data[0] >> 4);

                    if (pci_type == 0U)
                    {
                        /*
                         * 分支 1：Single Frame（单帧）
                         * 先清空可能残留的多帧状态，再解析 1~7 字节有效数据；
                         * 解析成功后通过 boot_upgrade_send_isotp() 回显到 0x7E8。
                         */
                        boot_upgrade_isotp_reset();

                        if (boot_isotp_parse_sf(data,
                                                (uint8_t)rx.DLC,
                                                payload,
                                                &payload_len) != 0)
                        {
                            printf("ISOTP SF RX: len=%u data=",
                                   (unsigned)payload_len);

                            for (j = 0U; j < payload_len; ++j)
                            {
                                printf("%02X ", (unsigned)payload[j]);
                            }
                            printf("\r\n");

                            boot_upgrade_uds_response(payload, payload_len);
                        }
                        else
                        {
                            printf("ISOTP: not a valid single frame\r\n");
                        }
                    }
                    else if (pci_type == 1U)
                    {
                        /*
                         * 分支 2：First Frame（首帧）
                         * 解析 12 位总长度和前 6 字节数据；
                         * 总长度超过 512 字节时回 OVERFLOW 流控帧；
                         * 合法时保存数据并回 CTS（0x30）通知对方继续发 CF。
                         */
                        if (boot_isotp_parse_ff(data,
                                                (uint8_t)rx.DLC,
                                                &total_len,
                                                first_data,
                                                &first_len) == 0)
                        {
                            printf("ISOTP FF: invalid frame\r\n");
                            boot_upgrade_isotp_reset();
                        }
                        else if (total_len > BOOT_ISOTP_RX_BUF_SIZE)
                        {
                            printf("ISOTP FF: total=%u exceeds buffer=%u\r\n",
                                   (unsigned)total_len,
                                   (unsigned)BOOT_ISOTP_RX_BUF_SIZE);

                            tx_len = boot_isotp_build_fc(2U, 0U, 0U, tx_frame);
                            if ((tx_len != 0U) &&
                                (boot_upgrade_send_can(tx_frame, tx_len) == HAL_OK))
                            {
                                printf("ISOTP FC TX: id=0x%03lX dlc=%u data=",
                                       (unsigned long)BOOT_UPGRADE_TX_ID,
                                       (unsigned)tx_len);
                                for (j = 0U; j < tx_len; ++j)
                                {
                                    printf("%02X ", (unsigned)tx_frame[j]);
                                }
                                printf("\r\n");
                            }
                            else
                            {
                                printf("ISOTP FC TX: FAIL\r\n");
                            }

                            boot_upgrade_isotp_reset();
                        }
                        else
                        {
                            /* 保存 FF 携带的前 6 个有效字节 */
                            for (j = 0U; j < first_len; ++j)
                            {
                                s_isotp_rx_buf[j] = first_data[j];
                            }

                            /* 进入等待 CF 状态，下一条 CF 期望序号从 1 开始 */
                            s_isotp_total_len = total_len;
                            s_isotp_received_len = first_len;
                            s_isotp_next_sn = 1U;
                            s_isotp_receiving = 1U;

                            printf("ISOTP FF RX: total=%u first=%u data=",
                                   (unsigned)total_len,
                                   (unsigned)first_len);

                            for (j = 0U; j < first_len; ++j)
                            {
                                printf("%02X ", (unsigned)first_data[j]);
                            }
                            printf("\r\n");

                            /* 构造 CTS 流控帧：FS=0，BS=0，STmin=0 */
                            tx_len = boot_isotp_build_fc(0U, 0U, 0U, tx_frame);
                            if (tx_len != 0U)
                            {
                                /*
                                 * 先打印 FC 日志，再真正发送 FC。
                                 * 如果先发送 FC 再打印，对端收到 FC 后会立即连续发送 CF，
                                 * 而 UART 打印会阻塞 CPU，导致 CAN2 接收 FIFO0 溢出丢帧。
                                 */
                                printf("ISOTP FC TX: id=0x%03lX dlc=%u data=",
                                       (unsigned long)BOOT_UPGRADE_TX_ID,
                                       (unsigned)tx_len);
                                for (j = 0U; j < tx_len; ++j)
                                {
                                    printf("%02X ", (unsigned)tx_frame[j]);
                                }
                                printf("\r\n");

                                if (boot_upgrade_send_can(tx_frame, tx_len) != HAL_OK)
                                {
                                    printf("ISOTP FC TX: FAIL\r\n");
                                    boot_upgrade_isotp_reset();
                                }
                            }
                            else
                            {
                                printf("ISOTP FC TX: FAIL\r\n");
                                boot_upgrade_isotp_reset();
                            }
                        }
                    }
                    else if (pci_type == 2U)
                    {
                        /*
                         * 分支 3：Consecutive Frame（连续帧）
                         * 必须先收到 FF（s_isotp_receiving=1）；
                         * 解析并校验 SN，把本帧有效字节追加到 s_isotp_rx_buf；
                         * 收齐总长度后打印完整数据，并调用 send_isotp 回显多帧响应。
                         */
                        if (s_isotp_receiving == 0U)
                        {
                            printf("ISOTP CF: no active multi-frame\r\n");
                        }
                        else
                        {
                            /* 本帧期望的 SN 和还差多少字节 */
                            expected_sn = s_isotp_next_sn;
                            need_len = (uint16_t)(s_isotp_total_len -
                                                  s_isotp_received_len);
                            if (need_len > 7U)
                            {
                                need_len = 7U;
                            }

                            /* 校验 CF 类型和序号，并取出数据区 */
                            if (boot_isotp_parse_cf(data,
                                                    (uint8_t)rx.DLC,
                                                    expected_sn,
                                                    cf_data,
                                                    &cf_len) == 0)
                            {
                                printf("ISOTP CF: invalid frame/seq (expected sn=%u)\r\n",
                                       (unsigned)expected_sn);
                                boot_upgrade_isotp_reset();
                            }
                            else if ((uint16_t)cf_len < need_len)
                            {
                                /* CF 中实际可用字节不够本帧所需长度 */
                                printf("ISOTP CF: short frame (need=%u got=%u)\r\n",
                                       (unsigned)need_len,
                                       (unsigned)cf_len);
                                boot_upgrade_isotp_reset();
                            }
                            else
                            {
                                /* 把本帧需要的字节复制到多帧缓冲区尾部 */
                                for (j = 0U; j < need_len; ++j)
                                {
                                    s_isotp_rx_buf[s_isotp_received_len + j] =
                                        cf_data[j];
                                }

                                s_isotp_received_len =
                                    (uint16_t)(s_isotp_received_len + need_len);

                                /* SN 加 1，4 位序号 15 后自动回绕到 0 */
                                s_isotp_next_sn =
                                    (uint8_t)((s_isotp_next_sn + 1U) & 0x0FU);

                                /* 不逐帧打印 CF，避免 UART 阻塞导致 CAN FIFO 溢出 */
                                /* 判断整条多帧消息是否已经收齐 */
                                if (s_isotp_received_len >= s_isotp_total_len)
                                {
                                    printf("ISOTP MF RX: len=%u data=",
                                           (unsigned)s_isotp_total_len);

                                    for (k = 0U; k < s_isotp_total_len; ++k)
                                    {
                                        printf("%02X ",
                                               (unsigned)s_isotp_rx_buf[k]);
                                    }
                                    printf("\r\n");

                                    /* 多帧请求同样交给 UDS 应用层处理 */
                                    boot_upgrade_uds_response(
                                        s_isotp_rx_buf,
                                        s_isotp_total_len);


                                    boot_upgrade_isotp_reset();
                                }
                            }
                        }
                    }
                    else
                    {
                        /*
                         * 分支 4：pci_type == 3 为 Flow Control（FC）帧。
                         * 当前 Boot 主循环只作为接收方处理请求，
                         * 等待 FC 的过程在 boot_upgrade_wait_fc() 内完成，
                         * 所以这里收到 FC 属于意外帧，直接提示。
                         */
                        printf("ISOTP: unexpected frame type=%u\r\n",
                               (unsigned)pci_type);
                    }
                }
            }
        }

        /* 每 500 ms 翻转 LED，不使用阻塞式 HAL_Delay，避免影响 CAN 接收 */
        if ((HAL_GetTick() - last_led) >= 500U)
        {
            last_led = HAL_GetTick();
            HAL_GPIO_TogglePin(Led_R_GPIO_Port, Led_R_Pin);
        }
    }
}
