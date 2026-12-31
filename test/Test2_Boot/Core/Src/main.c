/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "can.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdio.h>
#include "boot_metadata.h"
#include "boot_app.h"
#include "boot_jump.h"

#include "boot_slot.h"
#include "boot_crc32.h"
#include "boot_flash.h"
#include <string.h>
#include "stm32f4xx_hal_conf.h"
#include "fault_record.h"
#include "boot_request.h"
#include "boot_upgrade.h"

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define BOOT_VERSION  "v0.1"
#define BOOT_INIT_ACTIVE_SIZE   36868U
#define BOOT_INIT_ACTIVE_CRC32  0x3B142889UL

#define BOOT_SLOT_TEST_ENABLE   0

#define BOOT_META_TEST_ENABLE   0

#define BOOT_META_DIRTY_TEST_ENABLE   0

#define BOOT_PENDING_TEST_ENABLE   0

#define BOOT_FAULT_TEST_ENABLE   0

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */

#if BOOT_SLOT_TEST_ENABLE
static uint8_t s_slot_test_buf[256];
#endif

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

#if BOOT_SLOT_TEST_ENABLE
static void boot_slot_selftest(uint8_t active_slot)
{
    uint8_t target_slot;
    uint32_t i;
    uint32_t crc;
    uint32_t target_base;
    uint32_t readback_crc;
    HAL_StatusTypeDef st;
    boot_slot_result_t r;

    target_slot = (active_slot == APP_SLOT_A) ? APP_SLOT_B : APP_SLOT_A;
    target_base = (target_slot == APP_SLOT_A) ? APP_A_ADDR : APP_B_ADDR;

    for (i = 0U; i < sizeof(s_slot_test_buf); ++i)
    {
        s_slot_test_buf[i] = (uint8_t)((i * 37U + 11U) & 0xFFU);
    }
    crc = boot_crc32_iso_hdlc(s_slot_test_buf, sizeof(s_slot_test_buf));

    printf("SLOT TEST: active=%c target=%c len=%lu crc=0x%08lX\r\n",
           (active_slot == APP_SLOT_A) ? 'A' : 'B',
           (target_slot == APP_SLOT_A) ? 'A' : 'B',
           (unsigned long)sizeof(s_slot_test_buf),
           (unsigned long)crc);

    /* 1. 试图写活动槽 -> 必须拒绝 */
    r = boot_slot_write(active_slot, active_slot, s_slot_test_buf,
                        sizeof(s_slot_test_buf), crc);
    printf("SLOT TEST: target active -> %s\r\n",
           boot_slot_result_text(r));

    /* 2. 非法槽号 -> 必须拒绝 */
    r = boot_slot_write(99U, active_slot, s_slot_test_buf,
                        sizeof(s_slot_test_buf), crc);
    printf("SLOT TEST: bad slot -> %s\r\n",
           boot_slot_result_text(r));

    /* 3. 源 CRC 不一致 -> 必须拒绝 */
    r = boot_slot_write(target_slot, active_slot, s_slot_test_buf,
                        sizeof(s_slot_test_buf), crc ^ 1UL);
    printf("SLOT TEST: bad src crc -> %s\r\n",
           boot_slot_result_text(r));

    /* 4. 正常写非活动槽 B */
    r = boot_slot_write(target_slot, active_slot, s_slot_test_buf,
                        sizeof(s_slot_test_buf), crc);
    printf("SLOT TEST: write target -> %s\r\n",
           boot_slot_result_text(r));

    if (r == BOOT_SLOT_OK)
    {
        readback_crc = boot_crc32_iso_hdlc(
            (const uint8_t *)(uintptr_t)target_base,
            sizeof(s_slot_test_buf));
        printf("SLOT TEST: readback crc=0x%08lX expect=0x%08lX %s\r\n",
               (unsigned long)readback_crc,
               (unsigned long)crc,
               (readback_crc == crc) ? "MATCH" : "MISMATCH");
    }

    /* 5. B 写入成功后，再用错源 CRC 调用，确认 B 内容不丢 */
    r = boot_slot_write(target_slot, active_slot, s_slot_test_buf,
                        sizeof(s_slot_test_buf), crc ^ 1UL);
    printf("SLOT TEST: bad src crc after write -> %s\r\n",
           boot_slot_result_text(r));

    readback_crc = boot_crc32_iso_hdlc(
        (const uint8_t *)(uintptr_t)target_base,
        sizeof(s_slot_test_buf));
    printf("SLOT TEST: B kept after bad crc -> 0x%08lX %s\r\n",
           (unsigned long)readback_crc,
           (readback_crc == crc) ? "MATCH" : "MISMATCH");

    /* 6. 擦 Boot 扇区 / 保留扇区 / 越界扇区都必须被拒绝 */
    st = boot_flash_erase_sector(0U);
    printf("SLOT TEST: erase boot sector 0 -> %s\r\n",
           (st == HAL_OK) ? "UNEXPECTED OK" : "rejected");

    st = boot_flash_erase_sector(7U);
    printf("SLOT TEST: erase reserved sector 7 -> %s\r\n",
           (st == HAL_OK) ? "UNEXPECTED OK" : "rejected");

    st = boot_flash_erase_sector(100U);
    printf("SLOT TEST: erase invalid sector 100 -> %s\r\n",
           (st == HAL_OK) ? "UNEXPECTED OK" : "rejected");
}
#endif

