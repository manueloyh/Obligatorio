#include "app_control.h"

void app_control_iniciar(app_control_estado_t *estado)
{
    /* Defaults en RAM; Control puede reemplazarlos mediante SET_THRESH. */
    *estado = (app_control_estado_t){.ultimo_resultado = US015_ERR_STATE,
        .umbral_1_mm = 200U, .umbral_2_mm = 600U};
}

static bool posterior(uint32_t candidato, uint32_t referencia)
{
    /* Orden modular, valido con menos de 2^31 intentos pendientes. */
    return candidato != referencia && (candidato - referencia) < 0x80000000U;
}

static bool calcular_led(app_control_estado_t *estado)
{
    if (!estado->tiene_valida) return false;
    uint32_t mm = estado->ultima_valida.distancia_mm;
    uint32_t semiperiodo = mm < estado->umbral_1_mm ? 100U :
        (mm < estado->umbral_2_mm ? 250U : 1000U);
    bool cambio = semiperiodo != estado->led.semiperiodo_ms;
    estado->led.semiperiodo_ms = semiperiodo;
    return cambio;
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
    estado->origen_ultima_valida = evento->origen;
    estado->intento_ultima_valida = evento->intento;
    estado->tiene_valida = true;
    return calcular_led(estado);
}

bool app_control_configurar(app_control_estado_t *estado, uint32_t u1_mm,
                            uint32_t u2_mm, bool *cambio_led)
{
    if (u1_mm < 20U || u1_mm >= u2_mm || u2_mm > 4000U) return false;
    estado->umbral_1_mm = u1_mm;
    estado->umbral_2_mm = u2_mm;
    *cambio_led = calcular_led(estado);
    return true;
}

uint32_t app_control_antiguedad_ms(const app_control_estado_t *estado,
                                  uint32_t ahora_tick)
{
    return ahora_tick - estado->ultima_valida.tick;
}
