#include "app_adquisicion.h"
#include "app_eventos.h"
#include <string.h>

volatile uint32_t test_checks, test_failed_line;
#define CHECK(x) do { ++test_checks; if (!(x) && !test_failed_line) test_failed_line=__LINE__; } while (0)
static int cola, sensor;
static bool envio_falla;
static unsigned leidas, enviadas;
static us015_status_t init_resultado=US015_OK, lectura_resultado=US015_OK;
static app_evento_medicion_t eventos[4];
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
    CHECK(h==&cola && espera==0U);
    const app_evento_t *mensaje=dato;
    CHECK(mensaje->tipo==APP_EVENTO_SENSOR);
    eventos[enviadas++]=mensaje->datos.sensor;
    return envio_falla ? pdFALSE : pdTRUE;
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
    CHECK(!app_adquisicion_ejecutar(APP_ORIGEN_PERIODICA));
    CHECK(enviadas==3U && eventos[2].intento==3U);
    return test_failed_line != 0U;
}
