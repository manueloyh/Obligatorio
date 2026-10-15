/* C real del driver con tiempo, semaforos y pulsador simulados.
 * Los flancos se inyectan durante las esperas; no se modifica estado privado. */
#include "boton.h"
#include "port_boton.h"
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"
#include <stdbool.h>

volatile uint32_t test_checks, test_failed_line;
#define CHECK(x) do { test_checks++; if (!(x) && !test_failed_line) test_failed_line=__LINE__; } while (0)
typedef struct { bool mutex, taken; unsigned count; } sem_t;
typedef struct { TickType_t tick; bool down; } edge_t;
static sem_t sems[8], *mutex_sem, *edge_sem;
static unsigned sem_count, deleted, edge_count, edge_next;
static edge_t edges[32];
static TickType_t now, mutex_delay;
static bool down=true, port_fail, binary_fail, denied;
static int scheduler=taskSCHEDULER_NOT_STARTED;

TickType_t xTaskGetTickCount(void) { return now; }
TickType_t xTaskGetTickCountFromISR(void) { return now; }
BaseType_t xTaskGetSchedulerState(void) { return scheduler; }
bool port_boton_init(void) { return !port_fail; }
bool port_boton_pulsado(void) { return down; }
static void plan(void) { edge_count=edge_next=0; }
static void edge_in(TickType_t delay, bool level) {
    edges[edge_count++]=(edge_t){now+delay,level};
}
static void advance(TickType_t ticks) {
    TickType_t end=now+ticks;
    while (edge_next<edge_count && edges[edge_next].tick-now<=end-now) {
        now=edges[edge_next].tick;
        down=edges[edge_next++].down;
        boton_cambio_desde_isr();
    }
    now=end;
}
SemaphoreHandle_t xSemaphoreCreateMutex(void) {
    mutex_sem=&sems[sem_count++]; *mutex_sem=(sem_t){true,false,0}; return mutex_sem;
}
SemaphoreHandle_t xSemaphoreCreateBinary(void) {
    if (binary_fail) return NULL;
    edge_sem=&sems[sem_count++]; *edge_sem=(sem_t){false,false,0}; return edge_sem;
}
void vSemaphoreDelete(SemaphoreHandle_t sem) { (void)sem; deleted++; }
BaseType_t xSemaphoreGive(SemaphoreHandle_t handle) {
    sem_t *sem=handle;
    if (sem->mutex) sem->taken=false; else sem->count=1;
    return pdTRUE;
}
BaseType_t xSemaphoreGiveFromISR(SemaphoreHandle_t handle, BaseType_t *wake) {
    *wake=pdFALSE; return xSemaphoreGive(handle);
}
BaseType_t xSemaphoreTake(SemaphoreHandle_t handle, TickType_t wait) {
    sem_t *sem=handle;
    if (sem->mutex) {
        if (denied || sem->taken || mutex_delay>=wait) { advance(wait); return pdFALSE; }
        advance(mutex_delay); mutex_delay=0; sem->taken=true; return pdTRUE;
    }
    if (!sem->count && edge_next<edge_count && edges[edge_next].tick-now<=wait)
        advance(edges[edge_next].tick-now);
    else if (!sem->count) advance(wait);
    if (sem->count) { sem->count=0; return pdTRUE; }
    return pdFALSE;
}

