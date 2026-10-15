#include "serial_prueba.h"
#include <string.h>
volatile uint32_t test_checks,test_failed_line,test_done;
#define CHECK(x) do { ++test_checks; if (!(x) && !test_failed_line) test_failed_line=__LINE__; } while(0)
static serial_linea_t linea;
static uint32_t ahora;
static serial_linea_resultado_t meter(const char *s) {
    serial_linea_resultado_t r=SERIAL_NADA;
    while(*s) r=serial_linea_byte(&linea,(uint8_t)*s++,false,ahora++);
    return r;
}
int test_main(void) {
    char respuesta[96]; serial_prueba_estado_t estado={0};
    CHECK(meter("PI")==SERIAL_NADA);
    CHECK(meter("NG\r")==SERIAL_LISTA && strcmp(linea.texto,"PING")==0);
    CHECK(meter("\n")==SERIAL_NADA);
    CHECK(serial_prueba_responder(&estado,linea.texto,respuesta,sizeof respuesta));
    CHECK(strcmp(respuesta,"PONG\r\n")==0);
    CHECK(meter("\n\r\n")==SERIAL_NADA);
    CHECK(serial_prueba_responder(&estado,"ECO hola",respuesta,sizeof respuesta));
    CHECK(strcmp(respuesta,"ECO hola\r\n")==0);
    CHECK(!serial_prueba_responder(&estado,"ECO ",respuesta,sizeof respuesta));
    CHECK(!serial_prueba_responder(&estado,"RESET",respuesta,sizeof respuesta));
    CHECK(strcmp(respuesta,"ERR COMANDO\r\n")==0);
    CHECK(serial_prueba_responder(&estado,"CONFIG 42",respuesta,sizeof respuesta));
    CHECK(estado.configuracion==42 && strcmp(respuesta,"OK CONFIG 42\r\n")==0);
    const char *invalidos[]={"CONFIG ","CONFIG -1","CONFIG +1","CONFIG 101","CONFIG 4294967296","CONFIG 1x","CONFIG 10 ","CONFIG  9"};
    for(unsigned i=0;i<sizeof invalidos/sizeof invalidos[0];i++) {
        CHECK(!serial_prueba_responder(&estado,invalidos[i],respuesta,sizeof respuesta));
        CHECK(estado.configuracion==42 && strcmp(respuesta,"ERR CONFIG\r\n")==0);
    }
    CHECK(serial_prueba_responder(&estado,"CONFIG 0",respuesta,sizeof respuesta));
    CHECK(serial_prueba_responder(&estado,"CONFIG 100",respuesta,sizeof respuesta));
    estado.sensor_estado=4; estado.distancia_mm=135; estado.tiene_valida=true;
    CHECK(serial_prueba_responder(&estado,"ESTADO",respuesta,sizeof respuesta));
    CHECK(strcmp(respuesta,"ESTADO cfg=100 sensor=4 mm=135 valida=0 tiene=1\r\n")==0);
    CHECK(estado.comandos_ok==6);
    CHECK(meter("PIN")==SERIAL_NADA);
    CHECK(serial_linea_byte(&linea,'G',true,ahora++)==SERIAL_PERDIDA);
    CHECK(meter("\n")==SERIAL_NADA);
    CHECK(meter("PING\n")==SERIAL_LISTA);
    CHECK(serial_linea_byte(&linea,0,false,ahora++)==SERIAL_INVALIDA);
    CHECK(meter("PING\r\n")==SERIAL_NADA); /* No ejecutar sufijo. */
    for(unsigned i=0;i<SERIAL_LINEA_MAX;i++) CHECK(meter("A")==SERIAL_NADA);
    CHECK(meter("X")==SERIAL_LARGA);
    CHECK(meter("\n")==SERIAL_NADA);
    for(unsigned i=0;i<SERIAL_LINEA_MAX;i++) (void)meter("B");
    CHECK(meter("\n")==SERIAL_LISTA && strlen(linea.texto)==SERIAL_LINEA_MAX);
    CHECK(meter("CONFIG 5")==SERIAL_NADA);
    CHECK(serial_linea_expirar(&linea,linea.ultimo_ms+999)==SERIAL_NADA);
    CHECK(serial_linea_expirar(&linea,linea.ultimo_ms+1000)==SERIAL_INCOMPLETA);
    CHECK(meter("0\n")==SERIAL_NADA);
    CHECK(meter("PING\n")==SERIAL_LISTA);
    linea=(serial_linea_t){0}; ahora=0xfffffff0U;
    CHECK(meter("P")==SERIAL_NADA);
    CHECK(serial_linea_expirar(&linea,984U)==SERIAL_INCOMPLETA);
    CHECK(meter("\n")==SERIAL_NADA);
    for(unsigned i=0;i<100;i++) CHECK(meter("PING\n")==SERIAL_LISTA);
    test_done=1; return 0;
}
