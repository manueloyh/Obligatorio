#include "port_boton.h"
#include "main.h"

bool port_boton_init(void)
{
    __HAL_RCC_AFIO_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();
    GPIO_InitTypeDef gpio = {0};
    gpio.Pin = BOTON_Pin;
    gpio.Mode = GPIO_MODE_IT_RISING_FALLING;
    gpio.Pull = GPIO_PULLUP;
    HAL_GPIO_Init(BOTON_GPIO_Port, &gpio);
    __HAL_GPIO_EXTI_CLEAR_IT(BOTON_Pin);
    HAL_NVIC_SetPriority(EXTI15_10_IRQn, 5U, 0U);
    HAL_NVIC_EnableIRQ(EXTI15_10_IRQn);
    return true;
}

bool port_boton_pulsado(void)
{
    return HAL_GPIO_ReadPin(BOTON_GPIO_Port, BOTON_Pin) == GPIO_PIN_RESET;
}

void port_boton_irq(void)
{
    /* El vector es compartido: atender y limpiar solo nuestra linea 13. */
    if (__HAL_GPIO_EXTI_GET_IT(BOTON_Pin) != 0U) {
        __HAL_GPIO_EXTI_CLEAR_IT(BOTON_Pin);
        boton_cambio_desde_isr();
    }
}
