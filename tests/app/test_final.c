/* Bucles reales de las seis tareas; RTOS/driver UART simulados. Sin scheduler. */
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
static void *argumentos[6];
static unsigned creadas,colas,paso,modo,envios,ordenes,publicados,tx_llamadas,demoras;
static unsigned fase_rx,indice_rx;
static bool correlacionado;
static uint32_t w_notificada;
static bool w_entregada;
static unsigned paso_w, tx_w;
static unsigned paso_boot, anuncios_boot, avisos_rx;
static unsigned paso_cierre, notificaciones_cierre, tx_cierre;
static uint32_t intentos_antes, fallos_antes;
static char mensajes[20][UART_TX_MAX + 1U];
static app_evento_t recibidos[4];
static app_orden_led_t orden_led[4];
static int mailbox, eventos,led_cola,led_dev,boton_dev,uart_dev;
static TickType_t ahora=100U;
int _getpid(void) { return 1; }
int _kill(int pid,int sig) { (void)pid; (void)sig; return -1; }
QueueHandle_t xQueueCreate(UBaseType_t largo,UBaseType_t tam)
{
    ++colas;
    CHECK((colas==1 && largo==4 && tam==sizeof(app_evento_t)) ||
          (colas==2 && largo==1 && tam==sizeof(app_orden_led_t)) ||
          (colas==3 && largo==1 && tam==sizeof(app_evento_t)));
    return colas==1 ? &eventos : (colas==2 ? &led_cola : &mailbox);
}
BaseType_t xTaskCreate(void (*f)(void *),const char *nombre,uint16_t pila,
                      void *arg,UBaseType_t prioridad,void *handle)
{
    const char *nombres[]={"periodica","boton","control","led","uart_rx","uart_tx"};
    const unsigned prios[]={2,3,1,2,1,1}, pilas[]={384,384,384,256,384,256};
    CHECK(creadas<6);
    CHECK(strcmp(nombre,nombres[creadas])==0 && pila==pilas[creadas] && prioridad==prios[creadas]);
    CHECK(arg==(creadas==5 ? &uart_dev : NULL));
    tareas[creadas]=f; argumentos[creadas++]=arg;
    *(TaskHandle_t *)handle=(TaskHandle_t)f;
    return pdPASS;
}
bool app_adquisicion_init(QueueHandle_t q) { CHECK(q==&eventos); return true; }
bool app_adquisicion_ejecutar(app_origen_t o) { (void)o; CHECK(false); return false; }
led_t *led_instancia(void) { return (led_t *)&led_dev; }
boton_t *boton_instancia(void) { return (boton_t *)&boton_dev; }
uart_driver_t *uart_instancia(void) { return (uart_driver_t *)&uart_dev; }
led_status_t led_init(led_t *p) { CHECK(p==(led_t *)&led_dev); return LED_OK; }
boton_status_t boton_init(boton_t *p) { CHECK(p==(boton_t *)&boton_dev); return BOTON_OK; }
uart_status_t uart_init(uart_driver_t *p) { CHECK(p==(uart_driver_t *)&uart_dev); return UART_OK; }
led_status_t led_prender(led_t *p) { (void)p; CHECK(false); return LED_OK; }
led_status_t led_apagar(led_t *p) { (void)p; CHECK(false); return LED_OK; }
led_status_t led_toggle(led_t *p) { (void)p; CHECK(false); return LED_OK; }
boton_status_t boton_esperar_pulsacion(boton_t *p,boton_evento_t *e,uint32_t ms)
{ (void)p;(void)e;(void)ms;CHECK(false);return BOTON_TIMEOUT; }
TickType_t xTaskGetTickCount(void) { return ahora; }
size_t xPortGetMinimumEverFreeHeapSize(void) { return 1000U; }
UBaseType_t uxTaskGetStackHighWaterMark(void *p) { CHECK(p==NULL); return 100U; }
void vTaskSuspend(TaskHandle_t p) { (void)p;CHECK(false);longjmp(salida,1); }
void vTaskDelayUntil(TickType_t *p,TickType_t n) { (void)p;(void)n;CHECK(false); }
void vTaskDelay(TickType_t n) { CHECK(n==20U); ++demoras; ahora+=n; }
BaseType_t xQueueOverwrite(QueueHandle_t q,const void *p)
{
    CHECK(q==&led_cola && (modo==0 || modo==3) && ordenes<4);
    orden_led[ordenes++]=*(const app_orden_led_t *)p;
    return pdPASS;
}
BaseType_t xQueueReceive(QueueHandle_t q,void *p,TickType_t espera)
{
    if (q==&mailbox) {
        CHECK(espera==0);
        if (modo==5U && (paso_cierre==1U || paso_cierre==2U || paso_cierre==3U ||
                        paso_cierre==4U || paso_cierre==6U || paso_cierre==7U)) {
            uint32_t id=paso_cierre<=3U ? 601U : (paso_cierre==4U ? 603U : 605U);
            *(app_evento_t *)p=(app_evento_t){.tipo=APP_EVENTO_SENSOR,.request_id=id,
                .datos.sensor={.origen=APP_ORIGEN_WEB,.intento=id,.resultado=US015_OK,
                              .medicion={350U,2000U,id,ahora}}};
            return pdTRUE;
        }
        if (modo==3U && paso_w>=2U && !w_entregada) {
            w_entregada=true;
            *(app_evento_t *)p=(app_evento_t){.tipo=APP_EVENTO_SENSOR,.request_id=501U,
                .datos.sensor={.origen=APP_ORIGEN_WEB,.intento=50U,.resultado=US015_OK,
                              .medicion={350U,2000U,50U,ahora}}};
            return pdTRUE;
        }
        return pdFALSE;
    }
    if (modo==5U) {
        CHECK(q==&eventos && espera==20U);
        static const uint32_t ids[]={601U,602U,699U,603U,604U,605U,699U,0U,606U};
        if (paso_cierre==9U) longjmp(salida,1);
        uint32_t id=ids[paso_cierre++];
        if (id==0U) { ahora+=20U; return pdFALSE; }
        *(app_evento_t *)p=(app_evento_t){.tipo=APP_CMD_MEDIR,.request_id=id};
        return pdTRUE;
    }
    if (modo==4U) {
        CHECK(q==&eventos && espera==20U);
        app_evento_t e={0};
        switch (paso_boot++) {
        case 0: CHECK(envios==0U); e.tipo=APP_EVENTO_RX_LISTA; break;
        case 1: CHECK(anuncios_boot==1U); ahora+=1999U; return pdFALSE;
        case 2: CHECK(anuncios_boot==1U); ahora+=1U; return pdFALSE;
        case 3: CHECK(anuncios_boot==2U); e.tipo=APP_CMD_UMBRALES;
                e.request_id=701U; e.datos.umbrales.u1_mm=800U; e.datos.umbrales.u2_mm=400U; break;
        case 4: ahora+=2000U; return pdFALSE;
        case 5: CHECK(anuncios_boot==3U); e.tipo=APP_CMD_UMBRALES;
#ifdef TEST_BOOT_LEGACY
                e.request_id=0U;
#else
                e.request_id=702U;
#endif
                e.datos.umbrales.u1_mm=400U; e.datos.umbrales.u2_mm=800U; break;
        case 6: ahora+=4000U; return pdFALSE;
        case 7: CHECK(anuncios_boot==3U); e.tipo=APP_CMD_ESTADO; e.request_id=703U; break;
        case 8: e.tipo=APP_CMD_UMBRALES; /* Restaurar base de la regresion siguiente. */
                e.datos.umbrales.u1_mm=200U; e.datos.umbrales.u2_mm=600U; break;
        case 9: e.tipo=APP_EVENTO_RX_LISTA; break;
        default: CHECK(anuncios_boot==3U); longjmp(salida,1);
        }
        *(app_evento_t *)p=e; return pdTRUE;
    }
    if (modo==3U) {
        CHECK(q==&eventos && espera==20U);
        if (paso_w<2U) {
            *(app_evento_t *)p=(app_evento_t){.tipo=APP_CMD_MEDIR,.request_id=501U+paso_w++};
            return pdTRUE;
        }
        if (paso_w++==2U) { ahora+=20U; return pdFALSE; }
        longjmp(salida,1);
    }
    CHECK(modo==0 && q==&eventos && espera==20U);
    if (paso==8) longjmp(salida,1);
    app_evento_t e={0};
    if (paso==0 || paso==1 || paso==6) {
        e.tipo=APP_EVENTO_SENSOR;
        e.datos.sensor=(app_evento_medicion_t){
            .origen=paso==0 ? APP_ORIGEN_PERIODICA : APP_ORIGEN_BOTON,
            .resultado=paso==1 ? US015_ERR_SIN_ECO : US015_OK,
            .intento=paso==6 ? 3U : paso+1U,
            .medicion={paso==6 ? 900U : 350U,2000U,1U,paso==6 ? 30U : 10U}};
    } else if (paso==3 || paso==5) {
        e.tipo=APP_CMD_UMBRALES;
        e.datos.umbrales.u1_mm=paso==3 ? 400U : 800U;
        e.datos.umbrales.u2_mm=paso==3 ? 800U : 400U;
    } else e.tipo=APP_CMD_ESTADO;
    if (correlacionado && e.tipo != APP_EVENTO_SENSOR) e.request_id = 100U + paso;
    *(app_evento_t *)p=e; ++paso;
    return pdTRUE;
}
BaseType_t xQueueSend(QueueHandle_t q,const void *p,TickType_t espera)
{
    if (((const app_evento_t *)p)->tipo==APP_EVENTO_RX_LISTA) {
        CHECK(q==&eventos && espera==0); ++avisos_rx;
        return avisos_rx==1U ? pdFALSE : pdTRUE;
    }
    CHECK(modo==1 && q==&eventos &&
          espera==pdMS_TO_TICKS(APP_EVENTOS_ESPERA_PUBLICAR_MS) && publicados<4);
    recibidos[publicados++]=*(const app_evento_t *)p;
    if (publicados==1) ahora+=7U; /* Control libera lugar antes del plazo. */
    if (publicados==2) ahora+=espera; /* Sigue llena: se rechaza y se responde. */
    return publicados==2 ? pdFALSE : pdTRUE;
}
uart_status_t uart_enviar(uart_driver_t *p,const uint8_t *b,uint16_t l,uint32_t ms)
{
    CHECK(p==(uart_driver_t *)&uart_dev && l>0 && l<=UART_TX_MAX && ms==0);
    CHECK(b[l-1]=='\n' && envios<20);
    memcpy(mensajes[envios],b,l); mensajes[envios][l]='\0'; ++envios;
    if (modo==5U && strstr(mensajes[envios-1],"RSP,605,MEAS,")!=NULL)
        return ++tx_cierre==1U ? UART_ERR_COLA : UART_OK;
    if (modo==4U) {
        if (strcmp(mensajes[envios-1],"BOOT,2\n")==0) {
            ++anuncios_boot; return anuncios_boot==1U ? UART_ERR_COLA : UART_OK;
        }
        if (strstr(mensajes[envios-1],"ACK,SET_THRESH,")!=NULL) return UART_ERR_COLA;
    }
    if (modo==3U && strstr(mensajes[envios-1],"RSP,501,MEAS,")!=NULL) {
        ++tx_w; return UART_ERR_COLA; /* Ambos intentos fallan. */
    }
    return (modo==0 && envios==4) ||
           (modo==1 && strcmp(mensajes[envios-1],"ERR,COMMAND\n")==0) ? UART_ERR_COLA : UART_OK;
}
uart_status_t uart_activar_rx(uart_driver_t *p)
{
    CHECK(p==(uart_driver_t *)&uart_dev && modo==1);
    static bool fallo_inicial=true;
    if (fallo_inicial) { fallo_inicial=false;return UART_ERR_STATE; }
    return UART_OK;
}
uart_status_t uart_recibir(uart_driver_t *p,uart_rx_t *b,uint32_t ms)
{
    CHECK(p==(uart_driver_t *)&uart_dev && ms==20 && modo==1);
    const char *partes[]={"GET_STATUS\r\nSET_THRESH,400,800\nPING\nGET_STA",
        "TUS\nGET_STATUS\nGET_STATUS\n",
        "XXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXX\n",
        "\x01\nGET_STATUS\n"};
    if (correlacionado) {
        const char *entrada="REQ,301,GET_STATUS\nREQ,302,SET_THRESH,400,800\nREQ,303,PING\nREQ,0,GET_STATUS\n";
        if (!entrada[indice_rx]) longjmp(salida,1);
        b->discontinuidad=false; b->byte=(uint8_t)entrada[indice_rx++];
        ++ahora; return UART_OK;
    }
    if (fase_rx==4) longjmp(salida,1);
    if (partes[fase_rx][indice_rx]=='\0') {
        ++fase_rx; indice_rx=0;
        if (fase_rx==1) { ahora+=201U; return UART_TIMEOUT; }
        if (fase_rx==4) longjmp(salida,1);
    }
    b->discontinuidad=fase_rx==1 && indice_rx>=4 && indice_rx<=6;
    b->byte=(uint8_t)partes[fase_rx][indice_rx++];
    ++ahora;return UART_OK;
}
uart_status_t uart_procesar_tx(uart_driver_t *p,uint32_t ms)
{
    CHECK(modo==2 && p==(uart_driver_t *)&uart_dev && ms==1000);
    if (tx_llamadas==4) longjmp(salida,1);
    const uart_status_t estados[]={UART_TIMEOUT,UART_OK,UART_ERR_TX,UART_ERR_STATE};
    return estados[tx_llamadas++];
}

