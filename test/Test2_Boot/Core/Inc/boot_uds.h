#ifndef __BOOT_UDS_H__
#define __BOOT_UDS_H__

#include <stdint.h>

/* UDS 服务 ID */
#define BOOT_UDS_SID_DIAG_SESSION_CTRL   0x10U
#define BOOT_UDS_SID_ECU_RESET           0x11U
#define BOOT_UDS_SID_REQUEST_DOWNLOAD    0x34U
#define BOOT_UDS_SID_TRANSFER_DATA       0x36U
#define BOOT_UDS_SID_REQUEST_TRANSFER_EXIT 0x37U
#define BOOT_UDS_SID_TESTER_PRESENT      0x3EU
#define BOOT_UDS_SID_NEGATIVE_RESPONSE   0x7FU

/* 负响应 NRC */
#define BOOT_UDS_NRC_SERVICE_NOT_SUPPORTED                   0x11U
#define BOOT_UDS_NRC_SUBFUNCTION_NOT_SUPPORTED               0x12U
#define BOOT_UDS_NRC_INCORRECT_LENGTH_OR_FORMAT              0x13U
#define BOOT_UDS_NRC_CONDITIONS_NOT_CORRECT                  0x22U
#define BOOT_UDS_NRC_REQUEST_SEQUENCE_ERROR                  0x24U
#define BOOT_UDS_NRC_REQUEST_OUT_OF_RANGE                    0x31U
#define BOOT_UDS_NRC_GENERAL_PROGRAMMING_FAILURE             0x72U
#define BOOT_UDS_NRC_WRONG_BLOCK_SEQUENCE_COUNTER            0x73U
#define BOOT_UDS_NRC_SERVICE_NOT_SUPPORTED_IN_ACTIVE_SESSION 0x7FU

/* 诊断会话类型 */
#define BOOT_UDS_SESSION_DEFAULT       0x01U
#define BOOT_UDS_SESSION_PROGRAMMING   0x02U
#define BOOT_UDS_SESSION_EXTENDED      0x03U

/* ECUReset 子功能 */
#define BOOT_UDS_RESET_HARD            0x01U
#define BOOT_UDS_RESET_SOFT            0x03U

/* 每次 TransferData 允许的最大固件数据字节数 */
#define BOOT_UDS_MAX_BLOCK_DATA        256U

/* UDS 响应缓冲区最大长度 */
#define BOOT_UDS_RESP_MAX_LEN          64U

/* 初始化 UDS 模块，把会话恢复为默认会话并清除复位请求/下载状态 */
void boot_uds_init(void);

/* 获取当前诊断会话 */
uint8_t boot_uds_get_session(void);

/* 检查是否有待执行的 ECUReset 请求。
 * 返回值：1=有复位请求（并清除标志），0=没有复位请求。
 */
int boot_uds_take_reset_request(void);

/* 处理一条完整的 UDS 请求，生成响应。
 * 返回值：响应长度（字节）；0 表示不回复（例如抑制正响应）。
 */
uint16_t boot_uds_process(const uint8_t *req,
                          uint16_t req_len,
                          uint8_t *resp,
                          uint16_t resp_max_len);

#endif /* __BOOT_UDS_H__ */
