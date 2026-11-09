#ifndef APP_PROTOCOLO_H
#define APP_PROTOCOLO_H
#include <stddef.h>
#include "app_eventos.h"

/* Sintaxis ASCII exacta. Numeros uint32; rangos/orden se validan en Control.
 * false deja salida intacta. No inicia lecturas ni modifica estado funcional. */
bool app_protocolo_parsear(const char *linea, app_evento_t *comando);
/* Longitud sin NUL, con LF.
 * Cero: error/truncamiento; no enviar ese buffer.
 * Capacidad recomendada UART_TX_MAX+1 para admitir trama de128bytes mas NUL. */
size_t app_protocolo_medicion(const app_evento_medicion_t *evento, char *texto, size_t capacidad);
/* GET_STATUS: usa cache y edad; no pide una lectura nueva. ahora_ms es el
 * tick de1ms del proyecto. Separa valida e intento mas reciente. */
size_t app_protocolo_estado(const app_control_estado_t *estado, uint32_t ahora_ms,
                            char *texto, size_t capacidad);
/* Emitir despues de aplicar umbrales; confirma RAM, no entrega UART remota. */
size_t app_protocolo_ack(const app_control_estado_t *estado, char *texto, size_t capacidad);
/* Recupera solo un prefijo REQ completo y un ID no nulo; 0 si no es fiable. */
uint32_t app_protocolo_request_id(const char *linea);
/* Anteponer RSP en el mismo buffer. ID 0 conserva formato antiguo.
 * longitud es el resultado del formateador; 0 permanece error. */
size_t app_protocolo_respuesta(uint32_t id, char *texto, size_t capacidad, size_t longitud);
size_t app_protocolo_error(uint32_t id, const char *codigo, char *texto, size_t capacidad);
#endif
