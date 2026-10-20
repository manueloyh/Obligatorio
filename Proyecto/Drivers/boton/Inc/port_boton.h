#ifndef PORT_BOTON_H
#define PORT_BOTON_H
#include <stdbool.h>
/* Interfaz interna STM32. init configura PB13/EXTI y se llama antes del
 * scheduler; pulsado entrega nivel logico; irq se deriva desde Core.
 * App no incluye este header ni decide polaridad o pines. */
bool port_boton_init(void);
bool port_boton_pulsado(void);
void port_boton_irq(void);
/* Port -> driver, aviso breve desde EXTI. No espera ni decide el antirrebote. */
void boton_cambio_desde_isr(void);
#endif
