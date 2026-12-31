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
#include "cmsis_os.h"
#include "adc.h"
#include "dma.h"
#include "i2c.h"
#include "spi.h"
#include "tim.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "stdio.h"
#include "ringbuf.h"
#include "crc16.h"
#include "protocol.h"
#include "string.h"
#include "at24c02.h"
#include "w25q128.h"
#include "param.h"
#include "mpu6050.h"
#include "w6_rtos.h"
#include "w6_d2.h"
#include "w6_d3.h"
#include "stm32f4xx_hal_conf.h"
#include "fault_record.h"
#include "fault_capture.h"


/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

#define PARAM_TEST_ENABLE 0
#define W4_DEMO_ENABLE 0
#define W6_RTOS_DEMO_ENABLE 0
#define APP_FAULT_TEST_ENABLE   0

#define APP_REPORT_PERIOD_DEFAULT  10U
#define APP_REPORT_PERIOD_MIN       10U
#define APP_REPORT_PERIOD_MAX     1000U
#define APP_DEVICE_ID_DEFAULT  0x0000F407U


/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
volatile uint8_t rx_byte;
volatile uint8_t cmd = 0;
volatile uint8_t cmd_ready = 0;
volatile uint32_t rx_count = 0;
volatile char line[32];
volatile uint8_t line_index = 0;
volatile uint8_t line_ready = 0;
volatile uint32_t err_count = 0;
volatile uint32_t err_code = 0;
rb_t uart_rb;
uint32_t total_drained = 0;
uint32_t last_print = 0;
uint8_t dma_buf[256];          /* DMA ֱ��д�룬������ͨ SRAM */
volatile uint16_t frame_len = 0;
volatile uint8_t frame_ready = 0;


volatile uint32_t app_frames = 0;
volatile uint8_t  last_cmd = 0;
volatile uint8_t  last_seq = 0;
volatile uint8_t  last_len = 0;

volatile uint32_t seq_errors = 0;
uint8_t seq_started = 0;
uint8_t expected_seq = 0;
static uint32_t last_adc = 0;


volatile uint32_t pwm_freq = 0;

static uint16_t adc_buf[2];            /* [0]=CH8 电位器, [1]=CH16 温度 */
static volatile uint8_t adc_done = 0;
static volatile uint8_t adc_busy = 0;

static uint32_t t_adc = 0;
uint8_t w = 0x5A, r = 0;

uint8_t pw[10] = {0x11,0x12,0x13,0x14,0x15,0x16,0x17,0x18,0x19,0x20};
uint8_t pr[10] = {0};

uint8_t big[16], back[16];

extern osThreadId_t UartTaskHandle;

volatile uint32_t g_report_period_ms = APP_REPORT_PERIOD_DEFAULT;

volatile uint32_t g_device_id = APP_DEVICE_ID_DEFAULT;
volatile uint32_t g_i2c_errors = 0U;



/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
void MX_FREERTOS_Init(void);
/* USER CODE BEGIN PFP */
static uint32_t adc_read_avg(uint8_t n);
static int ee_write(uint8_t addr, const uint8_t *data, uint16_t len);
static void ee_demo(void);
static void i2c_recover_demo(void);
static void i2c_inject_demo(void);
static void ee_stress_demo(void);
static void ee_error_demo(void);
static void flash_demo(void);
static void flash_rw_demo(void);
static void param_demo(void);
#if PARAM_TEST_ENABLE
static void param_test_demo(void);
#endif

static void app_config_load(void);
static uint8_t app_config_save_period(uint16_t period_ms);

static void app_device_id_init(void);





/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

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
  MX_DMA_Init();
  MX_USART1_UART_Init();
  MX_TIM6_Init();
  MX_TIM1_Init();
  MX_TIM2_Init();
  MX_ADC1_Init();
  MX_I2C1_Init();
  MX_SPI1_Init();
  /* USER CODE BEGIN 2 */
  
  fault_record_init();

#if APP_FAULT_TEST_ENABLE
  printf("APP: trigger HardFault test...\r\n");
  app_trigger_hardfault();
#endif
  
  
  
