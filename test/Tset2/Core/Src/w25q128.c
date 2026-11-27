#include "w25q128.h"

static SPI_HandleTypeDef *s_spi = NULL;

HAL_StatusTypeDef w25q128_init(SPI_HandleTypeDef *hspi)
{
    if (hspi == NULL)
    {
        return HAL_ERROR;
    }

    s_spi = hspi;

    HAL_GPIO_WritePin(W25Q128_CS_PORT, W25Q128_CS_PIN, GPIO_PIN_SET);

    return HAL_OK;
}

HAL_StatusTypeDef w25q128_set_mode(uint32_t pol, uint32_t pha)
{
    if (s_spi == NULL)
    {
        return HAL_ERROR;
    }

    HAL_SPI_DeInit(s_spi);

    s_spi->Init.CLKPolarity = pol;
    s_spi->Init.CLKPhase    = pha;

    return HAL_SPI_Init(s_spi);
}

HAL_StatusTypeDef w25q128_read_id(uint8_t id[3])
{
    uint8_t tx[4] = {W25Q128_CMD_JEDEC_ID,
                     W25Q128_DUMMY,
                     W25Q128_DUMMY,
                     W25Q128_DUMMY};
    uint8_t rx[4] = {0};
    HAL_StatusTypeDef st;

    if ((s_spi == NULL) || (id == NULL))
    {
        return HAL_ERROR;
    }

    id[0] = 0;
    id[1] = 0;
    id[2] = 0;

    HAL_GPIO_WritePin(W25Q128_CS_PORT, W25Q128_CS_PIN, GPIO_PIN_RESET);

    st = HAL_SPI_TransmitReceive(s_spi, tx, rx, 4U, 100U);

    HAL_GPIO_WritePin(W25Q128_CS_PORT, W25Q128_CS_PIN, GPIO_PIN_SET);

    if (st == HAL_OK)
    {
        id[0] = rx[1];
        id[1] = rx[2];
        id[2] = rx[3];
    }

    return st;
}

HAL_StatusTypeDef w25q128_read_status(uint8_t *sr)
{
    uint8_t tx[2] = {W25Q128_CMD_RDSR1, 0xFF};
    uint8_t rx[2] = {0};
    HAL_StatusTypeDef st;

    if ((s_spi == NULL) || (sr == NULL)) return HAL_ERROR;

    HAL_GPIO_WritePin(W25Q128_CS_PORT, W25Q128_CS_PIN, GPIO_PIN_RESET);
    st = HAL_SPI_TransmitReceive(s_spi, tx, rx, 2U, 100U);
    HAL_GPIO_WritePin(W25Q128_CS_PORT, W25Q128_CS_PIN, GPIO_PIN_SET);

    if (st == HAL_OK) *sr = rx[1];
    return st;
}

HAL_StatusTypeDef w25q128_wait_busy(uint32_t timeout_ms)
{
    uint32_t start = HAL_GetTick();
    uint8_t sr = 0;
    HAL_StatusTypeDef st;

    do
    {
        st = w25q128_read_status(&sr);
        if (st != HAL_OK) return st;
        if ((sr & W25Q128_SR_BUSY) == 0U) return HAL_OK;
    }
    while ((HAL_GetTick() - start) < timeout_ms);

    return HAL_TIMEOUT;
}
                                
HAL_StatusTypeDef w25q128_write_enable(void)
{
    uint8_t cmd = W25Q128_CMD_WREN;
    HAL_StatusTypeDef st;

    if (s_spi == NULL) return HAL_ERROR;

    HAL_GPIO_WritePin(W25Q128_CS_PORT, W25Q128_CS_PIN, GPIO_PIN_RESET);
    st = HAL_SPI_Transmit(s_spi, &cmd, 1U, 100U);
    HAL_GPIO_WritePin(W25Q128_CS_PORT, W25Q128_CS_PIN, GPIO_PIN_SET);

    return st;
}


