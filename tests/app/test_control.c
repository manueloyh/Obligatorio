#include "app_control.h"
#include <string.h>

volatile uint32_t test_checks, test_failed_line;
#define CHECK(x) do { ++test_checks; if (!(x) && !test_failed_line) test_failed_line=__LINE__; } while (0)

int test_main(void)
{
    app_control_estado_t estado;
    app_control_iniciar(&estado);
    CHECK(!estado.tiene_valida && !estado.tiene_intento);
    CHECK(estado.led.semiperiodo_ms == 0U);
    app_evento_medicion_t evento = {.origen=APP_ORIGEN_PERIODICA,
        .resultado=US015_ERR_SIN_ECO, .intento=1U, .fin_tick=20U};
    CHECK(!app_control_procesar(&estado, &evento));
    CHECK(!estado.tiene_valida && estado.led.semiperiodo_ms == 0U);
    CHECK(estado.tiene_intento && estado.errores == 1U);

    const uint32_t mm[] = {20U, 199U, 200U, 599U, 600U, 4000U};
    const uint32_t semiperiodos[] = {100U, 100U, 250U, 250U, 1000U, 1000U};
    evento.resultado = US015_OK;
    for (unsigned i=0; i<6U; ++i) {
        evento.medicion = (us015_medicion_t){mm[i], 1000U+i, i+1U, 100U+i};
        evento.fin_tick = 100U+i;
        evento.intento++;
        evento.origen = i & 1U ? APP_ORIGEN_BOTON : APP_ORIGEN_PERIODICA;
        CHECK(app_control_procesar(&estado, &evento) == ((i & 1U) == 0U));
        CHECK(estado.tiene_valida);
        CHECK(estado.ultima_valida.distancia_mm == mm[i]);
        CHECK(estado.ultima_valida.numero == i+1U);
        CHECK(estado.led.semiperiodo_ms == semiperiodos[i]);
        CHECK(estado.ultimo_origen == evento.origen);
    }
    us015_medicion_t valida = estado.ultima_valida;
    for (unsigned error=US015_ERR_PARAM; error<=US015_ERR_CAPTURA; ++error) {
        evento.resultado = (us015_status_t)error;
        evento.medicion = (us015_medicion_t){0};
        evento.fin_tick++;
        evento.intento++;
        CHECK(!app_control_procesar(&estado, &evento));
        CHECK(memcmp(&estado.ultima_valida, &valida, sizeof valida) == 0);
        CHECK(estado.tiene_valida && estado.led.semiperiodo_ms == 1000U);
        CHECK(estado.ultimo_resultado == (us015_status_t)error);
    }
    CHECK(app_control_antiguedad_ms(&estado, 200U) == 95U);
    estado.ultima_valida.tick = 0xfffffff0U;
    CHECK(app_control_antiguedad_ms(&estado, 0x20U) == 48U);
    evento.resultado=US015_OK;
    evento.intento++;
    evento.medicion=(us015_medicion_t){150U, 880U, 7U, 50U};
    CHECK(app_control_procesar(&estado, &evento));
    CHECK(estado.ultimo_resultado==US015_OK && estado.errores==9U);
    CHECK(estado.ultima_valida.distancia_mm==150U);
    CHECK(app_control_antiguedad_ms(&estado, 60U)==10U);

    /* Dos productores publicaron en orden inverso. El intento viejo no pisa
     * ni la ultima valida ni el resultado del intento mas nuevo. */
    app_control_estado_t antes=estado;
    evento.intento--;
    evento.medicion.distancia_mm=3000U;
    CHECK(!app_control_procesar(&estado, &evento));
    CHECK(estado.ultima_valida.distancia_mm==antes.ultima_valida.distancia_mm);
    CHECK(estado.ultimo_intento==antes.ultimo_intento);
    evento.resultado=US015_ERR_RANGO;
    CHECK(!app_control_procesar(&estado, &evento));
    CHECK(estado.ultimo_resultado==US015_OK);

    /* Error nuevo llega antes que la ultima valida disponible: conservar
     * ambos hechos, sin presentar el error como lectura correcta. */
    app_control_iniciar(&estado);
    evento.intento=22U; evento.resultado=US015_ERR_SIN_ECO;
    CHECK(!app_control_procesar(&estado, &evento));
    evento.intento=21U; evento.resultado=US015_OK;
    evento.medicion.distancia_mm=100U;
    CHECK(app_control_procesar(&estado, &evento));
    CHECK(estado.ultimo_intento==22U && estado.ultimo_resultado==US015_ERR_SIN_ECO);
    CHECK(estado.intento_ultima_valida==21U && estado.tiene_valida);

    app_control_iniciar(&estado);
    evento.intento=0xffffffffU;
    CHECK(app_control_procesar(&estado, &evento));
    evento.intento=0U; evento.medicion.distancia_mm=700U;
    CHECK(app_control_procesar(&estado, &evento));
    CHECK(estado.ultimo_intento==0U && estado.ultima_valida.distancia_mm==700U);
    evento.intento=0xffffffffU; evento.medicion.distancia_mm=100U;
    CHECK(!app_control_procesar(&estado, &evento));
    CHECK(estado.ultima_valida.distancia_mm==700U);
    CHECK(estado.origen_ultima_valida==evento.origen);
    app_control_estado_t previa=estado;
    const uint32_t invalidos[][2]={{0,600},{19,600},{200,200},{600,200},{200,4001},{UINT32_MAX,UINT32_MAX}};
    bool cambio=true;
    for (unsigned i=0;i<sizeof invalidos/sizeof invalidos[0];++i) {
        CHECK(!app_control_configurar(&estado,invalidos[i][0],invalidos[i][1],&cambio));
        CHECK(memcmp(&estado,&previa,sizeof estado)==0);
    }
    CHECK(app_control_configurar(&estado,800U,1000U,&cambio) && cambio);
    CHECK(estado.led.semiperiodo_ms==100U && estado.ultima_valida.distancia_mm==700U);
    CHECK(estado.ultimo_intento==previa.ultimo_intento && estado.ultimo_resultado==previa.ultimo_resultado);
    CHECK(app_control_configurar(&estado,800U,1000U,&cambio) && !cambio);
    evento.intento=1U; evento.origen=APP_ORIGEN_BOTON; evento.resultado=US015_ERR_SIN_ECO;
    CHECK(!app_control_procesar(&estado,&evento));
    CHECK(estado.ultimo_origen==APP_ORIGEN_BOTON && estado.origen_ultima_valida==previa.origen_ultima_valida);
    app_control_iniciar(&estado);
    CHECK(app_control_configurar(&estado,20U,4000U,&cambio) && !cambio);
    CHECK(!estado.tiene_valida && estado.led.semiperiodo_ms==0U);
    return test_failed_line != 0U;
}