#if W4_DEMO_ENABLE
  rb_init(&uart_rb);
  HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_1);
  
   protocol_init();
   w25q128_init(&hspi1);
   
   seq_errors = 0;
    seq_started = 0;
    expected_seq = 0;
    
    HAL_TIM_Base_Start_IT(&htim6);
    
    HAL_TIM_IC_Start_IT(&htim2, TIM_CHANNEL_1);
    
          
  
  
  //HAL_UART_Receive_IT(&huart1, (uint8_t *)&rx_byte, 1);
  HAL_UARTEx_ReceiveToIdle_DMA(&huart1 , dma_buf , sizeof((dma_buf)));

    static uint32_t last_Print = 0;
    
    HAL_I2C_Mem_Write(&hi2c1, 0xA0, 0x10, I2C_MEMADD_SIZE_8BIT, &w, 1, 100);
    HAL_Delay(5);
    HAL_I2C_Mem_Read (&hi2c1, 0xA0, 0x10, I2C_MEMADD_SIZE_8BIT, &r, 1, 100);

    printf("w=0x%02X r=0x%02X\r\n", w, r);
    
    HAL_I2C_Mem_Write(&hi2c1, 0xA0, 0x20, I2C_MEMADD_SIZE_8BIT, pw, 10, 100);
    HAL_Delay(5);
    HAL_I2C_Mem_Read (&hi2c1, 0xA0, 0x20, I2C_MEMADD_SIZE_8BIT, pr, 10, 100);

    for (int i = 0; i < 10; i++)
        printf("%02X ", pr[i]);
    printf("\r\n");
    
    for (int i = 0; i < 16; i++) big[i] = (uint8_t)(0xA0 + i);
    ee_write(0x00, big, 16);          /* 0x00~0x0F */
    HAL_I2C_Mem_Read(&hi2c1, 0xA0, 0x00, I2C_MEMADD_SIZE_8BIT, back, 16, 100);
    printf("16B: %s\r\n", memcmp(big, back, 16) == 0 ? "OK" : "FAIL");

    ee_write(0x05, big, 10);          /* 非对齐，3+7 */
    memset(back, 0, sizeof(back));
    HAL_I2C_Mem_Read(&hi2c1, 0xA0, 0x05, I2C_MEMADD_SIZE_8BIT, back, 10, 100);
    printf("unaligned: %s\r\n", memcmp(big, back, 10) == 0 ? "OK" : "FAIL");
    
    
    HAL_StatusTypeDef ee_st = at24c02_init(&hi2c1);
        printf("at24c02 init=%d\r\n", (int)ee_st);
        ee_demo();
        
        HAL_Delay(1000);
        i2c_recover_demo();
        
        HAL_Delay(1000);
        i2c_inject_demo();
        
        HAL_Delay(1000);
        ee_stress_demo();
        
        HAL_Delay(1000);
        ee_error_demo();
        
        HAL_Delay(1000);
        flash_demo();
        
        HAL_Delay(1000);
        flash_rw_demo();
        
        HAL_Delay(1000);
        param_demo();

#if PARAM_TEST_ENABLE
        HAL_Delay(1000);
        param_test_demo();
#endif
        
        
        

#endif
HAL_Delay(100);
if (i2c1_bus_recover() == HAL_OK)
  {
      printf("I2C1 recover OK\r\n");
  }
  else
  {
      printf("I2C1 recover FAIL\r\n");
  }



if (mpu6050_init(&hi2c1) == HAL_OK)
{
    printf("MPU6050 init OK\r\n");
    HAL_Delay(10);
}
else
{
    printf("MPU6050 init fail\r\n");
}

app_device_id_init();
app_config_load();


  __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, 500U);

  if (HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_1) != HAL_OK)
  {
    printf("PWM start FAIL\r\n");
  }
  else
  {
    printf("PWM start OK: PA8 1kHz, duty=50%%\r\n");
  }
    if (HAL_TIM_IC_Start_IT(&htim2, TIM_CHANNEL_1) != HAL_OK)
  {
    printf("TIM2 capture start FAIL\r\n");
  }




  /* USER CODE END 2 */

  /* Init scheduler */
  osKernelInitialize();  /* Call init function for freertos objects (in cmsis_os2.c) */
  MX_FREERTOS_Init();

