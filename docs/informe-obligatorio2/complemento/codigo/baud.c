  /* USER CODE BEGIN USART2_Init 2 */
  /* Aplicar el ensayo a 4800 incluso sin regenerar el codigo de CubeMX. */
  if (huart2.Init.BaudRate != 4800U)
  {
    huart2.Init.BaudRate = 4800U;
    if (HAL_UART_Init(&huart2) != HAL_OK)
    {
      Error_Handler();
    }
  }

  /* USER CODE END USART2_Init 2 */
