#include "serial_prueba.h"
#include <stdio.h>
#include <string.h>

serial_linea_resultado_t serial_linea_byte(serial_linea_t *p, uint8_t b,
                                          bool perdida, uint32_t ahora)
{
    serial_linea_resultado_t resultado = SERIAL_NADA;
    if (perdida) {
        p->longitud = 0U;
        p->descartar = true;
        resultado = SERIAL_PERDIDA;
    }
    if (p->omitir_lf && b == '\n' && !perdida) {
        p->omitir_lf = false;
        return SERIAL_NADA;
    }
    p->omitir_lf = false;
    if (b == '\r' || b == '\n') {
        p->omitir_lf = b == '\r';
        if (p->descartar) p->descartar = false;
        else if (p->longitud) {
            p->texto[p->longitud] = '\0';
            resultado = SERIAL_LISTA;
        }
        p->longitud = 0U;
        return resultado;
    }
    if (p->descartar) return resultado;
    if (b < 32U || b > 126U || p->longitud >= SERIAL_LINEA_MAX) {
        resultado = p->longitud >= SERIAL_LINEA_MAX ? SERIAL_LARGA : SERIAL_INVALIDA;
        p->descartar = true;
        p->longitud = 0U;
        return resultado;
    }
    p->texto[p->longitud++] = (char)b;
    p->ultimo_ms = ahora;
    return SERIAL_NADA;
}

serial_linea_resultado_t serial_linea_expirar(serial_linea_t *p, uint32_t ahora)
{
    return serial_linea_expirar_con_plazo(p, ahora, SERIAL_ENTRE_BYTES_MS);
}

serial_linea_resultado_t serial_linea_expirar_con_plazo(serial_linea_t *p,
                                                      uint32_t ahora, uint32_t plazo)
{
    if (p->longitud && (uint32_t)(ahora - p->ultimo_ms) >= plazo) {
        p->longitud = 0U;
        p->descartar = true; /* No ejecutar la cola de un comando viejo. */
        return SERIAL_INCOMPLETA;
    }
    return SERIAL_NADA;
}

bool serial_prueba_responder(serial_prueba_estado_t *s, const char *linea,
                            char *out, size_t capacidad)
{
    bool ok = true;
    int n;
    if (strcmp(linea, "PING") == 0) n = snprintf(out, capacidad, "PONG\r\n");
    else if (strncmp(linea, "ECO ", 4U) == 0 && linea[4] != '\0')
        n = snprintf(out, capacidad, "ECO %s\r\n", linea + 4U);
    else if (strcmp(linea, "ESTADO") == 0)
        n = snprintf(out, capacidad, "ESTADO cfg=%lu sensor=%lu mm=%lu valida=%u tiene=%u\r\n",
            (unsigned long)s->configuracion, (unsigned long)s->sensor_estado,
            (unsigned long)s->distancia_mm, s->ultima_valida ? 1U : 0U,
            s->tiene_valida ? 1U : 0U);
    else if (strncmp(linea, "CONFIG ", 7U) == 0) {
        const char *p = linea + 7U;
        uint32_t valor = 0U;
        ok = *p != '\0';
        for (; *p; ++p) {
            if (*p < '0' || *p > '9' || valor > 100U) { ok = false; break; }
            valor = valor * 10U + (uint32_t)(*p - '0');
        }
        if (valor > 100U) ok = false;
        if (ok) {
            s->configuracion = valor;
            n = snprintf(out, capacidad, "OK CONFIG %lu\r\n", (unsigned long)valor);
        } else n = snprintf(out, capacidad, "ERR CONFIG\r\n");
    } else {
        ok = false;
        n = snprintf(out, capacidad, "ERR COMANDO\r\n");
    }
    if (n < 0 || (size_t)n >= capacidad) return false;
    if (ok) s->comandos_ok++;
    return ok;
}