#if W6_RTOS_DEMO_ENABLE
W6_RtosInit();
#endif
#if W6_D2_DEMO_ENABLE
W6_D2_Init();
#endif
  

  /* Start scheduler */
  osKernelStart();

  /* We should never get here as control is now taken by the scheduler */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
      
      
     /* for (uint8_t a = 0; a < 128; a++)
        {
            if (HAL_I2C_IsDeviceReady(&hi2c1, (uint16_t)(a << 1), 2, 20) == HAL_OK)
                printf("found 0x%02X\r\n", a);
        }*/
              
      
      
      /*if ((HAL_GetTick() - t_adc >= 10U) && (adc_busy == 0U))
        {
            t_adc = HAL_GetTick();
            adc_busy = 1U;
            HAL_ADC_Start_DMA(&hadc1, (uint32_t *)adc_buf, 2U);
        }

        if (adc_done)
        {
            adc_done = 0;

            uint32_t raw_pot  = adc_buf[0];
            uint32_t raw_temp = adc_buf[1];

            uint32_t mv_pot  = (raw_pot  * 3300U + 2047U) / 4095U;
            uint32_t mv_temp = (raw_temp * 3300U + 2047U) / 4095U;

            int32_t t10 = ((int32_t)mv_temp - 760) * 4 + 250;   

            printf("%u %ld\r\n", (unsigned)mv_pot, (long)t10);
        } */
      
      
      /*if (HAL_GetTick() - last_adc >= 500U)
        {
            last_adc = HAL_GetTick();

            uint32_t raw = adc_read_avg(16);
            uint32_t mv  = (raw * 3300U + 2047U) / 4095U;

            printf("adc=%4u mv=%4u\r\n", (unsigned)raw, (unsigned)mv);
        }  */
      
      
     /* if(HAL_GetTick() - last_Print >= 1000U)
      {
           printf("pwm_freq=%u Hz\r\n", (unsigned)pwm_freq);
          last_Print = HAL_GetTick();
      }

      __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, 500);
         

     
              uint8_t b;
        uint32_t drained = 0;
      //HAL_Delay(50);

        while (rb_get(&uart_rb, &b) == 0)
        {
            drained++;
            total_drained ++;
            protocol_feed(b);
            
        }       */

        if (HAL_GetTick() - last_print >= 4000U)
        {
             last_print = HAL_GetTick();
      /* printf("rx=%u drained=%u used=%u drop=%u frame=%u good=%u app=%u crc=%u len=%u cmd=%u seq=%u err=%u code=%u seqerr=%u \r\n",
       (unsigned)rx_count,
       (unsigned)total_drained,
       (unsigned)rb_used(&uart_rb),
       (unsigned)uart_rb.dropped,
       (unsigned)frame_len,
       (unsigned)protocol_good_frames(),
       (unsigned)app_frames,
       (unsigned)protocol_crc_errors(),
       (unsigned)protocol_len_errors(),
       (unsigned)last_cmd,
       (unsigned)last_seq,
       (unsigned)err_count,
       (unsigned)err_code,
       (unsigned)seq_errors);   */
        }
      
     /* if(line_ready)
      {
           line_ready = 0;
          printf("RX = %s\r\n", (char *)line);
      }  */
      
      
      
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
     uint8_t c = (uint8_t)ch ;
    HAL_UART_Transmit(&huart1, &c, 1, 100u);
    return ch;
}
  
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    
       
    if(huart->Instance == USART1)
    {
        if((rx_byte == '\n' || rx_byte == '\r') && line_index > 0)
        {
             line[line_index] = '\0';
            line_ready = 1;
            line_index = 0;
        }
        else if(line_index < sizeof(line) - 1)
        {
             line[line_index] = rx_byte;
            line_index++;
        }
            
        
        
        
       
        if (huart->ErrorCode == HAL_UART_ERROR_NONE)
    {
          rx_count++;
        rb_put(&uart_rb , rx_byte);
        
        HAL_UART_Receive_IT(&huart1, (uint8_t *)&rx_byte, 1);
       
        
    }
    }
    
}        

HAL_StatusTypeDef AppUartRx_Start(void)
{
    rb_init(&uart_rb);
    return HAL_UARTEx_ReceiveToIdle_DMA(&huart1, dma_buf, sizeof(dma_buf));
}

int AppUartRx_ReadByte(uint8_t *byte)
{
    return rb_get(&uart_rb, byte);
}



void HAL_UARTEx_RxEventCallback(UART_HandleTypeDef *huart, uint16_t Size)
{
    if (huart->Instance == USART1)
    {
        
        if (huart->RxEventType == HAL_UART_RXEVENT_HT) return;
   
        if (Size == 0U)
        {
            /* û�����ݣ�ֱ���������� */
            HAL_UARTEx_ReceiveToIdle_DMA(&huart1, dma_buf, sizeof(dma_buf));
            return;
        }

        frame_len = Size;
        frame_ready = 1;
        rx_count += Size;

        /* �ѱ�֡�������λ��壬��ѭ���������� */
        for (uint16_t i = 0; i < Size; i++)
        {
            (void)rb_put(&uart_rb, dma_buf[i]);
        }

        /* Normal ģʽ��һ֡������������� */
        HAL_UARTEx_ReceiveToIdle_DMA(&huart1, dma_buf, sizeof(dma_buf));
        if (UartTaskHandle != NULL)
        {
            (void)osThreadFlagsSet(UartTaskHandle, UART_RX_DATA_FLAG);
        }
    }
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
     if (huart->Instance == USART1)
     {
          err_count++;
         err_code = huart->ErrorCode;
         

          __HAL_UART_CLEAR_OREFLAG(huart);
         if(huart->RxState == HAL_UART_STATE_READY)
             HAL_UARTEx_ReceiveToIdle_DMA(&huart1, dma_buf, sizeof(dma_buf));
         
         
     }
}

static void app_send_frame(uint8_t cmd, uint8_t seq,
                           const uint8_t *data, uint8_t data_len)
{
    static uint8_t buf[PROTO_MAX_LEN + 5U];
    uint8_t len = (uint8_t)(2U + data_len);
    uint16_t pos = 0U;
    uint16_t crc;
    uint8_t i;

    buf[pos++] = PROTO_HEAD1;
    buf[pos++] = PROTO_HEAD2;
    buf[pos++] = len;
    buf[pos++] = cmd;
    buf[pos++] = seq;

    for (i = 0U; i < data_len; ++i)
    {
        buf[pos++] = data[i];
    }

    crc = crc16_ccitt_false(&buf[2], (uint16_t)(len + 1U));
    buf[pos++] = (uint8_t)(crc >> 8);
    buf[pos++] = (uint8_t)(crc & 0xFFU);

    (void)HAL_UART_Transmit(&huart1, buf, pos, 100U);
}


