#include "at24c02.h"

static I2C_HandleTypeDef *s_i2c = NULL;

HAL_StatusTypeDef at24c02_wait_ready(uint32_t timeout_ms)
{
    uint32_t start;

    if (s_i2c == NULL)
    {
        return HAL_ERROR;
    }

    start = HAL_GetTick();

    while ((HAL_GetTick() - start) < timeout_ms)
    {
        if (HAL_I2C_IsDeviceReady(s_i2c, AT24C02_ADDR, 1U, 1U) == HAL_OK)
        {
            return HAL_OK;
        }
    }

    return HAL_TIMEOUT;
}

HAL_StatusTypeDef at24c02_init(I2C_HandleTypeDef *hi2c)
{
    if (hi2c == NULL)
    {
        return HAL_ERROR;
    }

    s_i2c = hi2c;
    return at24c02_wait_ready(50U);
}

HAL_StatusTypeDef at24c02_read(uint8_t addr, void *buf, uint16_t len)
{
    uint16_t a = (uint16_t)addr;

    if ((s_i2c == NULL) || (buf == NULL) || (len == 0U))
    {
        return HAL_ERROR;
    }

    if (((uint32_t)a + (uint32_t)len) > AT24C02_SIZE)
    {
        return HAL_ERROR;
    }

    return HAL_I2C_Mem_Read(s_i2c, AT24C02_ADDR, a,
                            I2C_MEMADD_SIZE_8BIT,
                            (uint8_t *)buf, len, AT24C02_TIMEOUT);
}

HAL_StatusTypeDef at24c02_write(uint8_t addr, const void *buf, uint16_t len)
{
    const uint8_t *p = (const uint8_t *)buf;
    uint16_t a = (uint16_t)addr;
    uint16_t room;
    uint16_t chunk;

    if ((s_i2c == NULL) || (p == NULL) || (len == 0U))
    {
        return HAL_ERROR;
    }

    if (((uint32_t)a + (uint32_t)len) > AT24C02_SIZE)
    {
        return HAL_ERROR;
    }

    while (len > 0U)
    {
        room  = AT24C02_PAGE_SIZE - (uint16_t)(a & (AT24C02_PAGE_SIZE - 1U));
        chunk = (len < room) ? len : room;

        if (HAL_I2C_Mem_Write(s_i2c, AT24C02_ADDR, a,
                              I2C_MEMADD_SIZE_8BIT,
                              (uint8_t *)p, chunk, AT24C02_TIMEOUT) != HAL_OK)
        {
            return HAL_ERROR;
        }

        if (at24c02_wait_ready(AT24C02_WRITE_TIMEOUT) != HAL_OK)
        {
            return HAL_TIMEOUT;
        }

        a   += chunk;
        p   += chunk;
        len  = (uint16_t)(len - chunk);
    }

    return HAL_OK;
}

HAL_StatusTypeDef at24c02_write_byte(uint8_t addr, uint8_t val)
{
    return at24c02_write(addr, &val, 1U);
}

HAL_StatusTypeDef at24c02_read_byte(uint8_t addr, uint8_t *val)
{
    return at24c02_read(addr, val, 1U);
}