HAL_StatusTypeDef w25q128_sector_erase(uint32_t addr)
{
    uint8_t h[4];
    HAL_StatusTypeDef st;

    if (s_spi == NULL) return HAL_ERROR;
    if ((addr & (W25Q128_SECTOR_SIZE - 1U)) != 0U) return HAL_ERROR;

    st = w25q128_wait_busy(500U);
    if (st != HAL_OK) return st;

    st = w25q128_write_enable();
    if (st != HAL_OK) return st;

    h[0] = W25Q128_CMD_SE;
    h[1] = (uint8_t)((addr >> 16) & 0xFFU);
    h[2] = (uint8_t)((addr >> 8)  & 0xFFU);
    h[3] = (uint8_t)( addr        & 0xFFU);

    HAL_GPIO_WritePin(W25Q128_CS_PORT, W25Q128_CS_PIN, GPIO_PIN_RESET);
    st = HAL_SPI_Transmit(s_spi, h, 4U, 100U);
    HAL_GPIO_WritePin(W25Q128_CS_PORT, W25Q128_CS_PIN, GPIO_PIN_SET);

    if (st != HAL_OK) return st;

    return w25q128_wait_busy(1000U);   /* 扇区擦除最慢约 400ms */
}

HAL_StatusTypeDef w25q128_page_program(uint32_t addr,
                                       const uint8_t *data,
                                       uint16_t len)
{
    uint8_t h[4];
    HAL_StatusTypeDef st;

    if ((s_spi == NULL) || (data == NULL) || (len == 0U)) return HAL_ERROR;
    if (len > W25Q128_PAGE_SIZE) return HAL_ERROR;
    if (((addr & 0xFFU) + len) > W25Q128_PAGE_SIZE) return HAL_ERROR;

    st = w25q128_wait_busy(500U);
    if (st != HAL_OK) return st;

    st = w25q128_write_enable();
    if (st != HAL_OK) return st;

    h[0] = W25Q128_CMD_PP;
    h[1] = (uint8_t)((addr >> 16) & 0xFFU);
    h[2] = (uint8_t)((addr >> 8)  & 0xFFU);
    h[3] = (uint8_t)( addr        & 0xFFU);

    HAL_GPIO_WritePin(W25Q128_CS_PORT, W25Q128_CS_PIN, GPIO_PIN_RESET);

    st = HAL_SPI_Transmit(s_spi, h, 4U, 100U);
    if (st == HAL_OK)
    {
        st = HAL_SPI_Transmit(s_spi, (uint8_t *)data, len, 100U);
    }

    HAL_GPIO_WritePin(W25Q128_CS_PORT, W25Q128_CS_PIN, GPIO_PIN_SET);

    if (st != HAL_OK) return st;

    return w25q128_wait_busy(100U);    /* 页编程最慢约 3ms */
}



HAL_StatusTypeDef w25q128_read(uint32_t addr, uint8_t *buf, uint16_t len)
{
    uint8_t h[4];
    HAL_StatusTypeDef st;

    if ((s_spi == NULL) || (buf == NULL) || (len == 0U)) return HAL_ERROR;

    st = w25q128_wait_busy(500U);
    if (st != HAL_OK) return st;

    h[0] = W25Q128_CMD_READ;
    h[1] = (uint8_t)((addr >> 16) & 0xFFU);
    h[2] = (uint8_t)((addr >> 8)  & 0xFFU);
    h[3] = (uint8_t)( addr        & 0xFFU);

    HAL_GPIO_WritePin(W25Q128_CS_PORT, W25Q128_CS_PIN, GPIO_PIN_RESET);

    st = HAL_SPI_Transmit(s_spi, h, 4U, 100U);
    if (st == HAL_OK)
    {
        st = HAL_SPI_Receive(s_spi, buf, len, 100U);
    }

    HAL_GPIO_WritePin(W25Q128_CS_PORT, W25Q128_CS_PIN, GPIO_PIN_SET);

    return st;
}