static void app_config_load(void)
{
    param_t p;
    param_src_t src;
    uint16_t period;

    g_report_period_ms = APP_REPORT_PERIOD_DEFAULT;

    if (w25q128_init(&hspi1) != HAL_OK)
    {
        printf("CFG: flash init failed, default=%u\r\n",
               (unsigned)APP_REPORT_PERIOD_DEFAULT);
        return;
    }

    if (param_load(&p, &src) != HAL_OK)
    {
        printf("CFG: no valid param, default=%u\r\n",
               (unsigned)APP_REPORT_PERIOD_DEFAULT);
        return;
    }

    if (p.len != 2U)
    {
        printf("CFG: bad len=%u, default=%u\r\n",
               (unsigned)p.len, (unsigned)APP_REPORT_PERIOD_DEFAULT);
        return;
    }

    period = (uint16_t)(((uint16_t)p.data[0] << 8) | (uint16_t)p.data[1]);

    if ((period < APP_REPORT_PERIOD_MIN) ||
        (period > APP_REPORT_PERIOD_MAX))
    {
        printf("CFG: period=%u out of range, default=%u\r\n",
               (unsigned)period, (unsigned)APP_REPORT_PERIOD_DEFAULT);
        return;
    }

    g_report_period_ms = period;

    printf("CFG: loaded period=%u from %c seq=%lu\r\n",
           (unsigned)period,
           (src == PARAM_SRC_A) ? 'A' : 'B',
           (unsigned long)p.seq);
}

static uint8_t app_config_save_period(uint16_t period_ms)
{
    param_t p;
    HAL_StatusTypeDef st;

    p.version = PARAM_VERSION;
    p.seq = 0U;
    p.len = 2U;
    memset(p.data, 0, sizeof(p.data));

    p.data[0] = (uint8_t)(period_ms >> 8);
    p.data[1] = (uint8_t)(period_ms & 0xFFU);

    st = param_save(&p);

    if (st != HAL_OK)
    {
        printf("CFG: save failed st=%d\r\n", (int)st);
        return 3U;
    }

    return 0U;
}



void protocol_on_frame(const uint8_t *frame, uint8_t len)
{
    uint8_t cmd = frame[1];
    uint8_t seq = frame[2];
    uint8_t data_len = (uint8_t)(len - 2U);

    app_frames++;
    
     if (!seq_started)
        {
            seq_started = 1;
            expected_seq = seq;
        }
    else if (seq != expected_seq)
        {
            seq_errors++;
        }

expected_seq = (uint8_t)(seq + 1U);
    
    last_cmd = cmd;
    last_seq = seq;
    last_len = len;

    switch (cmd)
    {
    case 0x01:
        /* LED ���ƣ�data_len >= 1 ʱ frame[3] ������ */
        break;

    case 0x02:
    {
        
        
         uint8_t status[4];

        status[0] = 0x01U;
        status[1] = (uint8_t)(app_frames & 0xFFU);
        status[2] = (uint8_t)(protocol_crc_errors() & 0xFFU);
        status[3] = (uint8_t)(seq_errors & 0xFFU);

        app_send_frame((uint8_t)(cmd | 0x80U), seq, status, sizeof(status));
        break;
    }
            case 0x03:
    {
        uint8_t reply[3];
        uint16_t period;
        uint8_t status = 0x02U;

        if (data_len == 2U)
        {
            period = (uint16_t)(((uint16_t)frame[3] << 8) | (uint16_t)frame[4]);

            if ((period < APP_REPORT_PERIOD_MIN) ||
                (period > APP_REPORT_PERIOD_MAX))
            {
                status = 0x01U;
            }
            else
            {
                status = app_config_save_period(period);

                if (status == 0U)
                {
                    g_report_period_ms = (uint32_t)period;
                }
            }
        }

        reply[0] = status;
        reply[1] = (uint8_t)(g_report_period_ms >> 8);
        reply[2] = (uint8_t)(g_report_period_ms & 0xFFU);

        app_send_frame((uint8_t)(cmd | 0x80U), seq, reply, sizeof(reply));
        break;
    }
    
        case 0x05:
    {
        uint8_t diag[8];

        diag[0] = (uint8_t)(g_device_id >> 24);
        diag[1] = (uint8_t)(g_device_id >> 16);
        diag[2] = (uint8_t)(g_device_id >> 8);
        diag[3] = (uint8_t)(g_device_id & 0xFFU);
        diag[4] = (uint8_t)(g_i2c_errors >> 24);
        diag[5] = (uint8_t)(g_i2c_errors >> 16);
        diag[6] = (uint8_t)(g_i2c_errors >> 8);
        diag[7] = (uint8_t)(g_i2c_errors & 0xFFU);

        app_send_frame((uint8_t)(cmd | 0x80U), seq, diag, sizeof(diag));
        break;
    }
    
       
    

    default:
        /* δ֪���� */
        break;
    }

    (void)data_len;
}


void HAL_TIM_IC_CaptureCallback(TIM_HandleTypeDef *htim)
{
    static uint32_t last_capture = 0;
    static uint8_t first_capture = 1;

    if (htim->Instance == TIM2 && htim->Channel == HAL_TIM_ACTIVE_CHANNEL_1)
    {
        uint32_t now = HAL_TIM_ReadCapturedValue(htim, TIM_CHANNEL_1);

        if (first_capture)
        {
            first_capture = 0;
            last_capture = now;
        }
        else
        {
            uint32_t delta = now - last_capture;
            last_capture = now;

            if (delta > 0U)
            {
                pwm_freq = 1000000U / delta;  /* 计数器 1MHz */
            }
        }
    }
}

