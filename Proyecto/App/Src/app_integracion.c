/* Integracion de la aplicacion final.
 * main llama init antes del scheduler; luego cada tarea conserva su bucle.
 * Flujo: Periodica/Boton -> adquisicion -> eventos -> Control -> LED/TX.
 * RX agrega comandos a eventos; TX es el unico consumidor serial.
 * Las colas transportan copias. Los diagnosticos solo se miran en debugger. */
#include "app_integracion.h"
#include "app_adquisicion.h"
#include "app_eventos.h"
#include "boton.h"
#include "led.h"
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include <stddef.h>
#include "app_protocolo.h"
#include "app_uart_tx.h"
#include "serial_linea.h"
#include "uart_driver.h"
#include <string.h>

/*4 eventos copiados. Dimension real medida en el ELF; no asumir sizeof(enum).
 * Envio desde tarea con espera maxima de20ms, descarte contado al vencer. */
#define EVENTOS_CAPACIDAD 4U
#define PERIODO_MS 3000U

volatile app_integracion_diag_t app_integracion_diag;
/* Recursos privados: ningun productor modifica directamente s_control.
 * La cola de eventos conserva orden de llegada, que puede diferir del ID
 * asignado antes de leer; app_control resuelve esa diferencia. */
static QueueHandle_t s_eventos;
static QueueHandle_t s_led_orden;
static QueueHandle_t s_w_mailbox;
/* Exclusivos de Control: nunca consultados por Adquisicion. */
static uint32_t s_w_id;
static char s_w_respuesta[UART_TX_MAX + 1U];
static size_t s_w_longitud;
static TickType_t s_w_reintento;
/* Solo Control: RX comunica disponibilidad por la cola, nunca por diagnosticos. */
static bool s_rx_lista, s_configurada;
static TickType_t s_boot_proximo;
static bool vencido(TickType_t ahora, TickType_t fecha)
{
    return (uint32_t)(ahora - fecha) < 0x80000000U;
}
static boton_t *s_boton;
static led_t *s_led;
static TaskHandle_t s_periodica_handle, s_boton_handle;
static TaskHandle_t s_control_handle, s_led_handle;
static app_control_estado_t s_control; /* Unico escritor operativo: Control. */
static uart_driver_t *s_uart;
static TaskHandle_t s_uart_rx_handle, s_uart_tx_handle;

/* Solo Control. El formateador puede devolver cero por truncamiento.
 * uart_enviar copia la trama; espera0 evita frenar Control por TX llena.
 * Encolar no significa que la PC ya la haya recibido. */
static void enviar_control(const char *texto, size_t longitud)
{
    if (longitud == 0U || longitud > UART_TX_MAX ||
        uart_enviar(s_uart, (const uint8_t *)texto, (uint16_t)longitud, 0U) != UART_OK)
        app_integracion_diag.fallos_envio_control++;
}

/* Solo RX, para errores locales de encuadre/parser/publicacion.
 * Usa la misma cola TX que Control; no transmite directamente por HAL. */
static void enviar_rx(const char *texto)
{
    size_t longitud = strlen(texto);
    if (longitud == 0U || longitud > UART_TX_MAX ||
        uart_enviar(s_uart, (const uint8_t *)texto, (uint16_t)longitud, 0U) != UART_OK)
        app_integracion_diag.fallos_envio_rx++;
}

/* Solo errores de una linea completa; encuadre danado no recupera IDs. */
static void error_comando_rx(uint32_t id, const char *codigo)
{
    char texto[UART_TX_MAX + 1U];
    if (app_protocolo_error(id, codigo, texto, sizeof(texto)) != 0U)
        enviar_rx(texto);
    else app_integracion_diag.fallos_envio_rx++;
}

/* Traduce un error del encuadrador a texto. NADA/LISTA no son fallos.
 * La propia respuesta puede perderse si TX no tiene lugar. */
