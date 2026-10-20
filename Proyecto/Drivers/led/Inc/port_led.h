#ifndef PORT_LED_H
#define PORT_LED_H

#include <stdbool.h>

/* Interfaz interna de plataforma; la aplicacion usa led.h.
 * write recibe encendido logico; el .c define polaridad/pin. Core prepara
 * GPIO antes de led_init. toggle cambia una vez, nunca temporiza. */
void port_led_write(bool encendido);
void port_led_toggle(void);

#endif