#if BOOT_META_TEST_ENABLE
static void boot_meta_selftest(void)
{
    boot_meta_t m;
    uint8_t rec[BOOT_META_RECORD_SIZE];
    uint8_t bad[BOOT_META_RECORD_SIZE];
    uint8_t partial[BOOT_META_RECORD_SIZE];
    uint32_t i;
    int ok;

    /* 1. 合法的 CONFIRMED(A) 记录 */
    m.seq = 10U;
    m.active_slot = APP_SLOT_A;
    m.pending_slot = APP_SLOT_NONE;
    m.state = BOOT_STATE_CONFIRMED;
    m.flags = 0U;
    m.active_size = 36868U;
    m.active_crc32 = 0x3B142889UL;
    m.pending_size = 0U;
    m.pending_crc32 = 0U;
    m.fw_version = 1U;

    boot_meta_build(rec, &m);
    ok = boot_meta_record_valid(rec);
    printf("META TEST: confirmed valid -> %s\r\n",
           (ok != 0) ? "ACCEPT" : "REJECT");

    /* 2. 内容被改坏，CRC 不再匹配 */
    memcpy(bad, rec, sizeof(bad));
    bad[16] ^= 0x01U;
    ok = boot_meta_record_valid(bad);
    printf("META TEST: crc mismatch -> %s\r\n",
           (ok == 0) ? "REJECT" : "ACCEPT");

    /* 3. 不完整记录：前 20 字节有效，其余保持 0xFF */
    for (i = 0U; i < sizeof(partial); ++i)
    {
        partial[i] = 0xFFU;
    }
    memcpy(partial, rec, 20U);
    ok = boot_meta_record_valid(partial);
    printf("META TEST: incomplete -> %s\r\n",
           (ok == 0) ? "REJECT" : "ACCEPT");

    /* 4. 合法的 PENDING(B) 记录 */
    m.active_slot = APP_SLOT_A;
    m.pending_slot = APP_SLOT_B;
    m.state = BOOT_STATE_PENDING;
    m.pending_size = 36868U;
    m.pending_crc32 = 0xDFC4BE08UL;

    boot_meta_build(rec, &m);
    ok = boot_meta_record_valid(rec);
    printf("META TEST: pending B valid -> %s\r\n",
           (ok != 0) ? "ACCEPT" : "REJECT");

    /* 5. pending_size 超过 B 槽 128 KB */
    m.pending_size = APP_B_SIZE + 1U;
    boot_meta_build(rec, &m);
    ok = boot_meta_record_valid(rec);
    printf("META TEST: pending too big -> %s\r\n",
           (ok == 0) ? "REJECT" : "ACCEPT");

    /* 6. pending_size 小于向量表 8 字节 */
    m.pending_size = 4U;
    boot_meta_build(rec, &m);
    ok = boot_meta_record_valid(rec);
    printf("META TEST: pending too small -> %s\r\n",
           (ok == 0) ? "REJECT" : "ACCEPT");
}
#endif

