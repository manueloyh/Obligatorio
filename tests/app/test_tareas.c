#include "app_integracion.h"
#include "app_adquisicion.h"
#include "app_eventos.h"
#include "task.h"
#include "boton.h"
#include "led.h"
#include "uart_driver.h"
#include <string.h>
#include <setjmp.h>

volatile uint32_t test_checks, test_failed_line;
#define CHECK(x) do { ++test_checks; if (!(x) && !test_failed_line) test_failed_line=__LINE__; } while (0)
static jmp_buf salida;
static void (*tareas[6])(void *);
static unsigned creadas, colas, paso, ordenes, prender, apagar, toggle;
static unsigned periodicidad, lecturas_boton;
static unsigned modo; /* 0 control, 1 LED, 2 boton, 3 periodica */
static int mailbox, eventos, led_cola, led_dev, boton_dev, uart_dev;
static TickType_t ahora;
static bool fallo_led;
static unsigned web, publicaciones_w, avisos_w;
static app_orden_led_t buzon[4];

/* Solo banco de pruebas: newlib longjmp puede referenciar estos stubs. */
int _getpid(void) { return 1; }
int _kill(int pid, int sig) { (void)pid; (void)sig; return -1; }

QueueHandle_t xQueueCreate(UBaseType_t longitud, UBaseType_t tam)
{
    ++colas;
    CHECK((colas==1U && longitud==4U && tam==sizeof(app_evento_t)) ||
          (colas==2U && longitud==1U && tam==sizeof(app_orden_led_t)) ||
          (colas==3U && longitud==1U && tam==sizeof(app_evento_t)));
    return colas==1U ? &eventos : (colas==2U ? &led_cola : &mailbox);
}
BaseType_t xTaskCreate(void (*fn)(void *), const char *nombre, uint16_t pila,
                      void *arg, UBaseType_t prioridad, void *handle)
{
    const char *nombres[]={"periodica", "boton", "control", "led", "uart_rx", "uart_tx"};
    const unsigned prioridades[]={2U, 3U, 1U, 2U, 1U, 1U};
    const unsigned pilas[]={384U, 384U, 384U, 256U, 384U, 256U};
    CHECK(creadas<6U && arg==(creadas==5U ? &uart_dev : NULL));
    CHECK(strcmp(nombre,nombres[creadas])==0);
    CHECK(prioridad==prioridades[creadas] && pila==pilas[creadas]);
    tareas[creadas++]=fn;
    *(TaskHandle_t *)handle=(TaskHandle_t)fn;
    return pdPASS;
}
bool app_adquisicion_init(QueueHandle_t q) { CHECK(q==&eventos); return true; }
bool app_adquisicion_ejecutar(app_origen_t origen)
{
    if (origen==APP_ORIGEN_PERIODICA) {
        if ((modo==4U || modo==5U)) CHECK(ahora==(periodicidad==0U ? 0U : (periodicidad==1U ? 3100U : 6000U)));
        ++periodicidad;
    }
    else { CHECK(origen==APP_ORIGEN_BOTON); ++lecturas_boton; }
    ahora+=200U;
    return true;
}
led_t *led_instancia(void) { return (led_t *)&led_dev; }
boton_t *boton_instancia(void) { return (boton_t *)&boton_dev; }
uart_driver_t *uart_instancia(void) { return (uart_driver_t *)&uart_dev; }
uart_status_t uart_init(uart_driver_t *dev)
{ CHECK(dev==(uart_driver_t *)&uart_dev); return UART_OK; }
uart_status_t uart_enviar(uart_driver_t *dev, const uint8_t *b, uint16_t n, uint32_t ms)
{ CHECK(dev==(uart_driver_t *)&uart_dev && b!=NULL && n>0 && n<=UART_TX_MAX && ms==0); return UART_OK; }
uart_status_t uart_activar_rx(uart_driver_t *dev)
{ (void)dev; CHECK(false); return UART_ERR_STATE; }
uart_status_t uart_recibir(uart_driver_t *dev, uart_rx_t *b, uint32_t ms)
{ (void)dev; (void)b; (void)ms; CHECK(false); return UART_TIMEOUT; }
uart_status_t uart_procesar_tx(uart_driver_t *dev, uint32_t ms)
{ (void)dev; (void)ms; CHECK(false); return UART_TIMEOUT; }
led_status_t led_init(led_t *dev) { CHECK(dev==(led_t *)&led_dev); return LED_OK; }
boton_status_t boton_init(boton_t *dev) { CHECK(dev==(boton_t *)&boton_dev); return BOTON_OK; }
led_status_t led_prender(led_t *dev) { CHECK(dev==(led_t *)&led_dev); ++prender; return LED_OK; }
led_status_t led_apagar(led_t *dev) { CHECK(dev==(led_t *)&led_dev); ++apagar; return LED_OK; }
led_status_t led_toggle(led_t *dev) { CHECK(dev==(led_t *)&led_dev); ++toggle; return fallo_led ? LED_ERR_STATE : LED_OK; }
TickType_t xTaskGetTickCount(void) { return ahora; }
size_t xPortGetMinimumEverFreeHeapSize(void) { return 1000U; }
UBaseType_t uxTaskGetStackHighWaterMark(void *t) { CHECK(t==NULL); return 100U; }
void vTaskSuspend(TaskHandle_t t) { CHECK(t==NULL); longjmp(salida, 2); }
void vTaskDelay(TickType_t n) { CHECK(modo==5U && n<=20U); ahora+=n; }
void vTaskDelayUntil(TickType_t *referencia, TickType_t periodo)
{
    CHECK(modo==3U && periodo==3000U);
    CHECK(*referencia==(periodicidad-1U)*3000U);
    *referencia+=periodo;
    ahora=*referencia;
    /* Simula tiempo consumido por una adquisición de botón entre períodos. */
    if (periodicidad==1U) ahora+=400U;
    if (periodicidad==3U) longjmp(salida,1);
}
boton_status_t boton_esperar_pulsacion(boton_t *dev, boton_evento_t *e, uint32_t ms)
{
    CHECK(modo==2U && dev==(boton_t *)&boton_dev && ms==1000U);
    if (paso++==4U) longjmp(salida,1);
    e->numero=paso;
    return paso==2U || paso==3U ? BOTON_OK : BOTON_TIMEOUT;
}
BaseType_t xQueueOverwrite(QueueHandle_t q, const void *dato)
{
    CHECK(modo==0U && q==&led_cola && ordenes<4U);
    buzon[ordenes++]=*(const app_orden_led_t *)dato;
    return pdPASS;
}
BaseType_t xQueueSend(QueueHandle_t q, const void *dato, TickType_t espera)
{
    CHECK((modo==4U || modo==5U) && q==&mailbox && espera==0);
    const app_evento_t *e=dato;
    CHECK(e->request_id==42U && e->datos.sensor.origen==APP_ORIGEN_WEB);
    ++publicaciones_w; return modo==5U ? pdFALSE : pdTRUE;
}
BaseType_t xQueueReceive(QueueHandle_t q, void *dato, TickType_t espera)
{
    if (q==&mailbox) { CHECK(espera==0); return pdFALSE; }
    if (modo==0U) {
        CHECK(q==&eventos && espera==20U);
        if (paso==4U) longjmp(salida,1);
        const unsigned mm[]={199U, 0U, 150U, 600U};
        app_evento_medicion_t e={.origen=APP_ORIGEN_PERIODICA,
            .resultado=paso==1U ? US015_ERR_SIN_ECO : US015_OK,
            .intento=paso+1U,
            .fin_tick=paso*10U,
            .medicion={mm[paso], 1000U, paso+1U, paso*10U}};
        *(app_evento_t *)dato=(app_evento_t){.tipo=APP_EVENTO_SENSOR, .datos.sensor=e};
        ++paso;
        return pdTRUE;
    }
    CHECK(modo==1U && q==&led_cola);
    app_orden_led_t *o=dato;
    switch (paso++) {
    case 0: CHECK(espera==portMAX_DELAY); o->semiperiodo_ms=100U; return pdTRUE;
    case 1: CHECK(espera==100U); ahora+=100U; return pdFALSE;
    case 2: CHECK(espera==100U); ahora+=40U; o->semiperiodo_ms=100U; return pdTRUE;
    case 3: CHECK(espera==60U); ahora+=60U; return pdFALSE;
    case 4: CHECK(espera==100U); ahora+=10U; o->semiperiodo_ms=1000U; return pdTRUE;
    case 5: CHECK(espera==1000U); ahora+=1000U; return pdFALSE;
    case 6: CHECK(espera==1000U); o->semiperiodo_ms=0U; return pdTRUE;
    default: CHECK(espera==portMAX_DELAY); longjmp(salida,1);
    }
}