static uint32_t adc_read_avg(uint8_t n)
{
    uint32_t sum = 0;

    for (uint8_t i = 0; i < n; i++)
    {
        HAL_ADC_Start(&hadc1);
        if (HAL_ADC_PollForConversion(&hadc1, 10U) == HAL_OK)
        {
            sum += HAL_ADC_GetValue(&hadc1);
        }
        HAL_ADC_Stop(&hadc1);
    }

    return sum / n;
}

void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef *hadc)
{
    if (hadc->Instance == ADC1)
    {
        adc_done = 1;
        adc_busy = 0;
    }
}

static int ee_write(uint8_t addr, const uint8_t *data, uint16_t len)
{
    while (len)
    {
        uint16_t room  = 8U - (addr & 0x07U);   /* 当前页还能写几个 */
        uint16_t chunk = (len < room) ? len : room;

        if (HAL_I2C_Mem_Write(&hi2c1, 0xA0, addr,
                              I2C_MEMADD_SIZE_8BIT,
                              (uint8_t *)data, chunk, 100) != HAL_OK)
            return -1;

        HAL_Delay(5);                            /* 等内部写周期 */

        addr += chunk;
        data += chunk;
        len  -= chunk;
    }
    return 0;
}

static void ee_demo(void)
{
    uint8_t w = 0x5A;
    uint8_t r = 0;
    uint8_t pw8[8] = {0x11,0x12,0x13,0x14,0x15,0x16,0x17,0x18};
    uint8_t pr8[8] = {0};
    uint8_t bad[10] = {0x11,0x12,0x13,0x14,0x15,0x16,0x17,0x18,0x19,0x1A};
    uint8_t chk[10] = {0};
    uint8_t big[16];
    uint8_t back[16];
    uint8_t magic[4] = {0xAA,0x55,0x01,0x02};
    uint8_t mrd[4] = {0};
    HAL_StatusTypeDef st;
    uint32_t t0;
    uint32_t dt;
    int i;

    /* 1. 单字节 */
    st = at24c02_write_byte(0x10, w);
    if (st == HAL_OK)
    {
        st = at24c02_read_byte(0x10, &r);
    }
    printf("1B: w=%02X r=%02X %s\r\n", w, r,
           ((st == HAL_OK) && (w == r)) ? "OK" : "FAIL");

    /* 2. 页对齐 8 字节 */
    t0 = HAL_GetTick();
    st = at24c02_write(0x20, pw8, 8U);
    dt = HAL_GetTick() - t0;
    if (st == HAL_OK)
    {
        st = at24c02_read(0x20, pr8, 8U);
    }
    printf("PAGE: %s %ums\r\n",
           ((st == HAL_OK) && (memcmp(pw8, pr8, 8U) == 0)) ? "OK" : "FAIL",
           (unsigned)dt);

    /* 3. 故意跨页：直接调 HAL，看回卷 */
    HAL_I2C_Mem_Write(&hi2c1, AT24C02_ADDR, 0x00, I2C_MEMADD_SIZE_8BIT,
                      bad, 10U, AT24C02_TIMEOUT);
    at24c02_wait_ready(AT24C02_WRITE_TIMEOUT);
    at24c02_read(0x00, chk, 10U);

    printf("WRAP: ");
    for (i = 0; i < 10; i++)
    {
        printf("%02X ", chk[i]);
    }
    printf("\r\n");

    /* 4. 模块拆分写：16 字节 */
    for (i = 0; i < 16; i++)
    {
        big[i] = (uint8_t)(0xA0 + i);
    }

    st = at24c02_write(0x00, big, 16U);
    if (st == HAL_OK)
    {
        st = at24c02_read(0x00, back, 16U);
    }
    printf("16B: %s\r\n",
           ((st == HAL_OK) && (memcmp(big, back, 16U) == 0)) ? "OK" : "FAIL");

    /* 5. 非对齐 10 字节（3 + 7） */
    st = at24c02_write(0x05, big, 10U);
    memset(back, 0, sizeof(back));
    if (st == HAL_OK)
    {
        st = at24c02_read(0x05, back, 10U);
    }
    printf("UNALIGN: %s\r\n",
           ((st == HAL_OK) && (memcmp(big, back, 10U) == 0)) ? "OK" : "FAIL");

    /* 6. 掉电保持 */
    at24c02_read(0x40, mrd, 4U);
    if (memcmp(mrd, magic, 4U) != 0)
    {
        at24c02_write(0x40, magic, 4U);
        printf("MAGIC: WRITTEN\r\n");
    }
    else
    {
        printf("MAGIC: PERSISTED %02X %02X %02X %02X\r\n",
               mrd[0], mrd[1], mrd[2], mrd[3]);
    }
}

static void i2c_recover_demo(void)
{
    HAL_StatusTypeDef st;
    uint8_t v = 0;

    printf("before ready=%d\r\n", (int)at24c02_wait_ready(50U));

    st = i2c1_bus_recover();
    printf("recover=%d\r\n", (int)st);

    printf("after  ready=%d\r\n", (int)at24c02_wait_ready(50U));

    if (at24c02_read_byte(0x10, &v) == HAL_OK)
    {
        printf("read 0x10=%02X\r\n", v);
    }
    else
    {
        printf("read 0x10=FAIL\r\n");
    }
}

