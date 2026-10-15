#include "port_led.h"
#include "stm32f1xx_hal.h"

/* Mapeo privado de este port STM32. No depende de main.h. */
#define PORT_LED_GPIO GPIOB
#define PORT_LED_PIN  GPIO_PIN_12

/* LED externo en PB12: alto enciende, bajo apaga. */
void port_led_write(bool encendido)
{
    HAL_GPIO_WritePin(PORT_LED_GPIO, PORT_LED_PIN,
                      encendido ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

void port_led_toggle(void)
{
    HAL_GPIO_TogglePin(PORT_LED_GPIO, PORT_LED_PIN);
}