#if BOOT_META_DIRTY_TEST_ENABLE
static void boot_meta_dirty_test(uint32_t next_free)
{
    boot_meta_t m;
    uint8_t rec[BOOT_META_RECORD_SIZE];
    uint8_t partial[20];
    uint8_t bad[BOOT_META_RECORD_SIZE];
    uint32_t i;
    uint32_t addr_partial;
    uint32_t addr_bad;
    HAL_StatusTypeDef st;

    /* 只在日志空位正好是 idx=1 时执行一次，避免每次复位都重复写 */
    if (next_free != 1U)
    {
        return;
    }

    /* 先构造一条结构合法的 CONFIRMED(A) 记录作为素材 */
    m.seq = 2U;
    m.active_slot = APP_SLOT_A;
    m.pending_slot = APP_SLOT_NONE;
    m.state = BOOT_STATE_CONFIRMED;
    m.flags = 0U;
    m.active_size = 36868U;
    m.active_crc32 = 0x3B142889UL;
    m.pending_size = 0U;
    m.pending_crc32 = 0U;
    m.fw_version = 1U;
    boot_meta_build(rec, &m);

    /* idx=1：只取前 20 字节，模拟掉电写了一半的不完整记录 */
    for (i = 0U; i < sizeof(partial); ++i)
    {
        partial[i] = rec[i];
    }

    /* idx=2：写完整 48 字节，但改坏 active_size 首字节且不重算 CRC */
    for (i = 0U; i < BOOT_META_RECORD_SIZE; ++i)
    {
        bad[i] = rec[i];
    }
    bad[16] ^= 0x01U;

    addr_partial = BOOT_META_ADDR + (1U * BOOT_META_RECORD_SIZE);
    addr_bad = BOOT_META_ADDR + (2U * BOOT_META_RECORD_SIZE);

    st = boot_flash_program_bytes(addr_partial, partial,
                                  (uint32_t)sizeof(partial));
    printf("META DIRTY TEST: write partial idx=1 (20B) -> %s\r\n",
           (st == HAL_OK) ? "OK" : "FAIL");

    st = boot_flash_program_bytes(addr_bad, bad,
                                  (uint32_t)sizeof(bad));
    printf("META DIRTY TEST: write bad-crc idx=2 (48B) -> %s\r\n",
           (st == HAL_OK) ? "OK" : "FAIL");
}
#endif

#if BOOT_PENDING_TEST_ENABLE
static void boot_meta_pending_test(boot_meta_scan_t *scan)
{
    boot_meta_t next;
    boot_meta_scan_t after;
    HAL_StatusTypeDef st;

    if ((scan == 0) ||
        (scan->found == 0U) ||
        (scan->meta.state != BOOT_STATE_CONFIRMED) ||
        (scan->meta.active_slot != APP_SLOT_B) ||
        (scan->meta.active_size != 39912U) ||
        (scan->meta.active_crc32 != 0x8D3225FCUL) ||
        (scan->next_free != 26U))
    {
        return;
    }

    next = scan->meta;
    next.seq           = scan->meta.seq + 1U;
    next.state         = BOOT_STATE_PENDING;
    next.active_slot   = APP_SLOT_A;
    next.active_size   = 36868U;
    next.active_crc32  = 0x3B142889UL;
    next.pending_slot  = APP_SLOT_B;
    next.pending_size  = 40180U;                /* 新 App_B */
    next.pending_crc32 = 0x69AB2AB4UL;

    st = boot_meta_write(&next);
    printf("META UPDATE TEST: append pending(B) -> %s\r\n",
           (st == HAL_OK) ? "OK" : "FAIL");

    if (st == HAL_OK)
    {
        boot_meta_scan(&after);
        *scan = after;
        printf("META PENDING TEST: idx=%lu seq=%lu state=%u active=%c pending=%c psize=%lu pcrc=0x%08lX next_free=%lu\r\n",
               (unsigned long)after.record_index,
               (unsigned long)after.meta.seq,
               (unsigned)after.meta.state,
               (after.meta.active_slot == APP_SLOT_A) ? 'A' : 'B',
               (after.meta.pending_slot == APP_SLOT_A) ? 'A' :
               ((after.meta.pending_slot == APP_SLOT_B) ? 'B' : '-'),
               (unsigned long)after.meta.pending_size,
               (unsigned long)after.meta.pending_crc32,
               (unsigned long)after.next_free);
    }
}
#endif

