#ifndef __AT24C02_H
#define __AT24C02_H

#include "stm32f4xx_hal.h"

#define AT24C02_ADDR            0xA0U
#define AT24C02_PAGE_SIZE       8U
#define AT24C02_SIZE            256U
#define AT24C02_TIMEOUT         100U
#define AT24C02_WRITE_TIMEOUT   20U

HAL_StatusTypeDef at24c02_init(I2C_HandleTypeDef *hi2c);
HAL_StatusTypeDef at24c02_wait_ready(uint32_t timeout_ms);

HAL_StatusTypeDef at24c02_read(uint8_t addr, void *buf, uint16_t len);
HAL_StatusTypeDef at24c02_write(uint8_t addr, const void *buf, uint16_t len);

HAL_StatusTypeDef at24c02_read_byte(uint8_t addr, uint8_t *val);
HAL_StatusTypeDef at24c02_write_byte(uint8_t addr, uint8_t val);

#endif /* __AT24C02_H */