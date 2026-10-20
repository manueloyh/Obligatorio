/* Driver logico del LED: validar uso y delegar nivel al port. No depende
 * de FreeRTOS, distancia o frecuencias. La tarea LED es su duena operativa. */
#include "led.h"
#include "port_led.h"
#include <stddef.h>

typedef enum { LED_ST_UNINIT = 0, LED_ST_IDLE } led_state_t;
struct led { led_state_t state; };
static struct led s_led;

/* Contrato comun de prender/apagar/toggle: objeto no nulo e inicializado.
 * No tocar hardware cuando no se cumple. El objeto se obtiene por instancia. */
static led_status_t validar(led_t *dev)
{
    if (dev == NULL) return LED_ERR_PARAM;
    if (dev->state != LED_ST_IDLE) return LED_ERR_STATE;
    return LED_OK;
}

/* Instancia estatica opaca; no reserva memoria en cada cambio del LED. */
led_t *led_instancia(void) { return &s_led; }

/* Una vez tras configurar GPIO: asegurar apagado antes de admitir ordenes. */
led_status_t led_init(led_t *dev)
{
    if (dev == NULL) return LED_ERR_PARAM;
    if (dev->state != LED_ST_UNINIT) return LED_ERR_STATE;
    port_led_write(false);
    dev->state = LED_ST_IDLE;
    return LED_OK;
}

/* Operacion inmediata: no inicia un parpadeo ni espera un semiperiodo. */
led_status_t led_prender(led_t *dev)
{
    led_status_t status = validar(dev);
    if (status != LED_OK) return status;
    port_led_write(true);
    return LED_OK;
}

/* Apaga a pedido de init/tarea/fallo, con la misma validacion que prender. */
led_status_t led_apagar(led_t *dev)
{
    led_status_t status = validar(dev);
    if (status != LED_OK) return status;
    port_led_write(false);
    return LED_OK;
}

/* Alterna una sola vez. La tarea decide cuando invocarlo; el port decide
 * como acceder al pin. No hay mutex porque hay un unico escritor operativo. */
led_status_t led_toggle(led_t *dev)
{
    led_status_t status = validar(dev);
    if (status != LED_OK) return status;
    port_led_toggle();
    return LED_OK;
}
