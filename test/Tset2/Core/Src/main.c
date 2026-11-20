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
#include "adc.h"
#include "dma.h"
#include "tim.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "stdio.h"
#include "ringbuf.h"
#include "crc16.h"
#include "protocol.h"


/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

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


/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */
static uint32_t adc_read_avg(uint8_t n);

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
  /* USER CODE BEGIN 2 */
  rb_init(&uart_rb);
  HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_1);
  
   protocol_init();
   
   seq_errors = 0;
    seq_started = 0;
    expected_seq = 0;
    
    HAL_TIM_Base_Start_IT(&htim6);
    
    HAL_TIM_IC_Start_IT(&htim2, TIM_CHANNEL_1);
    
          
  
  
  //HAL_UART_Receive_IT(&huart1, (uint8_t *)&rx_byte, 1);
  HAL_UARTEx_ReceiveToIdle_DMA(&huart1 , dma_buf , sizeof((dma_buf)));

    static uint32_t last_Print = 0;

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
      
      
      if ((HAL_GetTick() - t_adc >= 10U) && (adc_busy == 0U))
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

            int32_t t10 = ((int32_t)mv_temp - 760) * 4 + 250;   /* 0.1°C */

            printf("%u %ld\r\n", (unsigned)mv_pot, (long)t10);
        }
      
      
      /*if (HAL_GetTick() - last_adc >= 500U)
        {
            last_adc = HAL_GetTick();

            uint32_t raw = adc_read_avg(16);
            uint32_t mv  = (raw * 3300U + 2047U) / 4095U;

            printf("adc=%4u mv=%4u\r\n", (unsigned)raw, (unsigned)mv);
        }  */
      
      
      if(HAL_GetTick() - last_Print >= 1000U)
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
            
        }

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
  /*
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
    
}        */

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
        /* ��ѯ״̬ */
        break;

    default:
        /* δ֪���� */
        break;
    }

    (void)data_len;
}


void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
    if (htim->Instance == TIM6)
    {
        HAL_GPIO_TogglePin(Led_R_GPIO_Port, Led_R_Pin);
    }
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


/* USER CODE END 4 */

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
