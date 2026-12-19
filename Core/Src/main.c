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

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdio.h>
#include <string.h>
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
typedef enum
{
    I2C_IDLE,
    I2C_SELECTING,
    I2C_SELECTED,
    I2C_READING,
    I2C_READ_DONE,
    I2C_WRITING,
    I2C_WRITE_DONE,
    I2C_ERROR
} I2C_State;

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define PCF_ADDR    (0x48 << 1)
#define DAC_ENABLE  0x40
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
I2C_HandleTypeDef hi2c1;

UART_HandleTypeDef huart2;

/* USER CODE BEGIN PV */
/* Comunicacao I2C */
volatile I2C_State i2c_state = I2C_IDLE;

uint8_t i2c_tx[2];
uint8_t i2c_rx[2];

uint8_t canal;
uint8_t valor_dac;

/* Recepcao UART */
uint8_t rx_byte;
char comando[32];

volatile uint8_t pos_comando = 0;
volatile uint8_t comando_pronto = 0;
volatile uint8_t comando_longo = 0;

/* Transmissao UART */
char mensagem[128];
volatile uint8_t uart_ocupada = 0;

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_I2C1_Init(void);
static void MX_USART2_UART_Init(void);
/* USER CODE BEGIN PFP */
static void enviar(const char *texto);
static void executar_comando(void);
static void processar_i2c(void);

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
static void enviar(const char *texto)
{
    if (uart_ocupada)
        return;

    snprintf(mensagem, sizeof(mensagem),
             "%s", texto);

    uart_ocupada = 1;

    if (HAL_UART_Transmit_IT(
            &huart2,
            (uint8_t *)mensagem,
            strlen(mensagem)) != HAL_OK)
    {
        uart_ocupada = 0;
    }
}

static void executar_comando(void)
{
    unsigned int numero = 0;
    const char *p;

    if (comando_longo)
    {
        enviar("ERRO: caracteres.\r\n");
    }
    else if (strcmp(comando, "Read_AIN0") == 0 ||
             strcmp(comando, "Read_AIN1") == 0 ||
             strcmp(comando, "Read_AIN3") == 0)
    {
        canal = comando[8] - '0';

        i2c_tx[0] = DAC_ENABLE | canal;
        i2c_state = I2C_SELECTING;

        if (HAL_I2C_Master_Transmit_IT(
                &hi2c1, PCF_ADDR,
                i2c_tx, 1) != HAL_OK)
        {
            i2c_state = I2C_ERROR;
        }
    }
    else if (strncmp(comando, "Set_DAC_", 8) == 0)
    {
        p = comando + 8;

        if (*p == '\0')
        {
            enviar("ERRO: DAC deve ser 0 a 255.\r\n");
        }
        else
        {
            while (*p >= '0' && *p <= '9' &&
                   numero <= 255)
            {
                numero = numero * 10 +
                         (*p - '0');
                p++;
            }

            if (*p != '\0' || numero > 255)
            {
                enviar("ERRO: DAC deve ser 0 a 255.\r\n");
            }
            else
            {
                valor_dac = (uint8_t)numero;

                i2c_tx[0] = DAC_ENABLE;
                i2c_tx[1] = valor_dac;

                i2c_state = I2C_WRITING;

                if (HAL_I2C_Master_Transmit_IT(
                        &hi2c1, PCF_ADDR,
                        i2c_tx, 2) != HAL_OK)
                {
                    i2c_state = I2C_ERROR;
                }
            }
        }
    }
    else
    {
        enviar("Comando invalido.\r\n");
    }

    pos_comando = 0;
    comando_longo = 0;
    comando_pronto = 0;
}