#if BOOT_FAULT_TEST_ENABLE
static void boot_fault_record_selftest(void)
{
    fault_record_t rec;
    fault_record_t out;

    fault_record_init();

    memset(&rec, 0, sizeof(rec));
    rec.pc         = 0x08021234UL;
    rec.lr         = 0x08025678UL;
    rec.xpsr       = 0x61000000UL;
    rec.r0         = 0x11111111UL;
    rec.r1         = 0x22222222UL;
    rec.r2         = 0x33333333UL;
    rec.r3         = 0x44444444UL;
    rec.r12        = 0x55555555UL;
    rec.msp        = 0x200056A0UL;
    rec.psp        = 0U;
    rec.exc_return = 0xFFFFFFF9UL;
    rec.cfsr       = 0x00020000UL;
    rec.hfsr       = 0x40000000UL;
    rec.mmfar      = 0U;
    rec.bfar       = 0x60000000UL;

    fault_record_save(&rec);

    if (fault_record_read(&out) != 0)
    {
        printf("FAULT TEST: read OK pc=0x%08lX lr=0x%08lX cfsr=0x%08lX hfsr=0x%08lX bfar=0x%08lX exc=0x%08lX\r\n",
               (unsigned long)out.pc,
               (unsigned long)out.lr,
               (unsigned long)out.cfsr,
               (unsigned long)out.hfsr,
               (unsigned long)out.bfar,
               (unsigned long)out.exc_return);
    }
    else
    {
        printf("FAULT TEST: read FAIL\r\n");
    }

    fault_record_clear();

    if (fault_record_read(&out) == 0)
    {
        printf("FAULT TEST: clear OK\r\n");
    }
    else
    {
        printf("FAULT TEST: clear FAIL\r\n");
    }
}
#endif


static void boot_fault_record_report(void)
{
    fault_record_t rec;

    /* 使能备份域/备份 SRAM/备份调压器，之后才能访问 0x40024000 */
    fault_record_init();

    if (fault_record_read(&rec) != 0)
    {
        printf("FAULT: pc=0x%08lX lr=0x%08lX xpsr=0x%08lX exc=0x%08lX\r\n",
               (unsigned long)rec.pc,
               (unsigned long)rec.lr,
               (unsigned long)rec.xpsr,
               (unsigned long)rec.exc_return);

        printf("FAULT: cfsr=0x%08lX hfsr=0x%08lX mmfar=0x%08lX bfar=0x%08lX\r\n",
               (unsigned long)rec.cfsr,
               (unsigned long)rec.hfsr,
               (unsigned long)rec.mmfar,
               (unsigned long)rec.bfar);

        printf("FAULT: r0=0x%08lX r1=0x%08lX r2=0x%08lX r3=0x%08lX r12=0x%08lX msp=0x%08lX psp=0x%08lX\r\n",
               (unsigned long)rec.r0,
               (unsigned long)rec.r1,
               (unsigned long)rec.r2,
               (unsigned long)rec.r3,
               (unsigned long)rec.r12,
               (unsigned long)rec.msp,
               (unsigned long)rec.psp);

        /* 打印完清除 magic，避免下次复位重复打印同一条旧故障 */
        fault_record_clear();
    }
}


