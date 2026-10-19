#include "app_control.h"

void app_control_iniciar(app_control_estado_t *estado)
{
    /* Valores iniciales de la etapa local, sin protocolo de configuracion aun. */
    *estado = (app_control_estado_t){.ultimo_resultado = US015_ERR_STATE,
        .umbral_1_mm = 200U, .umbral_2_mm = 600U};
}

static bool posterior(uint32_t candidato, uint32_t referencia)
{
    /* Orden modular, valido con menos de 2^31 intentos pendientes. */
    return candidato != referencia && (candidato - referencia) < 0x80000000U;
}

bool app_control_procesar(app_control_estado_t *estado,
                         const app_evento_medicion_t *evento)
{
    estado->intentos++;
    if (!estado->tiene_intento || posterior(evento->intento, estado->ultimo_intento)) {
        estado->tiene_intento = true;
        estado->ultimo_intento = evento->intento;
        estado->ultimo_origen = evento->origen;
        estado->ultimo_resultado = evento->resultado;
        estado->ultimo_intento_tick = evento->fin_tick;
    }
    if (evento->resultado != US015_OK) {
        estado->errores++;
        /* Conserva ultima valida y frecuencia, tambien antes de la primera. */
        return false;
    }

    if (estado->tiene_valida &&
        !posterior(evento->intento, estado->intento_ultima_valida)) return false;
    /* Una valida atrasada puede ser la ultima valida disponible aunque ya
     * haya llegado un ERROR mas nuevo. No borra el resultado de ese intento. */
    estado->ultima_valida = evento->medicion;
    estado->intento_ultima_valida = evento->intento;
    estado->tiene_valida = true;
    uint32_t mm = evento->medicion.distancia_mm;
    uint32_t semiperiodo = mm < estado->umbral_1_mm ? 100U :
        (mm < estado->umbral_2_mm ? 250U : 1000U);
    bool cambio = semiperiodo != estado->led.semiperiodo_ms;
    estado->led.semiperiodo_ms = semiperiodo;
    return cambio;
}

uint32_t app_control_antiguedad_ms(const app_control_estado_t *estado,
                                  uint32_t ahora_tick)
{
    return ahora_tick - estado->ultima_valida.tick;
}
