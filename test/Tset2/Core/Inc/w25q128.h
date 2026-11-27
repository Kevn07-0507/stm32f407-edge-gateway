#ifndef __W25Q128_H
#define __W25Q128_H

#include "stm32f4xx_hal.h"

#define W25Q128_CS_PORT        GPIOG
#define W25Q128_CS_PIN         GPIO_PIN_6

#define W25Q128_CMD_JEDEC_ID   0x9FU
#define W25Q128_DUMMY          0xFFU

#define W25Q128_CMD_WREN       0x06U
#define W25Q128_CMD_RDSR1      0x05U
#define W25Q128_CMD_READ       0x03U
#define W25Q128_CMD_PP         0x02U
#define W25Q128_CMD_SE         0x20U

#define W25Q128_PAGE_SIZE      256U
#define W25Q128_SECTOR_SIZE    4096U

#define W25Q128_SR_BUSY        0x01U
#define W25Q128_SR_WEL         0x02U

HAL_StatusTypeDef w25q128_read_status(uint8_t *sr);
HAL_StatusTypeDef w25q128_write_enable(void);
HAL_StatusTypeDef w25q128_wait_busy(uint32_t timeout_ms);

HAL_StatusTypeDef w25q128_sector_erase(uint32_t addr);
HAL_StatusTypeDef w25q128_page_program(uint32_t addr,
                                       const uint8_t *data,
                                       uint16_t len);
HAL_StatusTypeDef w25q128_read(uint32_t addr,
                               uint8_t *buf,
                               uint16_t len);



HAL_StatusTypeDef w25q128_init(SPI_HandleTypeDef *hspi);
HAL_StatusTypeDef w25q128_set_mode(uint32_t pol, uint32_t pha);
HAL_StatusTypeDef w25q128_read_id(uint8_t id[3]);

#endif /* __W25Q128_H */