static void error_linea(serial_linea_resultado_t resultado)
{
    if (resultado < SERIAL_INVALIDA) return;
    app_integracion_diag.errores_linea++;
    if (resultado == SERIAL_LARGA) enviar_rx("ERR,LINE_LONG\n");
    else if (resultado == SERIAL_PERDIDA) enviar_rx("ERR,RX_LOSS\n");
    else if (resultado == SERIAL_INCOMPLETA) enviar_rx("ERR,INCOMPLETE\n");
    else enviar_rx("ERR,CHAR\n");
}

/* Tarea RX, prioridad1/pila384. El driver entrega bytes; esta tarea decide
 * donde termina una linea y si es un comando. No cambia umbrales ni mide.
 * Espera byte20ms; una linea parcial vence a200ms observados por la tarea.
 * Tras dano descarta hasta terminador, para no ejecutar un sufijo corrupto.
 * Solo comandos completos y sintacticamente validos llegan a Control. */
static void tarea_uart_rx(void *argument)
{
    (void)argument;
    serial_linea_t linea = {0};
    bool disponibilidad_publicada = false;
    for (;;) {
        /* La activacion es repetible: tambien recupera un rearme fallido.
         * Si no puede habilitar, cede CPU en lugar de girar sin espera. */
        bool rx_habilitada = uart_activar_rx(s_uart) == UART_OK;
        app_integracion_diag.rx_habilitada = rx_habilitada;
        if (!rx_habilitada) {
            vTaskDelay(pdMS_TO_TICKS(20U));
            continue;
        }
        if (!disponibilidad_publicada) {
            const app_evento_t lista = {.tipo=APP_EVENTO_RX_LISTA};
            disponibilidad_publicada = xQueueSend(s_eventos, &lista, 0) == pdTRUE;
            /* Reintentar si esta llena sin detener el consumo de bytes. */
        }
        uart_rx_t byte;
        uart_status_t recibido = uart_recibir(s_uart, &byte, 20U);
        uint32_t ahora = (uint32_t)xTaskGetTickCount() * portTICK_PERIOD_MS;
        /* Se comprueba ANTES de incorporar el byte: un terminador tardio
         * no debe ejecutar una linea que ya vencio. No es tiempo en cable. */
        error_linea(serial_linea_expirar(&linea, ahora));
        if (recibido == UART_OK) {
            bool ya_descartando = linea.descartar;
            serial_linea_resultado_t r = serial_linea_byte(&linea, byte.byte,
                                                          byte.discontinuidad, ahora);
            if (r == SERIAL_LISTA) {
                /* El parser valida gramatica. Los rangos de SET_THRESH
                 * se validan despues en Control. La cola copia el comando. */
                app_evento_t comando;
                if (!app_protocolo_parsear(linea.texto, &comando)) {
                    app_integracion_diag.errores_comando++;
                    error_comando_rx(app_protocolo_request_id(linea.texto), "COMMAND");
                } else if (xQueueSend(s_eventos, &comando,
                           pdMS_TO_TICKS(APP_EVENTOS_ESPERA_PUBLICAR_MS)) != pdTRUE) {
                    app_integracion_diag.eventos_descartados_rx++;
                    error_comando_rx(comando.request_id, "EVENT_QUEUE");
                }
            } else if (!(ya_descartando && r == SERIAL_PERDIDA)) {
                /* Una sola notificacion de perdida por linea descartada:
                 * no alimentar una tormenta TX con cada byte perdido. */
                error_linea(r);
            }
        } else if (recibido != UART_TIMEOUT) vTaskDelay(pdMS_TO_TICKS(20U));
        app_integracion_diag.pila_uart_rx = uxTaskGetStackHighWaterMark(NULL);
    }
}

/* Tarea Periodica, prioridad2/pila384. Lee al arrancar y despues segun una
 * referencia absoluta de3s; no espera3s adicionales al terminar la lectura.
 * La adquisicion puede bloquear en el driver y luego hasta20ms al publicar.
 * false cuenta un fallo de publicacion/contrato de App; un error del sensor
 * que se logro encolar sigue siendo un evento correctamente publicado. */