int test_main(void)
{
    CHECK(app_integracion_init());
    CHECK(creadas==6U && colas==3U && app_integracion_diag.inicializada);
    CHECK(!app_integracion_init());
    modo=0U;
    if (setjmp(salida)==0) tareas[2](NULL);
    CHECK(ordenes==2U && buzon[0].semiperiodo_ms==100U && buzon[1].semiperiodo_ms==1000U);
    CHECK(app_integracion_diag.control.intentos==4U);
    CHECK(app_integracion_diag.control.errores==1U);
    CHECK(app_integracion_diag.control.ultima_valida.distancia_mm==600U);
    modo=1U; paso=0U; ahora=0xfffffff0U;
    if (setjmp(salida)==0) tareas[3](NULL);
    CHECK(prender==2U && toggle==3U && apagar==2U);
    CHECK(app_integracion_diag.fallos_led==0U);
    modo=1U; paso=0U; fallo_led=true;
    if (setjmp(salida)==0) tareas[3](NULL);
    CHECK(app_integracion_diag.fallos_led==1U);
    modo=2U; paso=0U;
    if (setjmp(salida)==0) tareas[1](NULL);
    CHECK(lecturas_boton==2U && app_integracion_diag.pulsaciones==2U);
    CHECK(app_integracion_diag.fallos_boton==0U);
    modo=3U; ahora=0U;
    if (setjmp(salida)==0) tareas[0](NULL);
    CHECK(periodicidad==3U && app_integracion_diag.fallos_periodica==0U);
    modo=4U; ahora=0U; periodicidad=0U;
    if (setjmp(salida)==0) tareas[0](NULL);
    CHECK(web==1U && publicaciones_w==1U && periodicidad==3U);
    modo=5U; ahora=0U; periodicidad=0U; web=0U; publicaciones_w=0U;
    if (setjmp(salida)==0) tareas[0](NULL);
    CHECK(web==1U && publicaciones_w==2U && avisos_w==2U && periodicidad==3U);
    return test_failed_line != 0U;
}