int test_main(void) {
    boton_t *button=boton_instancia();
    boton_evento_t event={777,888};
    boton_cambio_desde_isr(); /* Antes del init debe ser inocuo. */
    CHECK(boton_init(NULL)==BOTON_ERR_PARAM);
    CHECK(boton_esperar_pulsacion(NULL,&event,100)==BOTON_ERR_PARAM);
    CHECK(boton_esperar_pulsacion(button,NULL,100)==BOTON_ERR_PARAM);
    CHECK(boton_esperar_pulsacion(button,&event,0)==BOTON_ERR_PARAM);
    CHECK(boton_esperar_pulsacion(button,&event,1001)==BOTON_ERR_PARAM);
    CHECK(boton_esperar_pulsacion(button,&event,100)==BOTON_ERR_STATE);
    port_fail=true;
    CHECK(boton_init(button)==BOTON_ERR_STATE && deleted==2);
    port_fail=false; binary_fail=true;
    CHECK(boton_init(button)==BOTON_ERR_STATE && deleted==3);
    binary_fail=false;
    CHECK(boton_init(button)==BOTON_OK);
    boton_cambio_desde_isr();
    CHECK(edge_sem->count==0);
    CHECK(boton_init(button)==BOTON_ERR_STATE);
    CHECK(boton_esperar_pulsacion(button,&event,100)==BOTON_ERR_STATE);
    scheduler=taskSCHEDULER_RUNNING;
    /* Encender con boton mantenido no publica una pulsacion ficticia. */
    CHECK(boton_esperar_pulsacion(button,&event,100)==BOTON_TIMEOUT);
    CHECK(now==100 && event.numero==777 && event.tick_confirmacion==888);
    CHECK(!mutex_sem->taken);

    plan(); edge_in(10,false); edge_in(60,true);
    CHECK(boton_esperar_pulsacion(button,&event,150)==BOTON_OK);
    CHECK(now==190 && event.numero==1 && event.tick_confirmacion==190);
    for (unsigned i=0;i<3;i++) CHECK(boton_esperar_pulsacion(button,&event,1000)==BOTON_TIMEOUT);
    CHECK(event.numero==1 && now==3190); /* Sin auto-repeticion en 3 s. */

    /* Rebotes de liberacion y nueva presion: solo una pulsacion adicional. */
    plan(); TickType_t start=now;
    edge_in(5,false); edge_in(10,true); edge_in(15,false);
    edge_in(20,true); edge_in(25,false); edge_in(70,true);
    CHECK(boton_esperar_pulsacion(button,&event,200)==BOTON_OK);
    CHECK(event.numero==2 && now-start==100);
    plan(); edge_in(5,false);
    CHECK(boton_esperar_pulsacion(button,&event,40)==BOTON_TIMEOUT);
    /* Pulsos demasiado breves y rebotes que vuelven a reposo no cuentan. */
    plan(); edge_in(5,true); edge_in(10,false); edge_in(15,true); edge_in(20,false);
    CHECK(boton_esperar_pulsacion(button,&event,80)==BOTON_TIMEOUT);
    CHECK(event.numero==2);
    plan(); start=now;
    edge_in(5,true); edge_in(10,false); edge_in(15,true);
    edge_in(20,false); edge_in(25,true);
    CHECK(boton_esperar_pulsacion(button,&event,100)==BOTON_OK);
    CHECK(event.numero==3 && now-start==55);
    /* Liberacion menor que 30 ms no rearma el boton. */
    plan(); edge_in(5,false); edge_in(20,true);
    CHECK(boton_esperar_pulsacion(button,&event,100)==BOTON_TIMEOUT);
    CHECK(event.numero==3);

    /* El estado del antirrebote persiste entre llamadas de plazo corto. */
    plan(); edge_in(0,false);
    CHECK(boton_esperar_pulsacion(button,&event,40)==BOTON_TIMEOUT);
    plan(); start=now; edge_in(5,true);
    CHECK(boton_esperar_pulsacion(button,&event,10)==BOTON_TIMEOUT);
    CHECK(event.numero==3 && now-start==10);
    CHECK(boton_esperar_pulsacion(button,&event,30)==BOTON_OK);
    CHECK(event.numero==4 && now-start==35);

    /* Multiples flancos antes de consumir el semaforo: usar el ultimo tick. */
    plan(); edge_in(0,false);
    CHECK(boton_esperar_pulsacion(button,&event,40)==BOTON_TIMEOUT);
    plan(); edge_in(5,true); edge_in(10,false); edge_in(15,true);
    scheduler=taskSCHEDULER_SUSPENDED;
    advance(20); start=now;
    scheduler=taskSCHEDULER_RUNNING;
    CHECK(edge_sem->count==1);
    CHECK(boton_esperar_pulsacion(button,&event,100)==BOTON_OK);
    CHECK(event.numero==5 && now-start==25);

    /* Presupuesto total incluye el mutex. */
    plan(); edge_in(0,false);
    CHECK(boton_esperar_pulsacion(button,&event,40)==BOTON_TIMEOUT);
    plan(); edge_in(95,true); start=now; mutex_delay=90;
    CHECK(boton_esperar_pulsacion(button,&event,100)==BOTON_TIMEOUT);
    CHECK(now-start==100 && event.numero==5 && !mutex_sem->taken);
    CHECK(boton_esperar_pulsacion(button,&event,30)==BOTON_OK);
    CHECK(event.numero==6 && now-start==125);
    denied=true; start=now;
    CHECK(boton_esperar_pulsacion(button,&event,33)==BOTON_ERR_OCUPADO);
    CHECK(now-start==33 && event.numero==6);
    denied=false;

    /* El tick de 32 bits puede dar la vuelta durante el antirrebote. */
    plan(); edge_in(0,false);
    CHECK(boton_esperar_pulsacion(button,&event,40)==BOTON_TIMEOUT);
    now=0xfffffff0U; plan(); start=now; edge_in(5,true);
    CHECK(boton_esperar_pulsacion(button,&event,100)==BOTON_OK);
    CHECK(now-start==35 && event.tick_confirmacion==19 && event.numero==7);
    CHECK(!mutex_sem->taken);
    return test_failed_line!=0;
}
