/* Protocolo puro de texto: RX usa el parser; Control usa formateadores.
 * No recibe bytes por ISR ni cambia el estado funcional. El encuadre esta
 * en serial_linea y la validacion de umbrales pertenece a app_control. */
#include "app_protocolo.h"
#include "uart_driver.h"
#include <stdio.h>
#include <string.h>

/* Consume solo digitos decimales. Verifica overflow ANTES de multiplicar;
 * signos, espacios y campo vacio se rechazan. Solo mueve cursor/salida al
 * tener numero valido; el llamador verifica el separador o fin esperado. */
static bool numero(const char **cursor, uint32_t *valor)
{
    const char *p = *cursor;
    if (*p < '0' || *p > '9') return false;
    uint32_t n = 0U;
    do {
        uint32_t digito = (uint32_t)(*p - '0');
        if (n > (UINT32_MAX - digito) / 10U) return false;
        n = n * 10U + digito;
        ++p;
    } while (*p >= '0' && *p <= '9');
    *cursor = p;
    *valor = n;
    return true;
}

/* Recibe texto completo con NUL, sin CR/LF. Construye un temporal: error
 * deja comando intacto. Aceptar SET_THRESH solo valida sintaxis uint32;
 * el orden y los limites20..4000 se comprueban cuando Control lo procesa. */
bool app_protocolo_parsear(const char *linea, app_evento_t *comando)
{
    app_evento_t nuevo = {0};
    if (strcmp(linea, "GET_STATUS") == 0) nuevo.tipo = APP_CMD_ESTADO;
    else if (strncmp(linea, "SET_THRESH,", 11U) == 0) {
        nuevo.tipo = APP_CMD_UMBRALES;
        const char *p = linea + 11U;
        if (!numero(&p, &nuevo.datos.umbrales.u1_mm) || *p != ',') return false;
        ++p;
        if (!numero(&p, &nuevo.datos.umbrales.u2_mm) || *p != '\0') return false;
    } else return false;
    *comando = nuevo;
    return true;
}

/* Uso interno con origenes ya validados por adquisicion. */
static char origen(app_origen_t valor) { return valor == APP_ORIGEN_BOTON ? 'B' : 'P'; }

/* snprintf devuelve cuanto habria escrito, sin NUL. Rechazar truncamiento
 * o excesoUART_TX_MAX evita enviar una trama cortada como si fuera completa. */
static size_t longitud(int n, size_t capacidad)
{
    return n > 0 && (size_t)n < capacidad && (unsigned)n <= UART_TX_MAX ? (size_t)n : 0U;
}

/* Telemetria por evento recibido, sin decidir su actualidad. Error no lleva
 * mm ficticios. P/B terminan ambas tramas; ya no se agrega tick de inicio. */
size_t app_protocolo_medicion(const app_evento_medicion_t *evento, char *texto, size_t capacidad)
{
    int n;
    if (evento->resultado == US015_OK)
        n = snprintf(texto, capacidad, "MEAS,%lu,%lu,%c\n",
            (unsigned long)evento->intento,
            (unsigned long)evento->medicion.distancia_mm, origen(evento->origen));
    else n = snprintf(texto, capacidad, "ERR,SENSOR,%lu,%u,%c\n",
            (unsigned long)evento->intento, (unsigned)evento->resultado, origen(evento->origen));
    return longitud(n, capacidad);
}

/* Fotografia de Control al procesar GET_STATUS. Son11campos tras STATUS:
 * valida,id/mm/origen/edad validos; id/resultado/origen del ultimo intento;
 * U1,U2 y semiperiodo. No es nivel del pin ni lectura nueva del sensor. */
size_t app_protocolo_estado(const app_control_estado_t *s, uint32_t ahora_ms,
                            char *texto, size_t capacidad)
{
    /* 'N' distingue ningun intento de los codigos reales0..8 del driver.
     * P/B son origenes; '-' indica ausencia. Los flags no se infieren de ID0. */
    char resultado = s->tiene_intento ? (char)('0' + s->ultimo_resultado) : 'N';
    int n = snprintf(texto, capacidad,
        "STATUS,%u,%lu,%lu,%c,%lu,%lu,%c,%c,%lu,%lu,%lu\n",
        s->tiene_valida ? 1U : 0U,
        (unsigned long)s->intento_ultima_valida,
        (unsigned long)s->ultima_valida.distancia_mm,
        s->tiene_valida ? origen(s->origen_ultima_valida) : '-',
        (unsigned long)(s->tiene_valida ? app_control_antiguedad_ms(s, ahora_ms) : 0U),
        (unsigned long)s->ultimo_intento, resultado,
        s->tiene_intento ? origen(s->ultimo_origen) : '-',
        (unsigned long)s->umbral_1_mm, (unsigned long)s->umbral_2_mm,
        (unsigned long)s->led.semiperiodo_ms);
    return longitud(n, capacidad);
}

/* Se llama despues de configurar: confirma valores ya aplicados en RAM,
 * no finalizacion fisica del LED ni recepcion remota de esta trama. */
size_t app_protocolo_ack(const app_control_estado_t *s, char *texto, size_t capacidad)
{
    int n = snprintf(texto, capacidad, "ACK,SET_THRESH,%lu,%lu\n",
        (unsigned long)s->umbral_1_mm, (unsigned long)s->umbral_2_mm);
    return longitud(n, capacidad);
}