int test_main(void)
{
    CHECK(app_integracion_init());
    CHECK(creadas==6 && colas==3 && app_integracion_diag.inicializada);
    CHECK(!app_integracion_diag.control.tiene_valida && !app_integracion_diag.control.tiene_intento);
    CHECK(app_integracion_diag.control.ultimo_resultado==US015_ERR_STATE);
    modo=4U; ahora=UINT32_MAX-1000U;
    if (setjmp(salida)==0) tareas[2](argumentos[2]);
    CHECK(anuncios_boot==3U && envios==7U);
    CHECK(strcmp(mensajes[2],"RSP,701,ERR,THRESH\n")==0);
#ifdef TEST_BOOT_LEGACY
    CHECK(strcmp(mensajes[4],"ACK,SET_THRESH,400,800\n")==0);
#else
    CHECK(strcmp(mensajes[4],"RSP,702,ACK,SET_THRESH,400,800\n")==0);
#endif
    CHECK(strcmp(mensajes[5],"RSP,703,STATUS,0,0,0,-,0,0,N,-,400,800,0\n")==0);
    CHECK(strcmp(mensajes[6],"ACK,SET_THRESH,200,600\n")==0);
    CHECK(app_integracion_diag.control.umbral_1_mm==200U);
    CHECK(app_integracion_diag.control.umbral_2_mm==600U);
    app_integracion_diag.fallos_envio_control=0;
    app_integracion_diag.errores_config=0;
    app_integracion_diag.comandos_procesados=0;
    modo=0U; ahora=100U; envios=0U;
    if (setjmp(salida)==0) tareas[2](argumentos[2]);
    const char *esperados[]={"MEAS,1,350,P\n","ERR,SENSOR,2,4,B\n",
        "STATUS,1,1,350,P,90,2,4,B,200,600,250\n", "ACK,SET_THRESH,400,800\n",
        "STATUS,1,1,350,P,90,2,4,B,400,800,100\n", "ERR,THRESH\n",
        "MEAS,3,900,B\n", "STATUS,1,3,900,B,70,3,0,B,400,800,1000\n"};
    CHECK(envios==8);
    for (unsigned i=0;i<8;++i) CHECK(strcmp(mensajes[i],esperados[i])==0);
    CHECK(ordenes==3 && orden_led[0].semiperiodo_ms==250 &&
          orden_led[1].semiperiodo_ms==100 && orden_led[2].semiperiodo_ms==1000);
    CHECK(app_integracion_diag.fallos_envio_control==1 && app_integracion_diag.errores_config==1);
    CHECK(app_integracion_diag.comandos_procesados==5 && app_integracion_diag.control.intentos==3);
    correlacionado=true; paso=0; envios=0; ordenes=0;
    if (setjmp(salida)==0) tareas[2](argumentos[2]);
    CHECK(envios==8);
    CHECK(strncmp(mensajes[2], "RSP,102,STATUS,", strlen("RSP,102,STATUS,"))==0);
    CHECK(strcmp(mensajes[3], "RSP,103,ACK,SET_THRESH,400,800\n")==0);
    CHECK(strcmp(mensajes[5], "RSP,105,ERR,THRESH\n")==0);
    CHECK(strncmp(mensajes[6], "MEAS,", 5U)==0);
    correlacionado=false; envios=0;
    modo=1;
    if (setjmp(salida)==0) tareas[4](argumentos[4]);
    CHECK(avisos_rx==2U);
    CHECK(publicados==4 && recibidos[0].tipo==APP_CMD_ESTADO);
    CHECK(recibidos[1].tipo==APP_CMD_UMBRALES && recibidos[1].datos.umbrales.u1_mm==400);
    CHECK(recibidos[2].tipo==APP_CMD_ESTADO && recibidos[3].tipo==APP_CMD_ESTADO);
    CHECK(app_integracion_diag.eventos_descartados_rx==1 && app_integracion_diag.errores_comando==1);
    CHECK(app_integracion_diag.errores_linea==4 && app_integracion_diag.fallos_envio_rx==1);
    CHECK(app_integracion_diag.control.ultima_valida.distancia_mm==900); /* RX no escribe estado. */
    CHECK(demoras==1 && app_integracion_diag.rx_habilitada);
    correlacionado=true; indice_rx=0; publicados=0; envios=0;
    if (setjmp(salida)==0) tareas[4](argumentos[4]);
    CHECK(publicados==2 && recibidos[0].request_id==301U && recibidos[1].request_id==302U);
    CHECK(envios==3);
    CHECK(strcmp(mensajes[0], "RSP,302,ERR,EVENT_QUEUE\n")==0);
    CHECK(strcmp(mensajes[1], "RSP,303,ERR,COMMAND\n")==0);
    CHECK(strcmp(mensajes[2], "ERR,COMMAND\n")==0);
    modo=2;
    if (setjmp(salida)==0) tareas[5](argumentos[5]);
    CHECK(tx_llamadas==4 && demoras==2); /* Cola vacia/fallo TX no se consideran fallo de contrato. */
    modo=3U; envios=0; ordenes=0;
    if (setjmp(salida)==0) tareas[2](argumentos[2]);
    CHECK(w_notificada==501U && w_entregada && tx_w==2U);
    CHECK(envios==3U && strcmp(mensajes[0],"RSP,502,ERR,BUSY\n")==0);
    CHECK(strcmp(mensajes[1],"RSP,501,MEAS,50,350,W\n")==0);
    CHECK(strcmp(mensajes[1],mensajes[2])==0);
    CHECK(app_integracion_diag.control.ultimo_origen==APP_ORIGEN_WEB);
    /* Resultado+aviso, IDs viejos, recuperacion y duplicado durante reintento TX. */
    modo=5U; envios=0;
    intentos_antes=app_integracion_diag.control.intentos;
    fallos_antes=app_integracion_diag.fallos_control;
    if (setjmp(salida)==0) tareas[2](argumentos[2]);
    CHECK(notificaciones_cierre==6U && envios==9U && tx_cierre==2U);
    const char *cierres[]={"RSP,601,MEAS,601,350,W\n","RSP,699,ERR,BUSY\n",
        "RSP,602,ERR,INTERNAL\n","RSP,603,MEAS,603,350,W\n",
        "RSP,604,ERR,INTERNAL\n","RSP,605,MEAS,605,350,W\n",
        "RSP,699,ERR,BUSY\n","RSP,605,MEAS,605,350,W\n",
        "RSP,606,ERR,INTERNAL\n"};
    for (unsigned i=0;i<9U;++i) CHECK(strcmp(mensajes[i],cierres[i])==0);
    CHECK(app_integracion_diag.control.intentos==intentos_antes+3U);
    CHECK(app_integracion_diag.control.ultimo_intento==605U);
    CHECK(app_integracion_diag.fallos_control==fallos_antes+6U);
    return test_failed_line!=0;
}

