#include "mpu6050.h"
#include <stdio.h>

static I2C_HandleTypeDef *s_i2c = NULL;


static HAL_StatusTypeDef mpu6050_write_reg(uint8_t reg, uint8_t val)
{
    if (s_i2c == NULL)
    {
        return HAL_ERROR;
    }

    return HAL_I2C_Mem_Write(s_i2c, MPU6050_ADDR, reg,
                             I2C_MEMADD_SIZE_8BIT,
                             &val, 1U, 100U);
}

static HAL_StatusTypeDef mpu6050_read_regs(uint8_t reg, uint8_t *buf, uint16_t len)
{
    if ((s_i2c == NULL) || (buf == NULL) || (len == 0U))
    {
        return HAL_ERROR;
    }

    return HAL_I2C_Mem_Read(s_i2c, MPU6050_ADDR, reg,
                            I2C_MEMADD_SIZE_8BIT,
                            buf, len, 100U);
}

HAL_StatusTypeDef mpu6050_init(I2C_HandleTypeDef *hi2c)
{
    uint8_t id = 0;
    HAL_StatusTypeDef status;

    if (hi2c == NULL)
    {
        return HAL_ERROR;
    }

    s_i2c = hi2c;  /* 先让驱动知道要用哪个 I2C 外设 */

    status = mpu6050_read_regs(MPU6050_WHO_AM_I, &id, 1U);
    if (status != HAL_OK)
    {
        printf("MPU DBG: WHO_AM_I read failed, status=%d, i2c_err=0x%08lX\r\n",
               (int)status,
               (unsigned long)HAL_I2C_GetError(hi2c));
        return HAL_ERROR;
    }

    printf("MPU DBG: WHO_AM_I read OK, id=0x%02X\r\n", (unsigned int)id);

    if (id != 0x68U)
    {
        return HAL_ERROR;
    }

    if (mpu6050_write_reg(0x6B, 0x00U) != HAL_OK) return HAL_ERROR;
    if (mpu6050_write_reg(0x19, 0x09U) != HAL_OK) return HAL_ERROR;
    if (mpu6050_write_reg(0x1A, 0x06U) != HAL_OK) return HAL_ERROR;
    if (mpu6050_write_reg(0x1B, 0x18U) != HAL_OK) return HAL_ERROR;
    if (mpu6050_write_reg(0x1C, 0x00U) != HAL_OK) return HAL_ERROR;

    return HAL_OK;
}

HAL_StatusTypeDef mpu6050_read_raw(mpu6050_raw_t *raw)
{
    uint8_t buf[14];

    if (raw == NULL)
    {
        return HAL_ERROR;
    }

    if (mpu6050_read_regs(0x3B, buf, 14U) != HAL_OK)
    {
        return HAL_ERROR;
    }

    raw->ax   = (int16_t)(((uint16_t)buf[0]  << 8) | buf[1]);
    raw->ay   = (int16_t)(((uint16_t)buf[2]  << 8) | buf[3]);
    raw->az   = (int16_t)(((uint16_t)buf[4]  << 8) | buf[5]);
    raw->temp = (int16_t)(((uint16_t)buf[6]  << 8) | buf[7]);
    raw->gx   = (int16_t)(((uint16_t)buf[8]  << 8) | buf[9]);
    raw->gy   = (int16_t)(((uint16_t)buf[10] << 8) | buf[11]);
    raw->gz   = (int16_t)(((uint16_t)buf[12] << 8) | buf[13]);

    return HAL_OK;
}
