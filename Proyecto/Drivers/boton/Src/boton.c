/* Driver sin tarea interna: Boton llama esperar_pulsacion y EXTI avisa
 * actividad. La ISR no decide si una presion es valida; la tarea confirma
 * silencio de30ms. Solo el nivel/ultimo cambio se conserva, no un historial. */
#include "boton.h"
#include "port_boton.h"
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"
#include <stdbool.h>
#include <stddef.h>

#define ANTIRREBOTE_MS 30U

/* mutex serializa consumidores; cambio agrupa avisos. estable es el estado
 * confirmado; candidato es el nivel que aun debe completar antirrebote.
 * Los campos *_isr se leen juntos en critica: volatile no hace esa foto. */
struct boton {
    SemaphoreHandle_t mutex;
    SemaphoreHandle_t cambio;
    volatile bool listo;
    bool estable;
    bool candidato;
    TickType_t candidato_desde;
    uint32_t cambios_vistos;
    uint32_t numero;
    volatile uint32_t cambios_isr;
    volatile TickType_t ultimo_cambio_isr;
};
static struct boton s_boton;

/* Objeto opaco unico. App no ve GPIO ni los recursos de sincronizacion. */
boton_t *boton_instancia(void) { return &s_boton; }

/* Antes del scheduler. Publica listo solo despues de recursos y port.
 * Una falta de recursos devuelve STATE y elimina los que alcanzo a crear.
 * Muestrear el nivel inicial evita contar como nueva una presion de arranque. */
boton_status_t boton_init(boton_t *dev)
{
    if (dev != &s_boton) return BOTON_ERR_PARAM;
    if (dev->listo) return BOTON_ERR_STATE;
    dev->mutex = xSemaphoreCreateMutex();
    dev->cambio = xSemaphoreCreateBinary();
    if (dev->mutex == NULL || dev->cambio == NULL || !port_boton_init()) {
        if (dev->mutex != NULL) vSemaphoreDelete(dev->mutex);
        if (dev->cambio != NULL) vSemaphoreDelete(dev->cambio);
        dev->mutex = NULL;
        dev->cambio = NULL;
        return BOTON_ERR_STATE;
    }
    /* No generar un evento ficticio si se enciende con el boton apretado. */
    dev->estable = port_boton_pulsado();
    dev->candidato = dev->estable;
    dev->candidato_desde = xTaskGetTickCount();
    dev->listo = true;
    return BOTON_OK;
}

/* Contexto tarea, presupuesto total1..1000ms incluyendo mutex. La app pide1s.
 * Espera flancos o el tiempo restante de estabilidad, sin sondeo ocupado.
 * Una presion estable entrega un evento; la liberacion solo rearma la logica.
 * Conserva estado candidato/estable entre llamadas, pero no eventos pasados.
 * Timeout/error no modifica la salida del llamador. */
boton_status_t boton_esperar_pulsacion(boton_t *dev, boton_evento_t *evento,
                                      uint32_t timeout_ms)
{
    if (dev != &s_boton || evento == NULL || timeout_ms == 0U ||
        timeout_ms > 1000U) return BOTON_ERR_PARAM;
    if (!dev->listo || xTaskGetSchedulerState() != taskSCHEDULER_RUNNING)
        return BOTON_ERR_STATE;
    TickType_t inicio = xTaskGetTickCount();
    TickType_t presupuesto = pdMS_TO_TICKS(timeout_ms);
    TickType_t antirrebote = pdMS_TO_TICKS(ANTIRREBOTE_MS);
    if (presupuesto == 0U) presupuesto = 1U;
    if (antirrebote == 0U) antirrebote = 1U;
    if (xSemaphoreTake(dev->mutex, presupuesto) != pdTRUE)
        return BOTON_ERR_OCUPADO;

    boton_status_t resultado = BOTON_TIMEOUT;
    for (;;) {
        /* Foto breve y consistente: EXTI usa prioridad 5, apta para FromISR. */
        taskENTER_CRITICAL();
        uint32_t cambios = dev->cambios_isr;
        TickType_t ultimo_cambio = dev->ultimo_cambio_isr;
        bool pulsado = port_boton_pulsado();
        TickType_t ahora = xTaskGetTickCount();
        taskEXIT_CRITICAL();
        /* Un nuevo flanco reinicia el tiempo de silencio aunque al muestrear
         * el pin ya haya vuelto al mismo nivel. Asi no se ocultan rebotes. */
        if (cambios != dev->cambios_vistos || pulsado != dev->candidato) {
            dev->candidato = pulsado;
            dev->candidato_desde = cambios != dev->cambios_vistos
                ? ultimo_cambio : ahora;
            dev->cambios_vistos = cambios;
        }
        TickType_t usado = ahora - inicio;
        if (usado >= presupuesto) break;
        TickType_t estable_por = ahora - dev->candidato_desde;
        /* Solo un cambio estable de liberado a pulsado produce BOTON_OK.
         * Mantener pulsado no cambia estable, por eso no repite eventos. */
        if (dev->candidato != dev->estable && estable_por >= antirrebote) {
            dev->estable = dev->candidato;
            if (dev->estable) {
                *evento = (boton_evento_t){++dev->numero, (uint32_t)ahora};
                resultado = BOTON_OK;
                break;
            }
        }
        TickType_t espera = presupuesto - usado;
        if (dev->candidato != dev->estable) {
            TickType_t falta = antirrebote - estable_por;
            if (espera > falta) espera = falta;
        }
        /* Espera bloqueante; el evento binario puede agrupar rebotes.
         * El contador/tick del ultimo flanco preserva el tiempo de silencio. */
        (void)xSemaphoreTake(dev->cambio, espera);
    }
    xSemaphoreGive(dev->mutex);
    return resultado;
}

/* EXTI entrega un aviso binario sin esperar. Si varios flancos se agrupan,
 * contador y tick conservan la existencia/instante del ultimo cambio.
 * La guarda preScheduler evita usar FromISR antes del arranque del kernel. */
void boton_cambio_desde_isr(void)
{
    BaseType_t despertar = pdFALSE;
    /* Antes del scheduler no llamar FromISR: la validacion NVIC aun no
     * esta preparada. Con scheduler suspendido las IRQ siguen registrandose. */
    if (s_boton.listo && xTaskGetSchedulerState() != taskSCHEDULER_NOT_STARTED) {
        s_boton.ultimo_cambio_isr = xTaskGetTickCountFromISR();
        s_boton.cambios_isr++;
        (void)xSemaphoreGiveFromISR(s_boton.cambio, &despertar);
    }
    portYIELD_FROM_ISR(despertar);
}
