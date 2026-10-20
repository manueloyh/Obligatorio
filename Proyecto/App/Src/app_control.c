/* Logica de estado, sin HAL ni esperas. Inicializada antes del scheduler y
 * ejecutada luego solo por Control; los lectores entregan copias por cola. */
#include "app_control.h"

/* Sin valida: semiperiodo0 y LED apagado. ultimo_resultado interno STATE no
 * equivale a un intento real: tiene_intento=false se publica como N. */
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

/* Recalcula la orden, no la salida fisica. Devuelve si cambia el semiperiodo
 * para evitar reiniciar fase con medidas de la misma banda. 100/250/1000ms
 * son medias ondas: los ciclos completos son5/2/0,5Hz respectivamente. */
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

/* Registra un resultado recibido. Intento mas nuevo y valida mas nueva
 * avanzan por separado: un error nuevo puede coexistir con valida anterior.
 * Los contadores cuentan eventos recibidos, incluso atrasados; no conocen
 * eventos descartados antes de llegar. true solo significa nueva orden LED. */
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

/* Aplica ambos umbrales o ninguno. Sintaxis ya validada por RX, semantica
 * aqui. No mide ni persiste en Flash; recalcula con la ultima valida.
 * false conserva estado y salida cambio_led; el llamador solo la usa en exito. */
bool app_control_configurar(app_control_estado_t *estado, uint32_t u1_mm,
                            uint32_t u2_mm, bool *cambio_led)
{
    if (u1_mm < 20U || u1_mm >= u2_mm || u2_mm > 4000U) return false;
    estado->umbral_1_mm = u1_mm;
    estado->umbral_2_mm = u2_mm;
    *cambio_led = calcular_led(estado);
    return true;
}

/* Usar solo con tiene_valida. A1kHz un tick es1ms; resta modular, no hora
 * de calendario. La antiguedad tambien vuelve a0 cada2^32ms. */
uint32_t app_control_antiguedad_ms(const app_control_estado_t *estado,
                                  uint32_t ahora_tick)
{
    return ahora_tick - estado->ultima_valida.tick;
}