/* P conserva calendario absoluto; W usa la misma pila y el mutex del driver.
 * Un fallo de mailbox conserva resultado separado de las lecturas P. */
static void tarea_periodica(void *argument)
{
    (void)argument;
    const TickType_t periodo = pdMS_TO_TICKS(PERIODO_MS);
    TickType_t proxima = xTaskGetTickCount(), reintento = 0;
    uint32_t pedido = 0, aviso = 0;
    bool pendiente = false;
    app_evento_t resultado = {0};
    for (;;) {
        TickType_t ahora = xTaskGetTickCount();
        if (pendiente && vencido(ahora, reintento)) {
            if (xQueueSend(s_w_mailbox, &resultado, 0) != pdTRUE) {
                aviso = resultado.request_id;
                app_integracion_diag.fallos_mailbox_w++;
            }
            pendiente = false;
        }
        if (aviso != 0U && xTaskNotify(s_control_handle, aviso,
                                      eSetValueWithoutOverwrite) == pdPASS) aviso = 0U;
        if (!pendiente && aviso == 0U && pedido == 0U)
            (void)xTaskNotifyWait(0, UINT32_MAX, &pedido, 0);
        if (pedido != 0U && !pendiente && aviso == 0U) {
            resultado = (app_evento_t){.tipo=APP_EVENTO_SENSOR, .request_id=pedido};
            if (!app_adquisicion_leer(APP_ORIGEN_WEB, &resultado.datos.sensor))
                aviso = pedido;
            else if (xQueueSend(s_w_mailbox, &resultado, 0) != pdTRUE) {
                pendiente = true;
                reintento = xTaskGetTickCount() + pdMS_TO_TICKS(20U);
            }
            pedido = 0U;
        }
        ahora = xTaskGetTickCount();
        if (vencido(ahora, proxima)) {
            if (!app_adquisicion_ejecutar(APP_ORIGEN_PERIODICA))
                app_integracion_diag.fallos_periodica++;
            ahora = xTaskGetTickCount();
            /* Una sola P atrasada, sin rafaga; soporta wrap con atrasos <2^31. */
            proxima += ((ahora - proxima) / periodo + 1U) * periodo;
        }
        app_integracion_diag.pila_periodica = uxTaskGetStackHighWaterMark(NULL);
        ahora = xTaskGetTickCount();
        TickType_t espera = vencido(ahora, proxima) ? 0 : proxima - ahora;
        if (pendiente) {
            TickType_t restante = vencido(ahora, reintento) ? 0 : reintento - ahora;
            if (restante < espera) espera = restante;
        }
        if (aviso != 0U && espera > pdMS_TO_TICKS(20U)) espera = pdMS_TO_TICKS(20U);
        if (pendiente || aviso != 0U) vTaskDelay(espera);
        else (void)xTaskNotifyWait(0, UINT32_MAX, &pedido, espera);
    }
}

/* Tarea Boton, prioridad3/pila384. Espera hasta1s por presion estable;
 * TIMEOUT es normal y vuelve a esperar. Cada pulsacion llama a la misma
 * adquisicion que Periodica, sin tocar su calendario. No acumula backlog.
 * Un fallo de API distinto del timeout suspende esta tarea para no insistir
 * fuera de contrato; no hay recuperacion automatica de esa suspension. */
static void tarea_boton(void *argument)
{
    (void)argument;
    for (;;) {
        boton_evento_t pulsacion;
        boton_status_t resultado = boton_esperar_pulsacion(s_boton, &pulsacion, 1000U);
        if (resultado == BOTON_OK) {
            app_integracion_diag.pulsaciones++;
            if (!app_adquisicion_ejecutar(APP_ORIGEN_BOTON))
                app_integracion_diag.fallos_boton++;
        } else if (resultado != BOTON_TIMEOUT) {
            app_integracion_diag.fallos_boton++;
            vTaskSuspend(NULL);
        }
        app_integracion_diag.pila_boton = uxTaskGetStackHighWaterMark(NULL);
    }
}

