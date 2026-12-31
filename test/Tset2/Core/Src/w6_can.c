#include "w6_can.h"
#include <stdio.h>
#include <string.h>
#include "tim.h"
#include "boot_request.h"

static CAN_HandleTypeDef s_hcan2;

void HAL_CAN_MspInit(CAN_HandleTypeDef *hcan)
{
    GPIO_InitTypeDef gpio;

    if (hcan->Instance == CAN2)
    {
        __HAL_RCC_GPIOB_CLK_ENABLE();
        __HAL_RCC_CAN1_CLK_ENABLE();
        __HAL_RCC_CAN2_CLK_ENABLE();

        gpio.Pin = GPIO_PIN_12 | GPIO_PIN_13;
        gpio.Mode = GPIO_MODE_AF_PP;
        gpio.Pull = GPIO_NOPULL;
        gpio.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
        gpio.Alternate = GPIO_AF9_CAN2;
        HAL_GPIO_Init(GPIOB, &gpio);
    }
}

HAL_StatusTypeDef W6_CanInit(void)
{
    CAN_FilterTypeDef filter;

    s_hcan2.Instance = CAN2;

    s_hcan2.Init.Prescaler = 6U;
    s_hcan2.Init.Mode = CAN_MODE_NORMAL;
    s_hcan2.Init.SyncJumpWidth = CAN_SJW_1TQ;
    s_hcan2.Init.TimeSeg1 = CAN_BS1_10TQ;
    s_hcan2.Init.TimeSeg2 = CAN_BS2_3TQ;
    s_hcan2.Init.TimeTriggeredMode = DISABLE;
    s_hcan2.Init.AutoBusOff = ENABLE;
    s_hcan2.Init.AutoWakeUp = ENABLE;
    s_hcan2.Init.AutoRetransmission = ENABLE;
    s_hcan2.Init.ReceiveFifoLocked = DISABLE;
    s_hcan2.Init.TransmitFifoPriority = DISABLE;

    if (HAL_CAN_Init(&s_hcan2) != HAL_OK)
    {
        return HAL_ERROR;
    }

    filter.FilterBank = 14U;
    filter.FilterMode = CAN_FILTERMODE_IDLIST;
    filter.FilterScale = CAN_FILTERSCALE_32BIT;
    filter.FilterIdHigh = (uint32_t)(0x123U << 5);
    filter.FilterIdLow = 0U;
    filter.FilterMaskIdHigh = (uint32_t)(0x124U << 5);
    filter.FilterMaskIdLow = 0x0000U;
    filter.FilterFIFOAssignment = CAN_FILTER_FIFO0;
    filter.FilterActivation = ENABLE;
    filter.SlaveStartFilterBank = 14U;

    if (HAL_CAN_ConfigFilter(&s_hcan2, &filter) != HAL_OK)
    {
        return HAL_ERROR;
    }

    /* Filter bank 15: exact match for standard ID 0x7E0 (boot request). */
    filter.FilterBank = 15U;
    filter.FilterMode = CAN_FILTERMODE_IDMASK;
    filter.FilterScale = CAN_FILTERSCALE_32BIT;
    filter.FilterIdHigh = (uint32_t)(0x7E0U << 5);
    filter.FilterIdLow = 0U;
    filter.FilterMaskIdHigh = (uint32_t)(0x7FFU << 5);
    filter.FilterMaskIdLow = 0U;
    filter.FilterFIFOAssignment = CAN_FILTER_FIFO0;
    filter.FilterActivation = ENABLE;
    filter.SlaveStartFilterBank = 14U;

    if (HAL_CAN_ConfigFilter(&s_hcan2, &filter) != HAL_OK)
    {
        return HAL_ERROR;
    }

    if (HAL_CAN_Start(&s_hcan2) != HAL_OK)
    {
        return HAL_ERROR;
    }

    return HAL_OK;
}

static HAL_StatusTypeDef can_send_std(uint32_t id,
                                      const uint8_t *data,
                                      uint8_t dlc,
                                      uint32_t *mailbox)
{
    CAN_TxHeaderTypeDef tx;

    tx.StdId = id;
    tx.ExtId = 0U;
    tx.IDE = CAN_ID_STD;
    tx.RTR = CAN_RTR_DATA;
    tx.DLC = dlc;
    tx.TransmitGlobalTime = DISABLE;

    return HAL_CAN_AddTxMessage(&s_hcan2, &tx, data, mailbox);
}

static uint32_t can_wait_tx_free(uint32_t timeout_ms)
{
    uint32_t start = HAL_GetTick();

    while (HAL_CAN_GetTxMailboxesFreeLevel(&s_hcan2) < 3U)
    {
        if ((HAL_GetTick() - start) >= timeout_ms)
        {
            return 0U;
        }
    }

    return 1U;
}

static uint32_t can_wait_rx(uint32_t timeout_ms)
{
    uint32_t start = HAL_GetTick();

    while (HAL_CAN_GetRxFifoFillLevel(&s_hcan2, CAN_RX_FIFO0) == 0U)
    {
        if ((HAL_GetTick() - start) >= timeout_ms)
        {
            return 0U;
        }
    }

    return 1U;
}

