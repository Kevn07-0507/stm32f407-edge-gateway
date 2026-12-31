#ifndef __BOOT_UPGRADE_H__
#define __BOOT_UPGRADE_H__

/* 进入 Boot 升级等待模式：
 * CAN2 监听标准 ID 0x7E0，按 ISO-TP 单帧解析有效数据并回显到 0x7E8。
 * 本函数正常情况下不会返回。
 */
void boot_upgrade_loop(void);

#endif /* __BOOT_UPGRADE_H__ */