/* La medida W se procesa una sola vez. Si TX esta llena, Control conserva
 * la respuesta serializada y el ID activo hasta un unico reintento de envio. */
static void cerrar_w(size_t longitud)
{
    s_w_longitud = longitud;
    if (longitud == 0U || uart_enviar(s_uart, (const uint8_t *)s_w_respuesta,
                                    (uint16_t)longitud, 0) != UART_OK) {
        app_integracion_diag.fallos_envio_control++;
        s_w_reintento = xTaskGetTickCount() + pdMS_TO_TICKS(20U);
        if (longitud != 0U) return;
    }
    s_w_longitud = 0; s_w_id = 0;
}

/* El mailbox trae la medida; la notificacion avisa un fallo de publicacion.
 * Control compara ambos con el ID activo antes de liberar el turno W. */
static void revisar_w(void)
{
    uint32_t fallo = 0;
    (void)xTaskNotifyWait(0, UINT32_MAX, &fallo, 0);
    app_evento_t resultado;
    bool disponible = xQueueReceive(s_w_mailbox, &resultado, 0) == pdTRUE;
    if (disponible && s_w_id != 0U && resultado.request_id == s_w_id && s_w_longitud == 0U) {
        /* El resultado activo tiene prioridad, pero un aviso simultaneo
         * (del mismo ID o antiguo) sigue siendo una anomalia de coordinacion. */
        if (fallo != 0U) app_integracion_diag.fallos_control++;
        bool cambio = app_control_procesar(&s_control, &resultado.datos.sensor);
        if (cambio) (void)xQueueOverwrite(s_led_orden, &s_control.led);
        size_t n = app_protocolo_medicion(&resultado.datos.sensor,
                                         s_w_respuesta, sizeof(s_w_respuesta));
        cerrar_w(app_protocolo_respuesta(s_w_id, s_w_respuesta, sizeof(s_w_respuesta), n));
        app_integracion_diag.control = s_control;
    } else if (fallo != 0U && fallo == s_w_id && s_w_longitud == 0U) {
        /* Un resultado ajeno se descarta; solo el aviso activo autoriza
         * cerrar esta W con INTERNAL. Nunca libera otra W por un ID viejo. */
        if (disponible) app_integracion_diag.fallos_control++;
        cerrar_w(app_protocolo_error(s_w_id, "INTERNAL", s_w_respuesta, sizeof(s_w_respuesta)));
    } else if (disponible || fallo != 0U) app_integracion_diag.fallos_control++;
    if (s_w_longitud != 0U && vencido(xTaskGetTickCount(), s_w_reintento)) {
        if (uart_enviar(s_uart, (const uint8_t *)s_w_respuesta,
                       (uint16_t)s_w_longitud, 0) != UART_OK)
            app_integracion_diag.fallos_envio_control++;
        s_w_longitud = 0;
        s_w_id = 0;
    }
}

/* Tarea Control, prioridad1/pila384. Unico escritor operativo de s_control.
 * Espera eventos copiados hasta 20 ms para atender tambien W y BOOT.
 * Los resultados del sensor actualizan el cache;
 * GET_STATUS solo consulta; SET_THRESH valida/aplica y recalcula con el cache.
 * Publica LED unicamente si cambia su semiperiodo y encola tramas sin esperar.
 * No retiene el mutex del sensor ni hace parpadeos o TX por sondeo. */
