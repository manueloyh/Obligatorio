/* Ejecuta el C real del sensor. Solo RTOS y port son dobles de prueba.
 * No modela temporizacion electrica, NVIC, ni el scheduler real. */
#include "us015.h"
#include "port_us015.h"
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "semphr.h"

volatile port_us015_diag_t port_us015_diag;
volatile uint32_t test_checks, test_failed_line;
#define CHECK(x) do { test_checks++; if (!(x) && test_failed_line == 0) \
                         test_failed_line = __LINE__; } while (0)

void *memcpy(void *out, const void *in, size_t size) {
    uint8_t *d=out; const uint8_t *s=in; while(size--) *d++=*s++; return out;
}
void *memset(void *out, int value, size_t size) {
    uint8_t *d=out; while(size--) *d++=(uint8_t)value; return out;
}
typedef struct { uint32_t length,size,count; uint8_t data[4][128]; } fake_queue_t;
static fake_queue_t queues[3];
static unsigned nqueue;
typedef struct { int mutex,taken,count; } fake_sem_t;
static fake_sem_t sems[3];
static unsigned nsem;
static TickType_t now, mutex_delay, receive_wait;
static bool mutex_denied;
static int scheduler;

TickType_t xTaskGetTickCount(void) { return now; }
BaseType_t xTaskGetSchedulerState(void) { return scheduler; }
void vTaskDelay(TickType_t t) { now+=t; }
UBaseType_t uxTaskGetStackHighWaterMark(void *t) { (void)t; return 200U; }
BaseType_t xTaskCreate(void (*f)(void *),const char *n,uint16_t s,void *a,
                       UBaseType_t p,void *h) {
    (void)f;(void)n;(void)s;(void)a;(void)p;(void)h; return pdPASS;
}
SemaphoreHandle_t xSemaphoreCreateMutex(void) {
    fake_sem_t *s=&sems[nsem++]; s->mutex=1; return s;
}
SemaphoreHandle_t xSemaphoreCreateBinary(void) { return &sems[nsem++]; }
BaseType_t xSemaphoreTake(SemaphoreHandle_t h,TickType_t wait) {
    fake_sem_t *s=h;
    if(s->mutex) {
        if(mutex_denied || s->taken || (mutex_delay != 0U && mutex_delay>=wait)) { now+=wait; return pdFALSE; }
        now+=mutex_delay; mutex_delay=0; s->taken=1; return pdTRUE;
    }
    if(s->count) { s->count=0; return pdTRUE; }
    now+=wait; return pdFALSE;
}
BaseType_t xSemaphoreGive(SemaphoreHandle_t h) {
    fake_sem_t *s=h; s->taken=0; s->count=1; return pdTRUE;
}
BaseType_t xSemaphoreGiveFromISR(SemaphoreHandle_t h,BaseType_t *w) {
    (void)w; return xSemaphoreGive(h);
}
void vSemaphoreDelete(SemaphoreHandle_t h) { (void)h; }
QueueHandle_t xQueueCreate(UBaseType_t length,UBaseType_t size) {
    fake_queue_t *q=&queues[nqueue++]; q->length=length; q->size=size; return q;
}
BaseType_t xQueueSend(QueueHandle_t h,const void *data,TickType_t wait) {
    fake_queue_t *q=h;
    if(q->count==q->length) { now+=wait; return pdFALSE; }
    memcpy(q->data[q->count++],data,q->size); return pdTRUE;
}
BaseType_t xQueueSendFromISR(QueueHandle_t h,const void *data,BaseType_t *w) {
    (void)w; return xQueueSend(h,data,0);
}
BaseType_t xQueueReceive(QueueHandle_t h,void *data,TickType_t wait) {
    fake_queue_t *q=h; receive_wait=wait;
    if(!q->count) { now+=wait; return pdFALSE; }
    memcpy(data,q->data[0],q->size); q->count--;
    for(unsigned i=0;i<q->count;i++) memcpy(q->data[i],q->data[i+1],q->size);
    return pdTRUE;
}
BaseType_t xQueueReset(QueueHandle_t h) { ((fake_queue_t *)h)->count=0; return pdTRUE; }
void vQueueDelete(QueueHandle_t h) { (void)h; }