static void i2c_inject_demo(void)
{
    GPIO_InitTypeDef gpio = {0};
    HAL_StatusTypeDef st1;
    HAL_StatusTypeDef st2;
    uint8_t v = 0;
    
    /* 先关 I2C，手动把 SCL 拉低 */
    HAL_I2C_DeInit(&hi2c1);

    gpio.Pin   = GPIO_PIN_8;
    gpio.Mode  = GPIO_MODE_OUTPUT_OD;
    gpio.Pull  = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOB, &gpio);
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_8, GPIO_PIN_RESET);
    HAL_Delay(1);

    /* 现在拉低 SDA 不会产生 START */
    HAL_GPIO_WritePin(GPIOC, GPIO_PIN_0, GPIO_PIN_RESET);
    HAL_Delay(1);
        
    

    __HAL_RCC_GPIOC_CLK_ENABLE();

    gpio.Pin   = GPIO_PIN_0;
    gpio.Mode  = GPIO_MODE_OUTPUT_OD;
    gpio.Pull  = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOC, &gpio);

    /* 先释放，避免接管瞬间把总线拉低 */
    HAL_GPIO_WritePin(GPIOC, GPIO_PIN_0, GPIO_PIN_SET);
    HAL_Delay(1);

    /* 模拟从机拉死 SDA */
    HAL_GPIO_WritePin(GPIOC, GPIO_PIN_0, GPIO_PIN_RESET);
    HAL_Delay(1);
    printf("inject: hold SDA low\r\n");

    /* 第一次恢复：应该失败 */
    st1 = i2c1_bus_recover();
    printf("recover(hold)=%d\r\n", (int)st1);

    /* 释放注入脚 */
    HAL_GPIO_WritePin(GPIOC, GPIO_PIN_0, GPIO_PIN_SET);
    HAL_Delay(1);
    printf("inject: release SDA\r\n");

    /* 第二次恢复：应该成功 */
    st2 = i2c1_bus_recover();
    printf("recover(free)=%d\r\n", (int)st2);

    printf("ready=%d\r\n", (int)at24c02_wait_ready(50U));

    if (at24c02_read_byte(0x10, &v) == HAL_OK)
    {
        printf("read 0x10=%02X\r\n", v);
    }
    else
    {
        printf("read 0x10=FAIL\r\n");
    }

    /* 收尾：PC0 改输入，避免继续影响总线 */
    gpio.Mode = GPIO_MODE_INPUT;
    HAL_GPIO_Init(GPIOC, &gpio);
}

static void ee_stress_demo(void)
{
    uint32_t ok = 0;
    uint32_t fail = 0;
    uint32_t tmin = 0xFFFFFFFFU;
    uint32_t tmax = 0;
    uint32_t tsum = 0;
    uint16_t i;

    for (i = 0; i < 100U; i++)
    {
        uint8_t addr = (uint8_t)(0x80U + i);
        uint8_t val  = (uint8_t)(i * 3U);
        uint8_t rd   = 0;
        uint32_t t0;
        uint32_t dt;
        HAL_StatusTypeDef st;

        t0 = HAL_GetTick();
        st = at24c02_write_byte(addr, val);
        dt = HAL_GetTick() - t0;

        if ((st == HAL_OK) &&
            (at24c02_read_byte(addr, &rd) == HAL_OK) &&
            (rd == val))
        {
            ok++;
        }
        else
        {
            fail++;
        }

        if (dt < tmin) tmin = dt;
        if (dt > tmax) tmax = dt;
        tsum += dt;
    }

    printf("STRESS ok=%u fail=%u min=%ums max=%ums avg=%ums\r\n",
           (unsigned)ok, (unsigned)fail,
           (unsigned)tmin, (unsigned)tmax,
           (unsigned)(tsum / 100U));
}

static void ee_error_demo(void)
{
    uint8_t v = 0;
    HAL_StatusTypeDef st;
    uint32_t err;
    HAL_I2C_StateTypeDef state;

    /* 0x50 对 HAL 来说是 7 位地址 0x28，总线上没有这个器件 */
    st = HAL_I2C_Mem_Read(&hi2c1, 0x50U, 0x00U,
                          I2C_MEMADD_SIZE_8BIT,
                          &v, 1U, 20U);

    err   = HAL_I2C_GetError(&hi2c1);
    state = HAL_I2C_GetState(&hi2c1);

    printf("badaddr st=%d err=0x%lX state=%d\r\n",
           (int)st, (unsigned long)err, (int)state);

    /* 一次 NACK 后，总线应该还能正常用 */
    printf("ready_after=%d\r\n", (int)at24c02_wait_ready(50U));

    if (at24c02_read_byte(0x10, &v) == HAL_OK)
    {
        printf("read 0x10=%02X\r\n", v);
    }
    else
    {
        printf("read 0x10=FAIL\r\n");
    }
}