static void tarea_control(void *argument)
{
    (void)argument;
    for (;;) {
        revisar_w();
        TickType_t ahora_boot = xTaskGetTickCount();
        if (s_rx_lista && !s_configurada && vencido(ahora_boot, s_boot_proximo)) {
            enviar_control("BOOT,2\n", sizeof("BOOT,2\n") - 1U);
            /* TX llena tambien espera 2 s; no acumular anuncios atrasados. */
            s_boot_proximo = ahora_boot + pdMS_TO_TICKS(2000U);
        }
        app_evento_t evento;
        if (xQueueReceive(s_eventos, &evento, pdMS_TO_TICKS(20U)) == pdTRUE) {
            bool cambio_led = false;
            char texto[UART_TX_MAX + 1U];
            if (evento.tipo == APP_EVENTO_RX_LISTA) {
                if (!s_rx_lista) {
                    s_rx_lista = true;
                    s_boot_proximo = xTaskGetTickCount();
                }
            } else if (evento.tipo == APP_EVENTO_SENSOR) {
                cambio_led = app_control_procesar(&s_control, &evento.datos.sensor);
                /* Se informa tambien un resultado atrasado; que produzca
                 * telemetria no significa que haya reemplazado la valida. */
                enviar_control(texto, app_protocolo_medicion(&evento.datos.sensor,
                                                            texto, sizeof(texto)));
            } else if (evento.tipo == APP_CMD_ESTADO) {
                app_integracion_diag.comandos_procesados++;
                size_t n = app_protocolo_estado(&s_control,
                    (uint32_t)xTaskGetTickCount(), texto, sizeof(texto));
                enviar_control(texto, app_protocolo_respuesta(evento.request_id,
                    texto, sizeof(texto), n));
            } else if (evento.tipo == APP_CMD_UMBRALES) {
                app_integracion_diag.comandos_procesados++;
                if (app_control_configurar(&s_control, evento.datos.umbrales.u1_mm,
                                           evento.datos.umbrales.u2_mm, &cambio_led)) {
                    /* Aplicado en RAM: detener BOOT aun si se pierde el ACK.
                     * Raspberry verifica con GET_STATUS o repite SET_THRESH. */
                    s_configurada = true;
                    size_t n = app_protocolo_ack(&s_control, texto, sizeof(texto));
                    enviar_control(texto, app_protocolo_respuesta(evento.request_id,
                        texto, sizeof(texto), n));
                } else {
                    app_integracion_diag.errores_config++;
                    enviar_control(texto, app_protocolo_error(evento.request_id, "THRESH", texto, sizeof(texto)));
                }
            } else if (evento.tipo == APP_CMD_MEDIR) {
                app_integracion_diag.comandos_procesados++;
                if (s_w_id != 0U) {
                    enviar_control(texto, app_protocolo_error(evento.request_id, "BUSY", texto, sizeof(texto)));
                } else {
                    /* Periodica ejecuta la adquisicion; Control conserva el ID
                     * para responder sin esperar el sensor dentro de esta tarea. */
                    s_w_id = evento.request_id;
                    if (xTaskNotify(s_periodica_handle, s_w_id, eSetValueWithoutOverwrite) != pdPASS) {
                        s_w_id = 0;
                        enviar_control(texto, app_protocolo_error(evento.request_id, "INTERNAL", texto, sizeof(texto)));
                    }
                }
            } else app_integracion_diag.fallos_control++;
            /* ACK ya confirma el estado de Control. La tarea LED aplicara
             * la orden cuando ejecute; no se espera confirmacion del pin. */
            if (cambio_led) {
                if (xQueueOverwrite(s_led_orden, &s_control.led) != pdPASS)
                    app_integracion_diag.fallos_control++;
            }
            app_integracion_diag.control = s_control;
        }
        app_integracion_diag.pila_control = uxTaskGetStackHighWaterMark(NULL);
        app_integracion_diag.heap_minimo_bytes = (uint32_t)xPortGetMinimumEverFreeHeapSize();
    }
}

/* Solo la tarea LED usa esta politica de fallo: contar, intentar apagar y
 * suspender. Mantiene la gestion de errores separada del calculo temporal. */
static void aplicar_led(led_status_t resultado)
{
    if (resultado != LED_OK) {
        app_integracion_diag.fallos_led++;
        (void)led_apagar(s_led);
        vTaskSuspend(NULL);
    }
}

/* Tarea LED, prioridad2/pila256. Es duena de la fase y del uso del driver.
 * Orden0: apagar y esperar indefinidamente. Otra orden: esperar el tiempo
 * restante o una actualizacion, lo que ocurra primero. Al vencer, alternar.
 * Una frecuencia nueva empieza encendida; una equivalente conserva la fase.
 * El buzon de longitud1 permite recibir la ultima orden sin reproducir un
 * historial atrasado. El driver LED no implementa demoras ni parpadeo. */