static void processar_i2c(void)
{
    char texto[80];

    if (i2c_state == I2C_SELECTED)
    {
        i2c_state = I2C_READING;

        if (HAL_I2C_Master_Receive_IT(
                &hi2c1, PCF_ADDR,
                i2c_rx, 2) != HAL_OK)
        {
            i2c_state = I2C_ERROR;
        }
    }
    else if (i2c_state == I2C_READ_DONE &&
             !uart_ocupada)
    {
        snprintf(texto, sizeof(texto),
                 "AIN%u: %u\r\n",
                 (unsigned int)canal,
                 (unsigned int)i2c_rx[1]);

        enviar(texto);
        i2c_state = I2C_IDLE;
    }
    else if (i2c_state == I2C_WRITE_DONE &&
             !uart_ocupada)
    {
        snprintf(texto, sizeof(texto),
                 "Valor do DAC: %u\r\n",
                 (unsigned int)valor_dac);

        enviar(texto);
        i2c_state = I2C_IDLE;
    }
    else if (i2c_state == I2C_ERROR &&
             !uart_ocupada)
    {
        enviar("ERRO I2C: verifique as conexoes.\r\n");
        i2c_state = I2C_IDLE;
    }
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
  MX_I2C1_Init();
  MX_USART2_UART_Init();
  /* USER CODE BEGIN 2 */
  /* Habilita a recepcao UART por interrupcao */
  HAL_UART_Receive_IT(&huart2, &rx_byte, 1);

  /* Mensagem inicial */
  enviar("NUCLEO + PCF8591 | Read_AIN0, Read_AIN1, Read_AIN3, Set_DAC_0..255\r\n");
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
	  processar_i2c();

	  if (comando_pronto &&
		  i2c_state == I2C_IDLE &&
		  !uart_ocupada)
	  {
		  executar_comando();
	  }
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
  if (HAL_PWREx_ControlVoltageScaling(PWR_REGULATOR_VOLTAGE_SCALE1) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI;
  RCC_OscInitStruct.PLL.PLLM = 1;
  RCC_OscInitStruct.PLL.PLLN = 10;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV7;
  RCC_OscInitStruct.PLL.PLLQ = RCC_PLLQ_DIV2;
  RCC_OscInitStruct.PLL.PLLR = RCC_PLLR_DIV2;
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
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_4) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief I2C1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_I2C1_Init(void)
{

  /* USER CODE BEGIN I2C1_Init 0 */

  /* USER CODE END I2C1_Init 0 */

  /* USER CODE BEGIN I2C1_Init 1 */

  /* USER CODE END I2C1_Init 1 */
  hi2c1.Instance = I2C1;
  hi2c1.Init.Timing = 0x10D19CE4;
  hi2c1.Init.OwnAddress1 = 0;
  hi2c1.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
  hi2c1.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
  hi2c1.Init.OwnAddress2 = 0;
  hi2c1.Init.OwnAddress2Masks = I2C_OA2_NOMASK;
  hi2c1.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
  hi2c1.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
  if (HAL_I2C_Init(&hi2c1) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure Analogue filter
  */
  if (HAL_I2CEx_ConfigAnalogFilter(&hi2c1, I2C_ANALOGFILTER_ENABLE) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure Digital filter
  */
  if (HAL_I2CEx_ConfigDigitalFilter(&hi2c1, 0) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN I2C1_Init 2 */

  /* USER CODE END I2C1_Init 2 */

}

/**
  * @brief USART2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_USART2_UART_Init(void)
{

  /* USER CODE BEGIN USART2_Init 0 */

  /* USER CODE END USART2_Init 0 */

  /* USER CODE BEGIN USART2_Init 1 */

  /* USER CODE END USART2_Init 1 */
  huart2.Instance = USART2;
  huart2.Init.BaudRate = 115200;
  huart2.Init.WordLength = UART_WORDLENGTH_8B;
  huart2.Init.StopBits = UART_STOPBITS_1;
  huart2.Init.Parity = UART_PARITY_NONE;
  huart2.Init.Mode = UART_MODE_TX_RX;
  huart2.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart2.Init.OverSampling = UART_OVERSAMPLING_16;
  huart2.Init.OneBitSampling = UART_ONE_BIT_SAMPLE_DISABLE;
  huart2.AdvancedInit.AdvFeatureInit = UART_ADVFEATURE_NO_INIT;
  if (HAL_UART_Init(&huart2) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USART2_Init 2 */

  /* USER CODE END USART2_Init 2 */

}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};
  /* USER CODE BEGIN MX_GPIO_Init_1 */

  /* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOH_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(LD2_GPIO_Port, LD2_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin : B1_Pin */
  GPIO_InitStruct.Pin = B1_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_IT_FALLING;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(B1_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pin : LD2_Pin */
  GPIO_InitStruct.Pin = LD2_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(LD2_GPIO_Port, &GPIO_InitStruct);

  /* USER CODE BEGIN MX_GPIO_Init_2 */

  /* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */
/* Recepcao UART: monta o comando caractere por caractere */
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance != USART2)
        return;

    if (!comando_pronto)
    {
        if (rx_byte == '\r' || rx_byte == '\n')
        {
            if (pos_comando > 0 || comando_longo)
            {
                comando[pos_comando] = '\0';
                comando_pronto = 1;
            }
        }
        else if (pos_comando < sizeof(comando) - 1)
        {
            comando[pos_comando++] = (char)rx_byte;
        }
        else
        {
            comando_longo = 1;
        }
    }

    HAL_UART_Receive_IT(&huart2, &rx_byte, 1);
}

/* Conclusao da transmissao UART */
void HAL_UART_TxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART2)
        uart_ocupada = 0;
}

/* Conclusao da transmissao I2C */
void HAL_I2C_MasterTxCpltCallback(I2C_HandleTypeDef *hi2c)
{
    if (hi2c->Instance != I2C1)
        return;

    if (i2c_state == I2C_SELECTING)
        i2c_state = I2C_SELECTED;

    else if (i2c_state == I2C_WRITING)
        i2c_state = I2C_WRITE_DONE;
}

/* Conclusao da recepcao I2C */
void HAL_I2C_MasterRxCpltCallback(I2C_HandleTypeDef *hi2c)
{
    if (hi2c->Instance == I2C1 &&
        i2c_state == I2C_READING)
    {
        i2c_state = I2C_READ_DONE;
    }
}

/* Erro de comunicacao I2C */
void HAL_I2C_ErrorCallback(I2C_HandleTypeDef *hi2c)
{
    if (hi2c->Instance == I2C1)
        i2c_state = I2C_ERROR;
}

/* Erro UART: tenta reativar a recepcao */
void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART2)
    {
        HAL_UART_Receive_IT(&huart2, &rx_byte, 1);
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