static bool high,rise,start_fail;
static int no_event;
static port_eco_t echo;
static uint32_t triggers,cancels,rearms;
static bool recovery_fail, latched;
bool port_us015_init(void) { return true; }
bool port_us015_recuperar(void) {
    rearms++;
    if (recovery_fail) return false;
    latched = false;
    return true;
}
bool port_us015_echo_alto(void) { return high; }
port_inicio_t port_us015_iniciar(void) {
    if(start_fail) return PORT_INICIO_NO_LISTO;
    if(high) return PORT_INICIO_ECHO_ALTO;
    triggers++;
    if(!no_event) {
        port_eco_t aviso = echo;
        if (latched) aviso.estado = PORT_ECO_DESBORDE;
        us015_fin_desde_isr(&aviso);
    }
    return PORT_INICIO_OK;
}
void port_us015_cancelar(void) { cancels++; }
bool port_us015_hubo_subida(void) { return rise; }

static void siguiente(void) {
    now+=200; high=false; rise=false; start_fail=false; no_event=0;
    echo=(port_eco_t){1000,PORT_ECO_OK};
}
int test_main(void) {
    us015_t *sensor=us015_instancia();
    us015_medicion_t result={777,888,999,111};
    CHECK(us015_leer(NULL,&result,200)==US015_ERR_PARAM);
    CHECK(us015_leer(sensor,NULL,200)==US015_ERR_PARAM);
    CHECK(us015_leer(sensor,&result,0)==US015_ERR_PARAM);
    CHECK(us015_leer(sensor,&result,1001)==US015_ERR_PARAM);
    CHECK(us015_leer(sensor,&result,200)==US015_ERR_STATE);
    CHECK(us015_init(sensor)==US015_OK);
    CHECK(us015_init(sensor)==US015_ERR_STATE);
    CHECK(us015_leer(sensor,&result,200)==US015_ERR_STATE);
    scheduler=taskSCHEDULER_RUNNING;

    siguiente();
    CHECK(us015_leer(sensor,&result,200)==US015_OK);
    CHECK(result.distancia_mm==170 && result.pulso_us==1000 && result.numero==1);
    CHECK(!sems[0].taken && queues[0].count==0);

    /* Otra solicitud inmediata no salta recuperacion ni dispara fuera de plazo. */
    uint32_t before=triggers;
    CHECK(us015_leer(sensor,&result,50)==US015_ERR_OCUPADO);
    CHECK(triggers==before && !sems[0].taken);
    siguiente(); no_event=1;
    TickType_t begin=now;
    CHECK(us015_leer(sensor,&result,200)==US015_ERR_SIN_ECO);
    CHECK(now-begin==100 && !sems[0].taken);
    CHECK(result.distancia_mm==170); /* El fallo no publica cero ni dato nuevo. */

    /* Aviso viejo inyectado despues del timeout se descarta al rearmar. */
    port_eco_t viejo={3000,PORT_ECO_OK};
    us015_fin_desde_isr(&viejo);
    siguiente(); no_event=1;
    CHECK(us015_leer(sensor,&result,200)==US015_ERR_SIN_ECO);
    CHECK(queues[0].count==0 && result.pulso_us==1000);

    siguiente(); no_event=1; rise=true;
    CHECK(us015_leer(sensor,&result,200)==US015_ERR_ECO_INCOMPLETO);
    siguiente(); echo.estado=PORT_ECO_AUSENTE;
    CHECK(us015_leer(sensor,&result,200)==US015_ERR_SIN_ECO);
    siguiente(); echo.estado=PORT_ECO_DESBORDE;
    CHECK(us015_leer(sensor,&result,200)==US015_ERR_RANGO);
    siguiente(); echo.estado=PORT_ECO_INVALIDO;
    CHECK(us015_leer(sensor,&result,200)==US015_ERR_CAPTURA);
    siguiente(); echo.pulso_us=40000;
    CHECK(us015_leer(sensor,&result,200)==US015_ERR_RANGO);
    siguiente(); echo.pulso_us=10;
    CHECK(us015_leer(sensor,&result,200)==US015_ERR_RANGO);
    CHECK(result.distancia_mm==170 && !sems[0].taken);
    siguiente();
    CHECK(us015_leer(sensor,&result,200)==US015_OK); /* Reconectar no necesita init. */

    siguiente(); high=true; before=triggers;
    CHECK(us015_leer(sensor,&result,200)==US015_ERR_ECHO_ALTO);
    CHECK(triggers==before && !sems[0].taken);
    /* Rechazar ECHO alto no cuenta como TRIG ni reinicia recuperacion. */
    high=false;
    CHECK(us015_leer(sensor,&result,10)==US015_OK);
    CHECK(triggers==before+1U);
    siguiente(); start_fail=true;
    CHECK(us015_leer(sensor,&result,200)==US015_ERR_CAPTURA);
    CHECK(!sems[0].taken);

    siguiente(); mutex_denied=true; before=cancels; begin=now;
    CHECK(us015_leer(sensor,&result,40)==US015_ERR_OCUPADO);
    CHECK(now-begin==40 && cancels==before); /* No cancela la transaccion de otro. */
    mutex_denied=false;
    siguiente(); no_event=1; mutex_delay=150; begin=now;
    CHECK(us015_leer(sensor,&result,200)==US015_ERR_SIN_ECO);
    CHECK(receive_wait==50 && now-begin==200 && !sems[0].taken);
    siguiente(); no_event=1; now=0xfffffff0U; begin=now;
    CHECK(us015_leer(sensor,&result,200)==US015_ERR_SIN_ECO);
    CHECK(now-begin==100 && !sems[0].taken); /* Tick que desborda. */

    us015_diagnostico_t diag = {.inicio_us = 77U};
    CHECK(us015_obtener_diagnostico(NULL, &diag) == US015_ERR_PARAM);
    CHECK(us015_obtener_diagnostico(sensor, NULL) == US015_ERR_PARAM);
    scheduler = taskSCHEDULER_NOT_STARTED;
    CHECK(us015_obtener_diagnostico(sensor, &diag) == US015_ERR_STATE);
    CHECK(diag.inicio_us == 77U);
    scheduler = taskSCHEDULER_RUNNING;
    mutex_denied = true;
    CHECK(us015_obtener_diagnostico(sensor, &diag) == US015_ERR_OCUPADO);
    CHECK(diag.inicio_us == 77U);
    mutex_denied = false;
    port_us015_diag.razon = PORT_DIAG_DESBORDE;
    port_us015_diag.inicio_us = 900U;
    port_us015_diag.fin_us = 0U;
    port_us015_diag.echo_en_irq = 1U;
    port_us015_diag.desbordes_con_subida = 108U;
    high = false;
    before = triggers; unsigned cancel_before = cancels;
    CHECK(us015_obtener_diagnostico(sensor, &diag) == US015_OK);
    CHECK(diag.motivo[0] == 'D' && diag.inicio_us == 900U);
    CHECK(diag.fin_us == 0U && diag.echo_en_irq == 1U && diag.echo_ahora == 0U);
    CHECK(diag.desbordes_con_subida == 108U && !sems[0].taken);
    CHECK(triggers == before && cancels == cancel_before);
    port_us015_diag.razon = (port_us015_razon_t)999U;
    CHECK(us015_obtener_diagnostico(sensor, &diag) == US015_OK);
    CHECK(diag.motivo[0] == 'D'); /* DESCONOCIDO sin acceso fuera del arreglo. */
    /* Reproducir estado persistente de periferico tras un desborde. Sin
     * reconstruccion antes de la siguiente lectura latched seguiria fallando. */
    siguiente(); echo.estado = PORT_ECO_DESBORDE;
    CHECK(us015_leer(sensor, &result, 200U) == US015_ERR_RANGO);
    latched = true;
    siguiente(); unsigned rearms_before = rearms;
    CHECK(us015_leer(sensor, &result, 200U) == US015_OK);
    CHECK(!latched && rearms == rearms_before + 1U);
    siguiente(); rearms_before = rearms;
    CHECK(us015_leer(sensor, &result, 200U) == US015_OK);
    CHECK(rearms == rearms_before); /* No resetear perifericos por cada exito. */

    siguiente(); echo.estado = PORT_ECO_DESBORDE;
    CHECK(us015_leer(sensor, &result, 200U) == US015_ERR_RANGO);
    siguiente(); recovery_fail = true; before = triggers;
    CHECK(us015_leer(sensor, &result, 200U) == US015_ERR_CAPTURA);
    CHECK(triggers == before && !sems[0].taken && queues[0].count == 0U);
    recovery_fail = false;
    CHECK(us015_leer(sensor, &result, 200U) == US015_OK);
    /* Un pulso realmente largo sigue siendo un error aunque se rearme. */
    for (unsigned i = 0; i < 3U; ++i) {
        siguiente(); echo.estado = PORT_ECO_DESBORDE;
        CHECK(us015_leer(sensor, &result, 200U) == US015_ERR_RANGO);
    }
    siguiente();
    CHECK(us015_leer(sensor, &result, 200U) == US015_OK);
    siguiente(); no_event = 1;
    CHECK(us015_leer(sensor, &result, 200U) == US015_ERR_SIN_ECO);
    CHECK(us015_obtener_diagnostico(sensor, &diag) == US015_OK);
    CHECK(diag.duracion_ms == 100U);
    return test_failed_line != 0;
}