void W6_CanLoopbackTest(void)
{
    uint8_t tx_data[8] = {0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08};
    uint8_t rx_data[8] = {0};
    CAN_RxHeaderTypeDef rx;
    uint32_t mailbox = 0U;
    uint8_t i;

    if (can_send_std(0x123U, tx_data, 8U, &mailbox) != HAL_OK)
    {
        printf("CAN tx 0x123 failed\r\n");
        return;
    }

    if (can_wait_tx_free(100U) == 0U)
    {
        printf("CAN tx 0x123 timeout\r\n");
        return;
    }

    if (can_wait_rx(100U) == 0U)
    {
        printf("CAN rx 0x123 timeout\r\n");
        return;
    }

    if (HAL_CAN_GetRxMessage(&s_hcan2, CAN_RX_FIFO0, &rx, rx_data) != HAL_OK)
    {
        printf("CAN rx read failed\r\n");
        return;
    }

    printf("CAN rx: id=0x%03lX ide=%s rtr=%s dlc=%lu data=",
           (unsigned long)rx.StdId,
           (rx.IDE == CAN_ID_STD) ? "STD" : "EXT",
           (rx.RTR == CAN_RTR_DATA) ? "DATA" : "REMOTE",
           (unsigned long)rx.DLC);

    for (i = 0U; (i < rx.DLC) && (i < 8U); ++i)
    {
        printf("%02X ", (unsigned)rx_data[i]);
    }
    printf("\r\n");

    if ((rx.StdId == 0x123U) &&
        (rx.IDE == CAN_ID_STD) &&
        (rx.RTR == CAN_RTR_DATA) &&
        (rx.DLC == 8U) &&
        (memcmp(rx_data, tx_data, 8U) == 0))
    {
        printf("CAN loopback: PASS\r\n");
    }
    else
    {
        printf("CAN loopback: FAIL\r\n");
    }

    tx_data[0] = 0x11U;

    if (can_send_std(0x124U, tx_data, 8U, &mailbox) != HAL_OK)
    {
        printf("CAN tx 0x124 failed\r\n");
        return;
    }

    (void)can_wait_tx_free(100U);

    if (can_wait_rx(50U) != 0U)
    {
        printf("CAN filter: 0x124 received -> FAIL\r\n");
        (void)HAL_CAN_GetRxMessage(&s_hcan2, CAN_RX_FIFO0, &rx, rx_data);
    }
    else
    {
        printf("CAN filter: 0x124 rejected -> PASS\r\n");
    }
}

HAL_StatusTypeDef W6_CanSendTest(void)
{
    uint8_t data[8] = {0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08};
    uint32_t mailbox = 0U;

    if (can_send_std(0x123U, data, 8U, &mailbox) != HAL_OK)
    {
        return HAL_ERROR;
    }

    if (can_wait_tx_free(100U) == 0U)
    {
        return HAL_TIMEOUT;
    }

    return HAL_OK;
}

void W6_CanPollRx(void)
{
    CAN_RxHeaderTypeDef rx;
    uint8_t data[8];
    uint8_t i;

    while (HAL_CAN_GetRxFifoFillLevel(&s_hcan2, CAN_RX_FIFO0) > 0U)
    {
        if (HAL_CAN_GetRxMessage(&s_hcan2, CAN_RX_FIFO0, &rx, data) != HAL_OK)
        {
            return;
        }

        printf("CAN RX: id=0x%03lX ide=%s rtr=%s dlc=%lu data=",
               (unsigned long)rx.StdId,
               (rx.IDE == CAN_ID_STD) ? "STD" : "EXT",
               (rx.RTR == CAN_RTR_DATA) ? "DATA" : "REMOTE",
               (unsigned long)rx.DLC);

        for (i = 0U; (i < rx.DLC) && (i < 8U); ++i)
        {
            printf("%02X ", (unsigned)data[i]);
        }
        printf("\r\n");

        if ((rx.StdId == 0x7E0U) &&
            (rx.IDE == CAN_ID_STD) &&
            (rx.RTR == CAN_RTR_DATA) &&
            (rx.DLC == 4U) &&
            (data[0] == 0x42U) &&
            (data[1] == 0x4FU) &&
            (data[2] == 0x4FU) &&
            (data[3] == 0x54U))
        {
            printf("CAN BOOT: request received -> reset to bootloader\r\n");
            boot_request_set(BOOT_REQUEST_REASON_UPGRADE);
            NVIC_SystemReset();
        }

        if ((rx.StdId == 0x124U) &&
            (rx.IDE == CAN_ID_STD) &&
            (rx.RTR == CAN_RTR_DATA))
        {
            if (rx.DLC >= 2U)
            {
                uint16_t duty = (uint16_t)(((uint16_t)data[0] << 8) | data[1]);

                if (duty <= 1000U)
                {
                    __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, duty);
                    printf("CAN PWM: duty=%u / 1000\r\n", (unsigned)duty);
                }
                else
                {
                    printf("CAN PWM: invalid duty=%u\r\n", (unsigned)duty);
                }
            }
            else
            {
                printf("CAN PWM: bad dlc=%lu\r\n", (unsigned long)rx.DLC);
            }
        }
    }
}

HAL_StatusTypeDef W6_CanSendFrame(uint32_t id, const uint8_t *data, uint8_t dlc)
{
    uint32_t mailbox = 0U;

    if (can_send_std(id, data, dlc, &mailbox) != HAL_OK)
    {
        return HAL_ERROR;
    }

    if (can_wait_tx_free(100U) == 0U)
    {
        return HAL_TIMEOUT;
    }

    return HAL_OK;
}

