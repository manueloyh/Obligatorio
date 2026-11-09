/* Ejecuta la API real de una trama; el driver no puede crear tareas. */
#include "uart_driver.h"
#include "port_uart_driver.h"
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "semphr.h"
#include <string.h>

volatile uint32_t test_checks, test_failed_line, test_done;
#define CHECK(x) do { ++test_checks; if (!(x) && !test_failed_line) test_failed_line=__LINE__; } while(0)
__attribute__((noinline,noreturn)) void test_stop(void) { test_done=1; for(;;) {} }
typedef struct { unsigned len,size,count; bool usada; uint8_t bytes[64][UART_TX_MAX + 2U]; } cola_t;
typedef struct { bool usada,mutex; unsigned count; } sem_t;
static cola_t colas[2];
static sem_t sems[2];
static bool fallo_puerto,fallo_alloc,run_worker;
static int scheduler = taskSCHEDULER_NOT_STARTED;
static int tx_indice,actual;
static unsigned abortos,liberaciones,rearmes;
static TickType_t ahora,demora_mutex,espera_rx;
static bool negar_mutex;
static uint8_t recibido_tx[UART_TX_MAX];
static uint16_t longitud_tx;
static const unsigned modos[]={0,1,2,3,0,0}; /* OK, fallo inicio, timeout, error, OK, OK */

TickType_t xTaskGetTickCount(void) { return ahora; }
BaseType_t xTaskGetSchedulerState(void) { return scheduler; }
UBaseType_t uxTaskGetStackHighWaterMark(void *p) { (void)p; return 123; }
BaseType_t xTaskCreate(void (*f)(void *),const char *n,uint16_t s,void *a,UBaseType_t p,void *h) {
    (void)f;(void)n;(void)s;(void)a;(void)p;(void)h; CHECK(false); return pdFALSE;
}
QueueHandle_t xQueueCreate(UBaseType_t l,UBaseType_t s) {
    if(fallo_alloc) return NULL;
    for(unsigned i=0;i<2;i++) if(!colas[i].usada) {
        colas[i]=(cola_t){.len=l,.size=s,.usada=true}; return &colas[i];
    }
    return NULL;
}
void vQueueDelete(QueueHandle_t h) { ((cola_t *)h)->usada=false; liberaciones++; }
BaseType_t xQueueSend(QueueHandle_t h,const void *b,TickType_t wait) {
    cola_t *q=h;
    if(q->count==q->len) { ahora+=wait; return pdFALSE; }
    memcpy(q->bytes[q->count++],b,q->size); return pdTRUE;
}
BaseType_t xQueueSendFromISR(QueueHandle_t h,const void *b,BaseType_t *w) {
    (void)w; return xQueueSend(h,b,0);
}
static void verificar_worker(void) {
    CHECK(tx_indice==6);
    CHECK(uart_diag.enviadas==3 && uart_diag.fallos_tx==3);
    CHECK(uart_diag.pila_tx_libre_min_palabras==123);
    CHECK(abortos==12); /* Antes y despues de cada intento. */
    CHECK(longitud_tx==3 && recibido_tx[0]=='F');
    CHECK(sems[0].count==0);
}
BaseType_t xQueueReceive(QueueHandle_t h,void *b,TickType_t wait) {
    cola_t *q=h;
    if(q==&colas[1]) espera_rx=wait;
    if(!q->count && run_worker && q==&colas[0]) {
        uint8_t texto[3]={(uint8_t)('A'+tx_indice),'x','y'};
        CHECK(uart_enviar(uart_instancia(),texto,3,0)==UART_OK);
    }
    if(!q->count) { ahora+=wait; return pdFALSE; }
    memcpy(b,q->bytes[0],q->size);
    --q->count;
    for(unsigned i=0;i<q->count;i++) memcpy(q->bytes[i],q->bytes[i+1],q->size);
    return pdTRUE;
}
static SemaphoreHandle_t sem_crear(bool mutex) {
    if(fallo_alloc) return NULL;
    for(unsigned i=0;i<2;i++) if(!sems[i].usada) {
        sems[i]=(sem_t){.usada=true,.mutex=mutex,.count=mutex?1U:0U}; return &sems[i];
    }
    return NULL;
}
SemaphoreHandle_t xSemaphoreCreateMutex(void) { return sem_crear(true); }
SemaphoreHandle_t xSemaphoreCreateBinary(void) { return sem_crear(false); }
void vSemaphoreDelete(SemaphoreHandle_t h) { ((sem_t *)h)->usada=false; liberaciones++; }
BaseType_t xSemaphoreTake(SemaphoreHandle_t h,TickType_t wait) {
    sem_t *s=h;
    if(s->mutex) {
        if(negar_mutex || demora_mutex>wait) { ahora+=wait; return pdFALSE; }
        ahora+=demora_mutex; demora_mutex=0;
    } else if(run_worker && wait) {
        CHECK(wait==250);
        if(actual!=2) {
            uart_fin_tx_desde_isr(actual!=3);
            uart_fin_tx_desde_isr(false); /* Duplicado no cambia el resultado. */
        }
    }
    if(s->count) { s->count=0; return pdTRUE; }
    ahora+=wait; return pdFALSE;
}
BaseType_t xSemaphoreGive(SemaphoreHandle_t h) { ((sem_t *)h)->count=1; return pdTRUE; }
BaseType_t xSemaphoreGiveFromISR(SemaphoreHandle_t h,BaseType_t *w) { (void)w; return xSemaphoreGive(h); }
bool port_uart_init(void) { return !fallo_puerto; }
bool port_uart_activar_rx(void) { rearmes++; return !fallo_puerto; }
bool port_uart_iniciar_tx(const uint8_t *b,uint16_t l) {
    CHECK(uart_procesar_tx(uart_instancia(),0)==UART_ERR_OCUPADO);
    CHECK(l==3 && b[0]==(uint8_t)('A'+tx_indice) && b[1]=='x' && b[2]=='y');
    memcpy(recibido_tx,b,l); longitud_tx=l;
    actual=(int)modos[tx_indice++];
    return actual!=1;
}
void port_uart_cancelar_tx(void) {
    abortos++;
    /* Un callback de la operacion cancelada llega cuando activa ya es false. */
    uart_fin_tx_desde_isr(true);
}

