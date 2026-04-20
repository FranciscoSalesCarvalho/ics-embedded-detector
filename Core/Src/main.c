/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    main.c
  * @brief   PoC ICS — Controlador PID + Detector de Anomalia embarcado
  *          STM32 Nucleo-F767ZI
  ******************************************************************************
  * Arquitetura:
  *   TIM6 @ 100Hz  — loop de controle (PID + estimador + detector)
  *   TIM7 @ 1Hz    — dispara leitura do DS18B20 (1-Wire via USART6)
  *   USART3        — log serial para SCADA (Node-RED via bridge TCP)
  *   USART6        — comunicação 1-Wire half-duplex com DS18B20
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "tim.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdio.h>
#include <math.h>
#include <string.h>
#include "ds18b20.h"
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

/* --- Temperatura lida pelo DS18B20 --- */
float           temperatura  = -999.0f;  /* -999 = sensor sem resposta */
volatile uint8_t ds_read_flag = 0;       /* setado pelo TIM7 @ 1Hz     */

/* --- Parâmetros do processo (tanque de nível) --- */
#define Ts        0.01f    /* período de amostragem: 10ms (TIM6 @ 100Hz) */
#define A_TANK    0.05f    /* área da seção transversal do tanque (m²)   */
#define K_VALVE   0.003f   /* ganho da válvula de saída (coef. Torricelli)*/

/* --- Estado do processo --- */
float h_real      = 0.0f;  /* nível real simulado do tanque (m)          */
float h_meas      = 0.0f;  /* nível medido — pode ser adulterado          */
float h_ref       = 0.5f;  /* setpoint: manter 50cm de nível             */
float u_valve     = 0.0f;  /* sinal de controle: abertura da válvula [0,1]*/

/* --- Controlador PID --- */
float Kp = 2.0f;
float Ki = 0.8f;
float Kd = 0.05f;
float pid_integral = 0.0f;
float pid_prev_err = 0.0f;

/* --- Estimador de estado (modelo paralelo ao processo) --- */
float h_estimated = 0.0f;  /* nível estimado pelo modelo interno         */

/* --- Detector de anomalia por resíduo --- */
float   residuo          = 0.0f;  /* |h_estimated - h_meas|               */
#define THRESHOLD          0.05f  /* limiar de detecção: 5cm              */
uint8_t ataque_detectado = 0;     /* 1 = anomalia detectada               */

/* --- Injeção de ataque (controlada por software) --- */
uint8_t injetar_ataque = 1;       /* 0 = operação normal, 1 = ataque ativo*/
float   valor_falso    = 0.05f;   /* valor injetado quando ataque ativo   */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MPU_Config(void);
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

  /* USER CODE END 1 */

  /* MPU Configuration--------------------------------------------------------*/
  MPU_Config();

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
  MX_TIM6_Init();
  MX_USART3_UART_Init();
  MX_TIM7_Init();
  MX_USART6_UART_Init();
  /* USER CODE BEGIN 2 */
  HAL_TIM_Base_Start_IT(&htim6);   /* loop de controle @ 100Hz */
  HAL_TIM_Base_Start_IT(&htim7);   /* trigger DS18B20 @ 1Hz    */
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  char buf[160];
  while (1)
  {
      /* Lê DS18B20 quando TIM7 sinalizar (evita bloquear o loop de controle) */
      if (ds_read_flag) {
          ds_read_flag = 0;
          int16_t raw  = DS18B20_ReadTemp(&huart6);
          temperatura  = (raw != -32768) ? (raw / 100.0f) : -999.0f;
      }

      /* Log serial para o SCADA a cada 100ms */
      int len = snprintf(buf, sizeof(buf),
          "h_real=%.3f h_meas=%.3f h_est=%.3f res=%.3f u=%.3f atk=%d temp=%.2f\r\n",
          h_real, h_meas, h_estimated, residuo, u_valve,
          ataque_detectado, temperatura);

      HAL_UART_Transmit(&huart3, (uint8_t*)buf, len, HAL_MAX_DELAY);
      HAL_Delay(100);
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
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
  RCC_OscInitStruct.PLL.PLLN = 216;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ = 2;
  RCC_OscInitStruct.PLL.PLLR = 2;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Activate the Over-Drive mode
  */
  if (HAL_PWREx_EnableOverDrive() != HAL_OK)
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

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_7) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */

/**
  * @brief  Callbacks dos timers
  *         TIM6 — loop de controle a 100Hz
  *         TIM7 — flag de leitura do DS18B20 a 1Hz
  */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
    /* ------------------------------------------------------------------ */
    /* TIM6 @ 100Hz — loop de controle + estimador + detector             */
    /* ------------------------------------------------------------------ */
    if (htim->Instance == TIM6)
    {
        /* 1. Física do tanque (modelo de Torricelli) */
        float q_in  = u_valve;
        float q_out = K_VALVE * sqrtf(h_real + 1e-6f);
        h_real     += (Ts / A_TANK) * (q_in - q_out);
        h_real      = fmaxf(0.0f, fminf(h_real, 2.0f));

        /* 2. Leitura do sensor — ponto de injeção do ataque */
        h_meas = injetar_ataque ? valor_falso : h_real;

        /* 3. Controlador PID */
        float erro    = h_ref - h_meas;
        pid_integral += erro * Ts;
        float deriv   = (erro - pid_prev_err) / Ts;
        u_valve       = Kp*erro + Ki*pid_integral + Kd*deriv;
        pid_prev_err  = erro;
        u_valve       = fmaxf(0.0f, fminf(u_valve, 1.0f));

        /* 4. Estimador de estado (opera sobre u_valve, sem acesso a h_meas) */
        float q_out_est = K_VALVE * sqrtf(h_estimated + 1e-6f);
        h_estimated    += (Ts / A_TANK) * (u_valve - q_out_est);
        h_estimated     = fmaxf(0.0f, fminf(h_estimated, 2.0f));

        /* 5. Detector de anomalia por resíduo */
        residuo          = fabsf(h_estimated - h_meas);
        ataque_detectado = (residuo > THRESHOLD) ? 1 : 0;
    }

    /* ------------------------------------------------------------------ */
    /* TIM7 @ 1Hz — sinaliza leitura do DS18B20 para o loop principal     */
    /* ------------------------------------------------------------------ */
    if (htim->Instance == TIM7)
    {
        ds_read_flag = 1;
    }
}

/* USER CODE END 4 */

 /* MPU Configuration */

void MPU_Config(void)
{
  MPU_Region_InitTypeDef MPU_InitStruct = {0};

  /* Disables the MPU */
  HAL_MPU_Disable();

  /** Initializes and configures the Region and the memory to be protected
  */
  MPU_InitStruct.Enable = MPU_REGION_ENABLE;
  MPU_InitStruct.Number = MPU_REGION_NUMBER0;
  MPU_InitStruct.BaseAddress = 0x0;
  MPU_InitStruct.Size = MPU_REGION_SIZE_4GB;
  MPU_InitStruct.SubRegionDisable = 0x87;
  MPU_InitStruct.TypeExtField = MPU_TEX_LEVEL0;
  MPU_InitStruct.AccessPermission = MPU_REGION_NO_ACCESS;
  MPU_InitStruct.DisableExec = MPU_INSTRUCTION_ACCESS_DISABLE;
  MPU_InitStruct.IsShareable = MPU_ACCESS_SHAREABLE;
  MPU_InitStruct.IsCacheable = MPU_ACCESS_NOT_CACHEABLE;
  MPU_InitStruct.IsBufferable = MPU_ACCESS_NOT_BUFFERABLE;

  HAL_MPU_ConfigRegion(&MPU_InitStruct);
  /* Enables the MPU */
  HAL_MPU_Enable(MPU_PRIVILEGED_DEFAULT);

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
