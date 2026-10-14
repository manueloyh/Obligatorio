#ifndef PORT_LED_H
#define PORT_LED_H

#include <stdbool.h>

/* Interfaz interna de plataforma; la aplicacion usa led.h. */
void port_led_write(bool encendido);
void port_led_toggle(void);

#endif