static void flash_demo(void)
{
    uint8_t id[3] = {0};
    HAL_StatusTypeDef st;

    st = w25q128_set_mode(SPI_POLARITY_HIGH, SPI_PHASE_2EDGE);
    if (st == HAL_OK)
    {
        st = w25q128_read_id(id);
    }
    printf("mode3: st=%d id=%02X %02X %02X\r\n",
           (int)st, id[0], id[1], id[2]);

    st = w25q128_set_mode(SPI_POLARITY_LOW, SPI_PHASE_1EDGE);
    if (st == HAL_OK)
    {
        st = w25q128_read_id(id);
    }
    printf("mode0: st=%d id=%02X %02X %02X\r\n",
           (int)st, id[0], id[1], id[2]);
}

static void flash_rw_demo(void)
{
    uint8_t before[16] = {0};
    uint8_t after[16]  = {0};
    uint8_t page[256];
    uint8_t back[256];
    uint8_t id[3] = {0};
    HAL_StatusTypeDef st;
    uint32_t t0;
    uint32_t dt;
    uint16_t i;
    uint8_t old_v = 0;
    uint8_t new_v = 0;
    uint8_t and_data = 0x0F;

    w25q128_set_mode(SPI_POLARITY_HIGH, SPI_PHASE_2EDGE);

    st = w25q128_read_id(id);
    printf("ID st=%d %02X %02X %02X\r\n", (int)st, id[0], id[1], id[2]);

    st = w25q128_read(0x000000U, before, 16U);
    printf("BEFORE st=%d: ", (int)st);
    for (i = 0; i < 16U; i++) printf("%02X ", before[i]);
    printf("\r\n");

    t0 = HAL_GetTick();
    st = w25q128_sector_erase(0x000000U);
    dt = HAL_GetTick() - t0;
    printf("ERASE st=%d %ums\r\n", (int)st, (unsigned)dt);

    w25q128_read(0x000000U, after, 16U);
    printf("AFTER ERASE: ");
    for (i = 0; i < 16U; i++) printf("%02X ", after[i]);
    printf("\r\n");

    for (i = 0; i < 256U; i++) page[i] = (uint8_t)i;

    t0 = HAL_GetTick();
    st = w25q128_page_program(0x000000U, page, 256U);
    dt = HAL_GetTick() - t0;
    printf("PAGE0 st=%d %ums\r\n", (int)st, (unsigned)dt);

    memset(back, 0, sizeof(back));
    st = w25q128_read(0x000000U, back, 256U);
    printf("PAGE0 verify=%s\r\n",
           ((st == HAL_OK) && (memcmp(page, back, 256U) == 0)) ? "OK" : "FAIL");

    for (i = 0; i < 256U; i++) page[i] = (uint8_t)(0xFFU - i);

    t0 = HAL_GetTick();
    st = w25q128_page_program(0x000100U, page, 256U);
    dt = HAL_GetTick() - t0;
    printf("PAGE1 st=%d %ums\r\n", (int)st, (unsigned)dt);

    memset(back, 0, sizeof(back));
    st = w25q128_read(0x000100U, back, 256U);
    printf("PAGE1 verify=%s\r\n",
           ((st == HAL_OK) && (memcmp(page, back, 256U) == 0)) ? "OK" : "FAIL");
           
           
           
           
    w25q128_read(0x000010U, &old_v, 1U);

    st = w25q128_page_program(0x000010U, &and_data, 1U);

    w25q128_read(0x000010U, &new_v, 1U);

    printf("AND: st=%d old=%02X write=%02X new=%02X expect=%02X\r\n",
           (int)st, old_v, and_data, new_v,
           (unsigned)(old_v & and_data));
}

static void param_demo(void)
{
    param_t p;
    param_src_t src;
    HAL_StatusTypeDef st;
    const char *name;
    uint16_t i;
    uint16_t print_len;

    st = param_load(&p, &src);

    if (st == HAL_OK)
    {
        if (src == PARAM_SRC_A)
        {
            name = "A";
        }
        else if (src == PARAM_SRC_B)
        {
            name = "B";
        }
        else
        {
            name = "none";
        }

        printf("PARAM src=%s seq=%lu len=%u data=",
               name,
               (unsigned long)p.seq,
               (unsigned)p.len);

        print_len = p.len;
        if (print_len > 8U)
        {
            print_len = 8U;
        }

        for (i = 0; i < print_len; i++)
        {
            printf("%02X ", p.data[i]);
        }
        printf("...\r\n");

        return;
    }

    /* 没有任何有效参数：写默认值 */
    printf("PARAM none, write default\r\n");

    memset(&p, 0, sizeof(p));
    p.len = 16U;

    for (i = 0; i < p.len; i++)
    {
        p.data[i] = (uint8_t)(0xA0U + i);
    }

    st = param_save(&p);
    printf("PARAM save st=%d\r\n", (int)st);
}
 #if PARAM_TEST_ENABLE