int test_main(void) {
    uart_driver_t *u=uart_instancia(); uart_rx_t rx={77,true}; uint8_t texto[UART_TX_MAX + 1U]={0};
    CHECK(uart_init(NULL)==UART_ERR_PARAM);
    CHECK(uart_enviar(u,texto,1,0)==UART_ERR_STATE);
    CHECK(uart_recibir(u,&rx,0)==UART_ERR_STATE);
    CHECK(uart_activar_rx(u)==UART_ERR_STATE);
    CHECK(uart_procesar_tx(NULL,0)==UART_ERR_PARAM);
    CHECK(uart_procesar_tx(u,1001)==UART_ERR_PARAM);
    CHECK(uart_procesar_tx(u,0)==UART_ERR_STATE);
    fallo_alloc=true; CHECK(uart_init(u)==UART_ERR_STATE); fallo_alloc=false;
    fallo_puerto=true; CHECK(uart_init(u)==UART_ERR_STATE); fallo_puerto=false;
    CHECK(liberaciones==4);
    CHECK(uart_init(u)==UART_OK);
    CHECK(uart_init(u)==UART_ERR_STATE);
    CHECK(uart_enviar(NULL,texto,1,0)==UART_ERR_PARAM);
    CHECK(uart_enviar(u,NULL,1,0)==UART_ERR_PARAM);
    CHECK(uart_enviar(u,texto,0,0)==UART_ERR_PARAM);
    CHECK(uart_enviar(u,texto,UART_TX_MAX + 1U,0)==UART_ERR_PARAM);
    CHECK(uart_enviar(u,texto,1,1001)==UART_ERR_PARAM);
    CHECK(uart_recibir(u,NULL,0)==UART_ERR_PARAM);
    CHECK(uart_recibir(NULL,&rx,0)==UART_ERR_PARAM);
    CHECK(uart_recibir(u,&rx,1001)==UART_ERR_PARAM);
    CHECK(uart_activar_rx(NULL)==UART_ERR_PARAM);
    scheduler=taskSCHEDULER_RUNNING;
    CHECK(uart_procesar_tx(u,7)==UART_TIMEOUT);
    CHECK(uart_diag.fallos_tx==0 && uart_diag.enviadas==0);
    fallo_puerto=true; CHECK(uart_activar_rx(u)==UART_ERR_STATE); fallo_puerto=false;
    CHECK(uart_activar_rx(u)==UART_OK);
    CHECK(uart_activar_rx(u)==UART_OK && rearmes==2); /* Idempotente. */
    CHECK(uart_recibir(u,&rx,10)==UART_TIMEOUT && rx.byte==77 && rx.discontinuidad);
    negar_mutex=true; CHECK(uart_recibir(u,&rx,5)==UART_ERR_OCUPADO); negar_mutex=false;
    uart_byte_desde_isr('a'); demora_mutex=7;
    CHECK(uart_recibir(u,&rx,10)==UART_OK && rx.byte=='a' && !rx.discontinuidad);
    CHECK(espera_rx==3);
    demora_mutex=7; ahora=0xfffffffCU;
    CHECK(uart_recibir(u,&rx,10)==UART_TIMEOUT && espera_rx==3 && ahora==6);
    for(unsigned i=0;i<UART_RX_COLA;i++) uart_byte_desde_isr((uint8_t)i);
    uart_byte_desde_isr(99); CHECK(uart_diag.descartados_rx==1);
    for(unsigned i=0;i<UART_RX_COLA;i++) {
        CHECK(uart_recibir(u,&rx,0)==UART_OK && rx.byte==i && !rx.discontinuidad);
    }
    uart_byte_desde_isr('b');
    CHECK(uart_recibir(u,&rx,0)==UART_OK && rx.discontinuidad);
    uart_error_rx_desde_isr(false); uart_byte_desde_isr('c');
    CHECK(uart_recibir(u,&rx,0)==UART_OK && rx.discontinuidad);
    uart_error_rx_desde_isr(true); uart_byte_desde_isr('d');
    CHECK(uart_diag.fallos_rearme_rx==1 && uart_recibir(u,&rx,0)==UART_TIMEOUT);
    CHECK(uart_activar_rx(u)==UART_OK && rearmes==3);
    uart_byte_desde_isr('e'); CHECK(uart_recibir(u,&rx,0)==UART_OK && rx.discontinuidad);
    for(unsigned i=0;i<UART_TX_COLA;i++) {
        uint8_t copia[3]={(uint8_t)('A'+i),'x','y'};
        CHECK(uart_enviar(u,copia,3,0)==UART_OK); copia[0]='Z';
    }
    CHECK(uart_enviar(u,texto,1,0)==UART_ERR_COLA);
    TickType_t antes=ahora;
    CHECK(uart_enviar(u,texto,1,17)==UART_ERR_COLA && ahora-antes==17);
    uart_fin_tx_desde_isr(false); CHECK(sems[0].count==0); /* Callback inactivo. */
    sems[0].count=1; /* Aviso viejo: el worker lo limpia antes del primer TX. */
    run_worker=true;
    for(unsigned i=0;i<6;i++) {
        uart_status_t r=uart_procesar_tx(u,1000);
        CHECK(r==(modos[i]==0 ? UART_OK : UART_ERR_TX));
    }
    verificar_worker();
    run_worker=false;
    CHECK(uart_procesar_tx(u,0)==UART_TIMEOUT);
    CHECK(uart_diag.fallos_tx==3);
    /* Limite nuevo: la cola conserva los 128 bytes por copia. */
    for (unsigned i=0; i<UART_TX_MAX; ++i) texto[i]=(uint8_t)i;
    CHECK(uart_enviar(u,texto,UART_TX_MAX,0)==UART_OK);
    CHECK(colas[0].size==UART_TX_MAX+2U && colas[0].count==1U);
    uint16_t largo_guardado;
    memcpy(&largo_guardado,colas[0].bytes[0],sizeof(largo_guardado));
    CHECK(largo_guardado==128U);
    CHECK(memcmp(colas[0].bytes[0]+2,texto,128U)==0);
    texto[127]=0;
    CHECK(colas[0].bytes[0][129]==127U);
    test_stop();
}
