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
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "stdio.h"
#include "ringbuf.h"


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


/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */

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
    uint8_t ch = 'F';
    uint8_t tx = 0x55;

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
  MX_USART1_UART_Init();
  /* USER CODE BEGIN 2 */
  rb_init(&uart_rb);
  HAL_UART_Receive_IT(&huart1, (uint8_t *)&rx_byte, 1);

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */
      //HAL_UART_Transmit(&huart1, &tx, 1, 100U);
      //printf("hello\r\n");
      

    /* USER CODE BEGIN 3 */
      
              uint8_t b;
        uint32_t drained = 0;
      HAL_Delay(50);

        while (rb_get(&uart_rb, &b) == 0)
        {
            drained++;
            total_drained ++;
            
        }

        if (HAL_GetTick() - last_print >= 4000U)
        {
             last_print = HAL_GetTick();
        printf("rx=%u drained=%u used=%u drop=%u err=%u code=0x%08X\r\n",
               (unsigned)rx_count,
               (unsigned)total_drained,
               (unsigned)rb_used(&uart_rb),
               (unsigned)uart_rb.dropped,
               (unsigned)err_count,
               (unsigned)err_code);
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
       /* if((rx_byte == '\n' || rx_byte == '\r') && line_index > 0)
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
            */
        
        
        
       
        if (huart->ErrorCode == HAL_UART_ERROR_NONE)
    {
          rx_count++;
        rb_put(&uart_rb , rx_byte);
        
        HAL_UART_Receive_IT(&huart1, (uint8_t *)&rx_byte, 1);
       
        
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
             HAL_UART_Receive_IT(&huart1, (uint8_t *)&rx_byte, 1);
         
         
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
