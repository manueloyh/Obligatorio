#include "app_prueba_uart.h"
#include "uart_driver.h"
#include "serial_prueba.h"
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include <stdio.h>
#include <string.h>

typedef struct {
    bool boton;
    uint32_t numero;
    us015_status_t estado;
    us015_medicion_t dato;
    bool tiene_diagnostico;
    us015_diagnostico_t diagnostico;
} evento_t;
static QueueHandle_t s_eventos;
static uart_driver_t *s_uart;
volatile app_uart_diag_t app_uart_prueba;

static void enviar(const char *texto)
{
    /* Productor no espera cola llena: RX sigue consumiendo y reporta el fallo. */
    if (uart_enviar(s_uart, (const uint8_t *)texto, (uint16_t)strlen(texto), 0U) != UART_OK)
        app_uart_prueba.fallos_envio++;
}

bool app_prueba_uart_init(void)
{
    s_eventos = xQueueCreate(4U, sizeof(evento_t));
    if (!s_eventos) return false;
    s_uart = uart_instancia();
    if (uart_init(s_uart) != UART_OK) {
        vQueueDelete(s_eventos);
        s_eventos = NULL;
        return false;
    }
    app_uart_prueba.inicializada = true;
    return true;
}

static void publicar(const evento_t *evento)
{
    if (s_eventos && xQueueSend(s_eventos, evento, 0U) != pdTRUE) {
        taskENTER_CRITICAL();
        app_uart_prueba.eventos_descartados++;
        taskEXIT_CRITICAL();
    }
}
void app_prueba_uart_sensor(us015_status_t estado, const us015_medicion_t *dato,
                            const us015_diagnostico_t *diagnostico)
{
    evento_t evento = {.estado = estado};
    if (estado == US015_OK && dato) evento.dato = *dato;
    if (diagnostico) {
        evento.tiene_diagnostico = true;
        evento.diagnostico = *diagnostico;
    }
    publicar(&evento);
}
void app_prueba_uart_boton(uint32_t numero)
{
    evento_t evento = {.boton = true, .numero = numero};
    publicar(&evento);
}

static const char *nombre_sensor(us015_status_t estado)
{
    static const char *const nombres[] = {
        "OK", "PARAM", "STATE", "OCUPADO", "SIN_ECO", "ECO_INCOMPLETO",
        "ECHO_ALTO", "RANGO", "CAPTURA"
    };
    return (unsigned)estado < sizeof(nombres) / sizeof(nombres[0]) ? nombres[estado] : "DESCONOCIDO";
}

static void informar_linea(serial_linea_resultado_t resultado)
{
    if (resultado < SERIAL_INVALIDA) return;
    app_uart_prueba.errores_linea++;
    if (resultado == SERIAL_LARGA) enviar("ERR LARGA\r\n");
    else if (resultado == SERIAL_PERDIDA) enviar("ERR PERDIDA_RX\r\n");
    else if (resultado == SERIAL_INCOMPLETA) enviar("ERR INCOMPLETA\r\n");
    else enviar("ERR CARACTER\r\n");
}

void app_prueba_uart_task(void *argument)
{
    (void)argument;
    serial_linea_t linea = {0};
    serial_prueba_estado_t estado = {.sensor_estado = US015_ERR_STATE};
    char texto[UART_TX_MAX];
    app_uart_prueba.tarea_iniciada = true;
    enviar("TEST UART 9600 8N1: PING / ECO texto / ESTADO / CONFIG 0..100\r\n");
    for (;;) {
        /* Si un rearme fallo, se reintenta desde tarea sin bucle ocupado. */
        app_uart_prueba.rx_habilitada = uart_activar_rx(s_uart) == UART_OK;
        uart_rx_t byte;
        uart_status_t recibido = uart_recibir(s_uart, &byte, 20U);
        uint32_t ahora = (uint32_t)xTaskGetTickCount() * portTICK_PERIOD_MS;
        informar_linea(serial_linea_expirar(&linea, ahora));
        if (recibido == UART_OK) {
            serial_linea_resultado_t r = serial_linea_byte(&linea, byte.byte,
                                                          byte.discontinuidad, ahora);
            if (r == SERIAL_LISTA) {
                if (!serial_prueba_responder(&estado, linea.texto, texto, sizeof(texto)))
                    app_uart_prueba.errores_comando++;
                app_uart_prueba.comandos_ok = estado.comandos_ok;
                enviar(texto);
            } else informar_linea(r);
        }
        evento_t evento;
        /* Un evento por vuelta: RX y telemetria progresan bajo carga. */
        if (xQueueReceive(s_eventos, &evento, 0U) == pdTRUE) {
            if (evento.boton)
                (void)snprintf(texto, sizeof(texto), "TEST BOTON %lu\r\n", (unsigned long)evento.numero);
            else {
                estado.sensor_estado = (uint32_t)evento.estado;
                estado.ultima_valida = evento.estado == US015_OK;
                if (estado.ultima_valida) {
                    estado.distancia_mm = evento.dato.distancia_mm;
                    estado.tiene_valida = true;
                    (void)snprintf(texto, sizeof(texto), "TEST MEDICION n=%lu mm=%lu us=%lu\r\n",
                        (unsigned long)evento.dato.numero, (unsigned long)evento.dato.distancia_mm,
                        (unsigned long)evento.dato.pulso_us);
                } else (void)snprintf(texto, sizeof(texto), "TEST SENSOR ERROR %s\r\n", nombre_sensor(evento.estado));
            }
            enviar(texto);
            if (!evento.boton && evento.tiene_diagnostico) {
                const us015_diagnostico_t *d = &evento.diagnostico;
                int n = snprintf(texto, sizeof(texto),
                    "DIAG ECO r=%s sub=%lu baj=%lu us=%lu ms=%lu\r\n", d->motivo,
                    (unsigned long)d->inicio_us, (unsigned long)d->fin_us,
                    (unsigned long)d->pulso_us, (unsigned long)d->duracion_ms);
                if (n > 0 && (size_t)n < sizeof(texto)) enviar(texto);
                n = snprintf(texto, sizeof(texto),
                    "DIAG PIN irq=%u ahora=%u trig=%u cfg=%lx/%lx map=%lx f=%lx\r\n",
                    d->echo_en_irq ? 1U : 0U, d->echo_ahora ? 1U : 0U,
                    d->trig_ahora ? 1U : 0U, (unsigned long)d->echo_config,
                    (unsigned long)d->trig_config, (unsigned long)d->remap,
                    (unsigned long)d->flags);
                if (n > 0 && (size_t)n < sizeof(texto)) enviar(texto);
                n = snprintf(texto, sizeof(texto),
                    "DIAG CNT ok=%lu desb=%lu sin=%lu rear=%lu alto=%lu\r\n",
                    (unsigned long)d->capturas_ok, (unsigned long)d->desbordes_con_subida,
                    (unsigned long)d->sin_eco, (unsigned long)d->rearmes,
                    (unsigned long)d->rechazos_echo_alto);
                if (n > 0 && (size_t)n < sizeof(texto)) enviar(texto);
            }
        }
        app_uart_prueba.pila_libre_min_palabras = uxTaskGetStackHighWaterMark(NULL);
        app_uart_prueba.heap_libre_min_bytes = (uint32_t)xPortGetMinimumEverFreeHeapSize();
    }
}
