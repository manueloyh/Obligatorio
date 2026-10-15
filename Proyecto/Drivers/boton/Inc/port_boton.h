#ifndef PORT_BOTON_H
#define PORT_BOTON_H
#include <stdbool.h>
bool port_boton_init(void);
bool port_boton_pulsado(void);
void port_boton_irq(void);
/* Port -> driver, aviso breve desde EXTI. No espera ni decide el antirrebote. */
void boton_cambio_desde_isr(void);
#endif
