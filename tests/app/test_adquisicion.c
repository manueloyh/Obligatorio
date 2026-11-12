#include "app_adquisicion.h"
#include "app_eventos.h"
#include <string.h>

volatile uint32_t test_checks, test_failed_line;
#define CHECK(x) do { ++test_checks; if (!(x) && !test_failed_line) test_failed_line=__LINE__; } while (0)
static int cola, sensor;
static bool envio_falla;
static TickType_t espacio_en;
static unsigned leidas, enviadas;
static us015_status_t init_resultado=US015_OK, lectura_resultado=US015_OK;
static app_evento_medicion_t eventos[5];
static TickType_t ahora;

us015_t *us015_instancia(void) { return (us015_t *)&sensor; }
us015_status_t us015_init(us015_t *dev)
{
    CHECK(dev==(us015_t *)&sensor);
    return init_resultado;
}
us015_status_t us015_leer(us015_t *dev, us015_medicion_t *dato, uint32_t presupuesto)
{
    CHECK(dev==(us015_t *)&sensor && presupuesto==200U);
    ahora+=5U;
    ++leidas;
    *dato=(us015_medicion_t){123U, 724U, leidas, ahora};
    return lectura_resultado;
}
TickType_t xTaskGetTickCount(void) { return ahora; }
BaseType_t xQueueSend(QueueHandle_t h, const void *dato, TickType_t espera)
{
    CHECK(h==&cola && espera==pdMS_TO_TICKS(APP_EVENTOS_ESPERA_PUBLICAR_MS));
    const app_evento_t *mensaje=dato;
    CHECK(mensaje->tipo==APP_EVENTO_SENSOR);
    eventos[enviadas++]=mensaje->datos.sensor;
    if (envio_falla) { ahora+=espera; return pdFALSE; }
    CHECK(espacio_en<=espera);
    ahora+=espacio_en;
    espacio_en=0U;
    return pdTRUE;
}

int test_main(void)
{
    CHECK(!app_adquisicion_ejecutar(APP_ORIGEN_PERIODICA));
    CHECK(!app_adquisicion_init(NULL));
    init_resultado=US015_ERR_STATE;
    CHECK(!app_adquisicion_init(&cola));
    init_resultado=US015_OK;
    CHECK(app_adquisicion_init(&cola));
    CHECK(!app_adquisicion_init(&cola));
    CHECK(!app_adquisicion_ejecutar((app_origen_t)99));
    CHECK(app_adquisicion_ejecutar(APP_ORIGEN_PERIODICA));
    CHECK(leidas==1U && enviadas==1U);
    CHECK(eventos[0].intento==1U);
    CHECK(eventos[0].origen==APP_ORIGEN_PERIODICA && eventos[0].resultado==US015_OK);
    CHECK(eventos[0].medicion.distancia_mm==123U && eventos[0].fin_tick==5U);
    lectura_resultado=US015_ERR_RANGO;
    CHECK(app_adquisicion_ejecutar(APP_ORIGEN_BOTON));
    CHECK(leidas==2U && enviadas==2U);
    CHECK(eventos[1].intento==2U);
    CHECK(eventos[1].origen==APP_ORIGEN_BOTON && eventos[1].resultado==US015_ERR_RANGO);
    us015_medicion_t vacia={0};
    CHECK(memcmp(&eventos[1].medicion, &vacia, sizeof vacia)==0);
    envio_falla=true;
    TickType_t inicio=ahora;
    CHECK(!app_adquisicion_ejecutar(APP_ORIGEN_PERIODICA));
    CHECK(enviadas==3U && eventos[2].intento==3U);
    CHECK(ahora-inicio==5U+20U); /* Lectura y cola que nunca libera lugar. */
    envio_falla=false; espacio_en=7U; inicio=ahora;
    CHECK(app_adquisicion_ejecutar(APP_ORIGEN_BOTON));
    CHECK(ahora-inicio==5U+7U); /* Se publica antes del limite, sin repetir lectura. */
    CHECK(leidas==4U && enviadas==4U && eventos[3].intento==4U);
    CHECK(eventos[3].fin_tick==inicio+5U); /* Timestamp del intento, no del envio. */
    ahora=UINT32_MAX-2U;
    CHECK(app_adquisicion_ejecutar(APP_ORIGEN_PERIODICA));
    CHECK(eventos[4].fin_tick==2U); /* Fin del intento tras wrap del tick. */
    app_evento_medicion_t w;
    unsigned publicaciones_previas=enviadas;
    CHECK(app_adquisicion_leer(APP_ORIGEN_WEB,&w));
    CHECK(w.origen==APP_ORIGEN_WEB && w.intento==6U && enviadas==publicaciones_previas);
    CHECK(!app_adquisicion_leer(APP_ORIGEN_WEB,NULL));
    return test_failed_line != 0U;
}