bool app_adquisicion_leer(app_origen_t origen, app_evento_medicion_t *salida_evento)
{
    CHECK((modo==4U || modo==5U) && origen==APP_ORIGEN_WEB && ahora==2900U);
    ++web; ahora+=200U;
    *salida_evento=(app_evento_medicion_t){.origen=origen,.intento=2U,.resultado=US015_OK};
    return true;
}
BaseType_t xTaskNotify(TaskHandle_t tarea, uint32_t valor, eNotifyAction accion)
{
    CHECK(modo==5U && tarea==(TaskHandle_t)tareas[2] && valor==42U && accion==eSetValueWithoutOverwrite);
    ++avisos_w; return avisos_w==1U ? pdFALSE : pdPASS;
}

BaseType_t xTaskNotifyWait(uint32_t entrada, uint32_t fin, uint32_t *valor, TickType_t espera)
{
    CHECK(entrada==0 && fin==UINT32_MAX); *valor=0;
    if ((modo==4U || modo==5U) && espera!=0U) {
        if (web==0U) { CHECK(espera==2800U); ahora=2900U; *valor=42U; return pdTRUE; }
        ahora+=espera;
        if (periodicidad==3U) longjmp(salida,1);
        return pdFALSE;
    }
    if (modo!=3U || espera==0U) return pdFALSE;
    ahora+=espera;
    CHECK(ahora==periodicidad*3000U);
    if (periodicidad==1U) ahora+=400U;
    if (periodicidad==3U) longjmp(salida,1);
    return pdFALSE;
}