bool app_adquisicion_leer(app_origen_t origen, app_evento_medicion_t *salida_evento)
{ (void)origen; (void)salida_evento; CHECK(false); return false; }
BaseType_t xTaskNotify(TaskHandle_t tarea, uint32_t valor, eNotifyAction accion)
{
    if (modo==5U) {
        CHECK(tarea==(TaskHandle_t)tareas[0] && accion==eSetValueWithoutOverwrite);
        CHECK(valor==601U+notificaciones_cierre); ++notificaciones_cierre;
        return pdPASS;
    }
    CHECK(modo==3U && tarea==(TaskHandle_t)tareas[0] && accion==eSetValueWithoutOverwrite);
    CHECK(w_notificada==0U); w_notificada=valor; return pdPASS;
}

BaseType_t xTaskNotifyWait(uint32_t entrada, uint32_t fin, uint32_t *valor, TickType_t espera)
{
    CHECK(entrada==0 && fin==UINT32_MAX && espera==0);
    *valor=0;
    if (modo==5U) {
        static const uint32_t avisos[]={0U,601U,601U,602U,602U,604U,605U,605U,0U,606U};
        CHECK(paso_cierre<10U); *valor=avisos[paso_cierre];
    }
    return *valor!=0U ? pdTRUE : pdFALSE;
}