/* 启动独立看门狗：
 * IWDG_PRESCALER_64 + Reload=1999，
 * 按 LSI≈32 kHz 估算超时 = (1999+1)*64/32000 = 4.0 s。
 */
static HAL_StatusTypeDef boot_watchdog_start(void)
{
    IWDG_HandleTypeDef hiwdg = {0};

    hiwdg.Instance = IWDG;
    hiwdg.Init.Prescaler = IWDG_PRESCALER_64;
    hiwdg.Init.Reload = 1999U;

    return HAL_IWDG_Init(&hiwdg);
}



/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_CAN2_Init();
  MX_USART1_UART_Init();
  /* USER CODE BEGIN 2 */
  
   boot_meta_scan_t scan;
  boot_meta_t init_meta;
  
    printf("\r\nBOOT start\r\n");
  printf("BOOT version: %s\r\n", BOOT_VERSION);
    printf("SYSCLK=%lu Hz, HCLK=%lu Hz, PCLK1=%lu Hz, PCLK2=%lu Hz\r\n",
         (unsigned long)HAL_RCC_GetSysClockFreq(),
         (unsigned long)HAL_RCC_GetHCLKFreq(),
         (unsigned long)HAL_RCC_GetPCLK1Freq(),
         (unsigned long)HAL_RCC_GetPCLK2Freq());
    printf("RESET: pin=%u por=%u bor=%u soft=%u iwdg=%u wwdg=%u lpwr=%u\r\n",
         (unsigned)__HAL_RCC_GET_FLAG(RCC_FLAG_PINRST),
         (unsigned)__HAL_RCC_GET_FLAG(RCC_FLAG_PORRST),
         (unsigned)__HAL_RCC_GET_FLAG(RCC_FLAG_BORRST),
         (unsigned)__HAL_RCC_GET_FLAG(RCC_FLAG_SFTRST),
         (unsigned)__HAL_RCC_GET_FLAG(RCC_FLAG_IWDGRST),
         (unsigned)__HAL_RCC_GET_FLAG(RCC_FLAG_WWDGRST),
         (unsigned)__HAL_RCC_GET_FLAG(RCC_FLAG_LPWRRST));

  __HAL_RCC_CLEAR_RESET_FLAGS();

         
    #if BOOT_FAULT_TEST_ENABLE
  boot_fault_record_selftest();
#endif
         
   boot_fault_record_report();

  {
      boot_request_t req;

      if (boot_request_take(&req) != 0)
      {
          printf("BOOT: upgrade request reason=%lu -> stay in boot\r\n",
                 (unsigned long)req.reason);

          boot_upgrade_loop();
      }
  }

  boot_meta_scan(&scan);

  if (scan.found == 0U)
  {
      printf("META: no valid record, next_free=%lu, format sector 4...\r\n",
             (unsigned long)scan.next_free);

      if (boot_meta_format() == HAL_OK)
      {
          init_meta.seq           = 1U;
          init_meta.active_slot   = APP_SLOT_A;
          init_meta.pending_slot  = APP_SLOT_NONE;
          init_meta.state         = BOOT_STATE_CONFIRMED;
          init_meta.flags         = 0U;
          init_meta.active_size   = BOOT_INIT_ACTIVE_SIZE;
          init_meta.active_crc32  = BOOT_INIT_ACTIVE_CRC32;
          init_meta.pending_size  = 0U;
          init_meta.pending_crc32 = 0U;
          init_meta.fw_version    = 1U;

          if (boot_meta_write(&init_meta) == HAL_OK)
          {
              printf("META: initial CONFIRMED(A) written\r\n");
          }
          else
          {
              printf("META: initial write FAILED\r\n");
          }
      }
      else
      {
          printf("META: format FAILED\r\n");
      }

      boot_meta_scan(&scan);
  }

  if (scan.found != 0U)
  {
      printf("META: idx=%lu seq=%lu state=%u active=%c pending=%c\r\n",
             (unsigned long)scan.record_index,
             (unsigned long)scan.meta.seq,
             (unsigned)scan.meta.state,
             (scan.meta.active_slot == APP_SLOT_A) ? 'A' : 'B',
             (scan.meta.pending_slot == APP_SLOT_A) ? 'A' :
             ((scan.meta.pending_slot == APP_SLOT_B) ? 'B' : '-'));

      printf("META: active_size=%lu active_crc=0x%08lX pending_size=%lu pending_crc=0x%08lX fw=%lu next_free=%lu\r\n",
             (unsigned long)scan.meta.active_size,
             (unsigned long)scan.meta.active_crc32,
             (unsigned long)scan.meta.pending_size,
             (unsigned long)scan.meta.pending_crc32,
             (unsigned long)scan.meta.fw_version,
             (unsigned long)scan.next_free);
  }
  else
  {
      printf("META: no valid record, next_free=%lu\r\n",
             (unsigned long)scan.next_free);
  }
  
      #if BOOT_PENDING_TEST_ENABLE
  if (scan.found != 0U)
  {
      boot_meta_pending_test(&scan);
  }
