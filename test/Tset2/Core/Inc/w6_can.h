#ifndef __W6_CAN_H__
#define __W6_CAN_H__

#include "stm32f4xx_hal.h"

HAL_StatusTypeDef W6_CanInit(void);
void W6_CanLoopbackTest(void);
HAL_StatusTypeDef W6_CanSendTest(void);
void W6_CanPollRx(void);
HAL_StatusTypeDef W6_CanSendFrame(uint32_t id, const uint8_t *data, uint8_t dlc);

#endif