static void param_test_demo(void)
{
    param_t p;
    param_t p2;
    param_t p3;
    param_src_t src;
    param_src_t src2;
    param_src_t src3;
    HAL_StatusTypeDef st;
    uint32_t bad_addr;
    uint8_t bad = 0x00U;
    uint16_t i;

    w25q128_set_mode(SPI_POLARITY_HIGH, SPI_PHASE_2EDGE);

    st = param_load(&p, &src);
    printf("TEST load st=%d src=%d seq=%lu data0=%02X\r\n",
           (int)st, (int)src, (unsigned long)p.seq, p.data[0]);

    if (st != HAL_OK)
    {
        printf("TEST no valid param, skip\r\n");
        return;
    }

    /* 1. 保存一份新参数 */
    p.len = 16U;
    for (i = 0; i < p.len; i++)
    {
        p.data[i] = (uint8_t)(0xB0U + i);
    }

    st = param_save(&p);
    printf("TEST save new st=%d\r\n", (int)st);
    if (st != HAL_OK)
    {
        return;
    }

    /* 2. 重新加载，确认来源和 seq 变化 */
    st = param_load(&p2, &src2);
    printf("TEST after save st=%d src=%d seq=%lu data0=%02X\r\n",
           (int)st, (int)src2, (unsigned long)p2.seq, p2.data[0]);

    if (st != HAL_OK)
    {
        return;
    }

    /* 3. 破坏新槽的第一个数据字节 */
    if (src2 == PARAM_SRC_A)
    {
        bad_addr = PARAM_SLOT_A_ADDR + 12U;
    }
    else
    {
        bad_addr = PARAM_SLOT_B_ADDR + 12U;
    }

    st = w25q128_page_program(bad_addr, &bad, 1U);
    printf("TEST corrupt st=%d addr=0x%06lX\r\n",
           (int)st, (unsigned long)bad_addr);

    /* 4. 再加载，应该回退到旧槽 */
    st = param_load(&p3, &src3);
    printf("TEST fallback st=%d src=%d seq=%lu data0=%02X\r\n",
           (int)st, (int)src3, (unsigned long)p3.seq, p3.data[0]);

    if ((st == HAL_OK) && (src3 != src2))
    {
        printf("TEST fallback=%s\r\n", "OK");
    }
    else
    {
        printf("TEST fallback=%s\r\n", "FAIL");
    }

    /* 5. 把旧参数重新写回，修复坏槽 */
    if (st == HAL_OK)
    {
        st = param_save(&p3);
        printf("TEST restore st=%d\r\n", (int)st);
    }
}
#endif


uint8_t AppAdc_Read(uint16_t *pot_raw, uint16_t *temp_raw)
{
    uint32_t start;

    if ((pot_raw == NULL) || (temp_raw == NULL))
    {
        return 0U;
    }

    adc_done = 0U;

    if (HAL_ADC_Start_DMA(&hadc1, (uint32_t *)adc_buf, 2U) != HAL_OK)
    {
        return 0U;
    }

    start = HAL_GetTick();

    while (adc_done == 0U)
    {
        if ((HAL_GetTick() - start) >= 10U)
        {
            (void)HAL_ADC_Stop_DMA(&hadc1);
            return 0U;
        }
    }

    *pot_raw = adc_buf[0];
    *temp_raw = adc_buf[1];

    return 1U;
}

static void app_device_id_init(void)
{
    uint8_t buf[8];
    const uint8_t magic[4] = {'D', 'E', 'V', '1'};
    uint32_t id;

    g_device_id = APP_DEVICE_ID_DEFAULT;

    if (at24c02_init(&hi2c1) != HAL_OK)
    {
        g_i2c_errors++;
        printf("DEV ID: EEPROM init failed, default=0x%08lX\r\n",
               (unsigned long)g_device_id);
        return;
    }

    if ((at24c02_read(0x00U, buf, 8U) == HAL_OK) &&
        (memcmp(buf, magic, 4U) == 0))
    {
        id = ((uint32_t)buf[4] << 24) |
             ((uint32_t)buf[5] << 16) |
             ((uint32_t)buf[6] << 8)  |
             ((uint32_t)buf[7]);

        g_device_id = id;
        printf("DEV ID: loaded 0x%08lX\r\n", (unsigned long)id);
        return;
    }

    memcpy(buf, magic, 4U);
    buf[4] = (uint8_t)(APP_DEVICE_ID_DEFAULT >> 24);
    buf[5] = (uint8_t)(APP_DEVICE_ID_DEFAULT >> 16);
    buf[6] = (uint8_t)(APP_DEVICE_ID_DEFAULT >> 8);
    buf[7] = (uint8_t)(APP_DEVICE_ID_DEFAULT & 0xFFU);

    if (at24c02_write(0x00U, buf, 8U) == HAL_OK)
    {
        g_device_id = APP_DEVICE_ID_DEFAULT;
        printf("DEV ID: provisioned 0x%08lX\r\n", (unsigned long)g_device_id);
    }
    else
    {
        g_i2c_errors++;
        printf("DEV ID: write failed, default=0x%08lX\r\n",
               (unsigned long)g_device_id);
    }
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
  if (htim->Instance == TIM6)
  {
    
      
    
    #if W4_DEMO_ENABLE
        HAL_GPIO_TogglePin(Led_R_GPIO_Port, Led_R_Pin);
    #endif

    #if W6_RTOS_DEMO_ENABLE
        W6_RtosTimerISR();
    #endif
    
  }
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
