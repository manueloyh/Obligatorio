/* Adaptacion fisica del LED externo. Core configura PB12 como salida;
 * este port realiza las escrituras HAL y mantiene el mapeo privado. */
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

/* Lectura/modificacion HAL del pin. La tarea LED serializa las ordenes;
 * el driver no asume que toggle sea una comunicacion entre tareas. */
void port_led_toggle(void)
{
    HAL_GPIO_TogglePin(PORT_LED_GPIO, PORT_LED_PIN);
}
