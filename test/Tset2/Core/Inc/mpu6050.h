#ifndef __MPU6050_H
#define __MPU6050_H

#include "stm32f4xx_hal.h"

#define MPU6050_ADDR        0xD0U
#define MPU6050_WHO_AM_I    0x75U

typedef struct
{
    int16_t ax;
    int16_t ay;
    int16_t az;
    int16_t temp;
    int16_t gx;
    int16_t gy;
    int16_t gz;
} mpu6050_raw_t;

HAL_StatusTypeDef mpu6050_init(I2C_HandleTypeDef *hi2c);
HAL_StatusTypeDef mpu6050_read_raw(mpu6050_raw_t *raw);

#endif