#endif
  
  
      if (scan.found != 0U)
  {
      if (scan.meta.state == BOOT_STATE_PENDING)
      {
          uint32_t p_msp = 0U;
          uint32_t p_reset = 0U;
          boot_app_check_t p_check;
          boot_meta_t trial_meta;
          HAL_StatusTypeDef meta_st;

          /* 1. 校验 pending 槽（当前是 B） */
          boot_app_get_vectors(scan.meta.pending_slot, &p_msp, &p_reset);
          p_check = boot_app_check_slot(scan.meta.pending_slot,
                                        scan.meta.pending_size,
                                        scan.meta.pending_crc32);

          printf("PENDING: slot=%c MSP=0x%08lX Reset=0x%08lX check=%s\r\n",
                 (scan.meta.pending_slot == APP_SLOT_A) ? 'A' : 'B',
                 (unsigned long)p_msp,
                 (unsigned long)p_reset,
                 boot_app_check_text(p_check));

          if (p_check == BOOT_APP_OK)
          {
              /* 2. 跳 B 前先持久化 TRIAL 记录 */
              trial_meta = scan.meta;
              trial_meta.seq = scan.meta.seq + 1U;
              trial_meta.state = BOOT_STATE_TRIAL;

              meta_st = boot_meta_write(&trial_meta);
              printf("TRIAL: append seq=%lu state=TRIAL -> %s\r\n",
                     (unsigned long)trial_meta.seq,
                     (meta_st == HAL_OK) ? "OK" : "FAIL");

              if (meta_st == HAL_OK)
              {
                    if (boot_watchdog_start() == HAL_OK)
                  {
                     
                      printf("BOOT: IWDG started (~4s)\r\n");
                  }
                  else
                  {
                      
                      printf("BOOT: IWDG start FAIL\r\n");
                  }
                  
                  
                  
                  
                  printf("BOOT: jumping to PENDING App %c ...\r\n",
                         (scan.meta.pending_slot == APP_SLOT_A) ? 'A' : 'B');
                  HAL_Delay(20U);

                  p_check = boot_jump_to_app(scan.meta.pending_slot,
                                             scan.meta.pending_size,
                                             scan.meta.pending_crc32);

                  printf("BOOT: pending jump aborted: %s\r\n",
                         boot_app_check_text(p_check));
              }
              else
              {
                  printf("TRIAL: metadata write failed, stay in boot\r\n");
              }
          }
          else
          {
              printf("PENDING: candidate check failed, stay in boot\r\n");
          }
      }
      else
      {
          uint32_t app_msp = 0U;
          uint32_t app_reset = 0U;
          boot_app_check_t app_check;
          
          if (scan.meta.state == BOOT_STATE_TRIAL)
          {
              boot_meta_t rollback_meta;
              HAL_StatusTypeDef meta_st;

              rollback_meta = scan.meta;
              rollback_meta.seq           = scan.meta.seq + 1U;
              rollback_meta.state         = BOOT_STATE_CONFIRMED;
              rollback_meta.pending_slot  = APP_SLOT_NONE;
              rollback_meta.pending_size  = 0U;
              rollback_meta.pending_crc32 = 0U;

              meta_st = boot_meta_write(&rollback_meta);
              printf("ROLLBACK: append seq=%lu state=CONFIRMED(%c) -> %s\r\n",
                     (unsigned long)rollback_meta.seq,
                     (scan.meta.active_slot == APP_SLOT_A) ? 'A' : 'B',
                     (meta_st == HAL_OK) ? "OK" : "FAIL");
          }

          boot_app_get_vectors(scan.meta.active_slot, &app_msp, &app_reset);
          app_check = boot_app_check_slot(scan.meta.active_slot,
                                          scan.meta.active_size,
                                          scan.meta.active_crc32);

          printf("APP: slot=%c MSP=0x%08lX Reset=0x%08lX check=%s\r\n",
                 (scan.meta.active_slot == APP_SLOT_A) ? 'A' : 'B',
                 (unsigned long)app_msp,
                 (unsigned long)app_reset,
                 boot_app_check_text(app_check));

          if (app_check == BOOT_APP_OK)
          {
#if BOOT_SLOT_TEST_ENABLE
              boot_slot_selftest(scan.meta.active_slot);
#endif
#if BOOT_META_TEST_ENABLE
              boot_meta_selftest();
#endif
#if BOOT_META_DIRTY_TEST_ENABLE
              boot_meta_dirty_test(scan.next_free);
#endif
              
              if ((scan.meta.active_slot == APP_SLOT_A) ||
                  (scan.meta.active_slot == APP_SLOT_B))
              {
                  if (boot_watchdog_start() == HAL_OK)
                  {
                      printf("BOOT: IWDG started (~4s)\r\n");
                  }
                  else
                  {
                      printf("BOOT: IWDG start FAIL\r\n");
                  }
              }


              printf("BOOT: jumping to App %c ...\r\n",
                     (scan.meta.active_slot == APP_SLOT_A) ? 'A' : 'B');
              HAL_Delay(20U);

              app_check = boot_jump_to_app(scan.meta.active_slot,
                                           scan.meta.active_size,
                                           scan.meta.active_crc32);

              printf("BOOT: jump aborted: %s\r\n",
                     boot_app_check_text(app_check));
          }
      }
  }
  
  
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
          HAL_GPIO_TogglePin(Led_R_GPIO_Port, Led_R_Pin);
    HAL_Delay(500);
      
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Configure the main internal regulator output voltage
  */
  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI;
  RCC_OscInitStruct.PLL.PLLM = 8;
  RCC_OscInitStruct.PLL.PLLN = 168;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ = 4;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV4;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV2;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_5) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */

int fputc(int ch, FILE *f)
{
    uint8_t c = (uint8_t)ch;
    (void)f;

    HAL_UART_Transmit(&huart1, &c, 1U, 100U);
    return ch;
}

/* USER CODE END 4 */

/**
  * @brief  Period elapsed callback in non blocking mode
  * @note   This function is called  when TIM7 interrupt took place, inside
  * HAL_TIM_IRQHandler(). It makes a direct call to HAL_IncTick() to increment
  * a global variable "uwTick" used as application time base.
  * @param  htim : TIM handle
  * @retval None
  */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  /* USER CODE BEGIN Callback 0 */

  /* USER CODE END Callback 0 */
  if (htim->Instance == TIM7)
  {
    HAL_IncTick();
  }
  /* USER CODE BEGIN Callback 1 */

  /* USER CODE END Callback 1 */
}

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
