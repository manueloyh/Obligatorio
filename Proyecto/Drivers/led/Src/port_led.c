#include "port_led.h"
#include "main.h"

/* LED externo en PB12: alto enciende, bajo apaga. */
void port_led_write(bool encendido)
{
    HAL_GPIO_WritePin(LED_GPIO_Port, LED_Pin,
                      encendido ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

void port_led_toggle(void)
{
    HAL_GPIO_TogglePin(LED_GPIO_Port, LED_Pin);
}
