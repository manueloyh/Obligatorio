/* PB13 activo bajo. Esta capa adapta GPIO/EXTI a un aviso del driver;
 * no cuenta pulsaciones ni implementa la espera de antirrebote. */
#include "port_boton.h"
#include "stm32f1xx_hal.h"

/* Mapeo privado de este port STM32. No depende de main.h. */
#define PORT_BOTON_GPIO GPIOB
#define PORT_BOTON_PIN  GPIO_PIN_13

/* Configuracion fina de ambos flancos: la generacion base del IOC no basta
 * para confirmar liberacion. Limpiar pending previo evita avisos viejos.
 * Prioridad5 respeta el limite FromISR; listo del driver guarda el arranque. */
bool port_boton_init(void)
{
    __HAL_RCC_AFIO_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();
    GPIO_InitTypeDef gpio = {0};
    gpio.Pin = PORT_BOTON_PIN;
    gpio.Mode = GPIO_MODE_IT_RISING_FALLING;
    gpio.Pull = GPIO_PULLUP;
    HAL_GPIO_Init(PORT_BOTON_GPIO, &gpio);
    __HAL_GPIO_EXTI_CLEAR_IT(PORT_BOTON_PIN);
    HAL_NVIC_SetPriority(EXTI15_10_IRQn, 5U, 0U);
    HAL_NVIC_EnableIRQ(EXTI15_10_IRQn);
    return true;
}

/* Traduce nivel electrico bajo a significado logico presionado. */
bool port_boton_pulsado(void)
{
    return HAL_GPIO_ReadPin(PORT_BOTON_GPIO, PORT_BOTON_PIN) == GPIO_PIN_RESET;
}

/* Core llama desde EXTI15_10_IRQHandler. Reconocer solo nuestra linea,
 * limpiar su pending y avisar; no atender otras lineas del vector compartido. */
void port_boton_irq(void)
{
    /* El vector es compartido: atender y limpiar solo nuestra linea 13. */
    if (__HAL_GPIO_EXTI_GET_IT(PORT_BOTON_PIN) != 0U) {
        __HAL_GPIO_EXTI_CLEAR_IT(PORT_BOTON_PIN);
        boton_cambio_desde_isr();
    }
}
