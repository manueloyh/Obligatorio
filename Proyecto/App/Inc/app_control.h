#ifndef APP_CONTROL_H
#define APP_CONTROL_H

#include <stdbool.h>
#include <stdint.h>
#include "us015.h"

typedef enum { APP_ORIGEN_PERIODICA, APP_ORIGEN_BOTON, APP_ORIGEN_WEB } app_origen_t;

/* Se copia a q_eventos. medicion solo tiene significado con US015_OK.
 * fin_tick corresponde a retorno del driver; medicion.tick a fin de la valida.
 * El orden de solicitud no se deduce de esos ticks ni del orden de recepcion. */
typedef struct {
    app_origen_t origen;
    us015_status_t resultado;
    uint32_t intento; /* Orden de admision en App; incluye errores sin TRIG. */
    uint32_t fin_tick;
    us015_medicion_t medicion;
} app_evento_medicion_t;

/* Cero significa apagado; los otros valores son tiempos entre alternancias. */
typedef struct { uint32_t semiperiodo_ms; } app_orden_led_t;

/* Estado propiedad exclusiva de Control despues del arranque. Los flags
 * distinguen ausencia de ID0 real; IDs/origenes de valida e intento son
 * independientes. La copia en app_integracion_diag es solo observacion. */
typedef struct {
    bool tiene_valida;
    bool tiene_intento;
    us015_medicion_t ultima_valida;
    app_origen_t origen_ultima_valida;
    uint32_t intento_ultima_valida;
    uint32_t ultimo_intento;
    app_origen_t ultimo_origen;
    us015_status_t ultimo_resultado;
    uint32_t ultimo_intento_tick;
    uint32_t intentos;
    uint32_t errores;
    uint32_t umbral_1_mm;
    uint32_t umbral_2_mm;
    app_orden_led_t led;
} app_control_estado_t;

/* Defaults200/600mm, sin medida ni intento y con orden LED apagada. */
void app_control_iniciar(app_control_estado_t *estado);
/* Solo Control modifica estado. true indica un cambio de orden para el LED. */
bool app_control_procesar(app_control_estado_t *estado,
                         const app_evento_medicion_t *evento);
/* Tick de 1 ms. Solo usar si tiene_valida; resta unsigned tolera wrap del tick. */
uint32_t app_control_antiguedad_ms(const app_control_estado_t *estado,
                                  uint32_t ahora_tick);
/* Solo Control. Valida ambos antes de modificar; false deja todo intacto. */
bool app_control_configurar(app_control_estado_t *estado, uint32_t u1_mm,
                            uint32_t u2_mm, bool *cambio_led);

#endif