static void tarea_led(void *argument)
{
    (void)argument;
    app_orden_led_t orden = {0};
    TickType_t referencia = xTaskGetTickCount();
    aplicar_led(led_apagar(s_led));
    for (;;) {
        TickType_t semiperiodo = pdMS_TO_TICKS(orden.semiperiodo_ms);
        /* Resta unsigned: tolera la vuelta del tick para estos intervalos.
         * Si ya vencio el semiperiodo, espera0 permite alternar sin demorar. */
        TickType_t transcurrido = xTaskGetTickCount() - referencia;
        TickType_t espera = semiperiodo == 0U ? portMAX_DELAY :
            (transcurrido < semiperiodo ? semiperiodo - transcurrido : 0U);
        app_orden_led_t nueva;
        if (xQueueReceive(s_led_orden, &nueva, espera) == pdTRUE) {
            if (nueva.semiperiodo_ms != orden.semiperiodo_ms) {
                orden = nueva;
                aplicar_led(orden.semiperiodo_ms == 0U ?
                            led_apagar(s_led) : led_prender(s_led));
                referencia = xTaskGetTickCount();
            }
        } else if (semiperiodo != 0U) {
            aplicar_led(led_toggle(s_led));
            referencia = xTaskGetTickCount();
        }
        app_integracion_diag.pila_led = uxTaskGetStackHighWaterMark(NULL);
    }
}

/* Arranque unico antes de osKernelStart. Primero estado/colas/drivers,
 * luego tareas: al ejecutarse encontraran todos sus recursos preparados.
 * Prioridad de tarea: numero mayor tiene precedencia entre tareas listas.
 * Los tamanos son palabras de4bytes, no bytes. Un false vuelve hasta main,
 * que detiene el arranque; esta funcion no implementa reinicio parcial. */
bool app_integracion_init(void)
{
    if (s_eventos != NULL) return false;
    app_control_iniciar(&s_control);
    app_integracion_diag.control = s_control;
    s_eventos = xQueueCreate(EVENTOS_CAPACIDAD, sizeof(app_evento_t));
    s_led_orden = xQueueCreate(1U, sizeof(app_orden_led_t));
    s_w_mailbox = xQueueCreate(1U, sizeof(app_evento_t));
    if (s_eventos == NULL || s_led_orden == NULL || s_w_mailbox == NULL) return false;
    s_led = led_instancia();
    s_boton = boton_instancia();
    if (led_init(s_led) != LED_OK || boton_init(s_boton) != BOTON_OK ||
        !app_adquisicion_init(s_eventos)) return false;
    s_uart = uart_instancia();
    if (uart_init(s_uart) != UART_OK) return false;

    /* Prioridades de tareas acordadas. Las IRQ conservan prioridad 5. */
    if (xTaskCreate(tarea_periodica, "periodica", 384U, NULL,
                    tskIDLE_PRIORITY + 2U, &s_periodica_handle) != pdPASS ||
        xTaskCreate(tarea_boton, "boton", 384U, NULL,
                    tskIDLE_PRIORITY + 3U, &s_boton_handle) != pdPASS ||
        xTaskCreate(tarea_control, "control", 384U, NULL,
                    tskIDLE_PRIORITY + 1U, &s_control_handle) != pdPASS ||
        xTaskCreate(tarea_led, "led", 256U, NULL,
                    tskIDLE_PRIORITY + 2U, &s_led_handle) != pdPASS) return false;
    if (xTaskCreate(tarea_uart_rx, "uart_rx", 384U, NULL,
                    tskIDLE_PRIORITY + 1U, &s_uart_rx_handle) != pdPASS ||
        xTaskCreate(app_uart_tx_task, "uart_tx", 256U, s_uart,
                    tskIDLE_PRIORITY + 1U, &s_uart_tx_handle) != pdPASS) return false;
    app_integracion_diag.inicializada = true;
    return true;
}
