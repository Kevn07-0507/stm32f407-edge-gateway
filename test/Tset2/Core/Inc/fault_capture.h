#ifndef __FAULT_CAPTURE_H__
#define __FAULT_CAPTURE_H__

#include <stdint.h>

void fault_record_capture(uint32_t *frame, uint32_t exc_return);

/* 仅用于故障测试：执行 UDF 指令触发 UsageFault -> HardFault */
void app_trigger_hardfault(void);

#endif /* __FAULT_CAPTURE_H__ */