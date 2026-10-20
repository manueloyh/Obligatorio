/* Maquina de encuadre ejecutada solo por RX: acumular o descartar hasta
 * terminador. La estructura es local a esa tarea, no necesita un mutex.
 * Separa el transporte de lineas de la gramatica GET_STATUS/SET_THRESH. */
#include "serial_linea.h"

/* Recibe un byte y su eventual discontinuidad. CR/LF cierran linea y CRLF
 * se unifica. LISTA deja texto con NUL disponible hasta que nuevos bytes lo
 * modifiquen; RX debe parsearlo inmediatamente y copiar el comando.
 * En error se pierde toda la linea, no solo el caracter que fallo. */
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
    /* Una linea danada nunca entrega un sufijo como comando. El terminador
     * de arriba es el unico que permite volver a aceptar texto. */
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

/* Se llama antes de incorporar el siguiente byte, aun si recibir devolvio
 * timeout. Solo una parcial con contenido vence. Restar uint32 tolera wrap;
 * ahora es el instante de consumo en tarea, no un timestamp del cable. */
serial_linea_resultado_t serial_linea_expirar(serial_linea_t *p, uint32_t ahora)
{
    if (p->longitud && (uint32_t)(ahora - p->ultimo_ms) >= SERIAL_ENTRE_BYTES_MS) {
        p->longitud = 0U;
        p->descartar = true; /* No ejecutar la cola de un comando viejo. */
        return SERIAL_INCOMPLETA;
    }
    return SERIAL_NADA;
}
