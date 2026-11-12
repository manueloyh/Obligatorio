#include "app_protocolo.h"
#include "serial_linea.h"
#include "uart_driver.h"
#include <string.h>

volatile uint32_t test_checks, test_failed_line;
#define CHECK(x) do { ++test_checks; if (!(x) && !test_failed_line) test_failed_line=__LINE__; } while (0)

int test_main(void)
{
    app_evento_t cmd={0};
    CHECK(app_protocolo_parsear("GET_STATUS",&cmd) && cmd.tipo==APP_CMD_ESTADO);
    CHECK(app_protocolo_parsear("SET_THRESH,200,600",&cmd) && cmd.tipo==APP_CMD_UMBRALES);
    CHECK(cmd.datos.umbrales.u1_mm==200 && cmd.datos.umbrales.u2_mm==600);
    CHECK(app_protocolo_parsear("SET_THRESH,00020,04000",&cmd));
    CHECK(cmd.datos.umbrales.u1_mm==20 && cmd.datos.umbrales.u2_mm==4000);
    CHECK(app_protocolo_parsear("SET_THRESH,600,200",&cmd)); /* Semantica es Control. */
    CHECK(app_protocolo_parsear("SET_THRESH,0,4294967295",&cmd));
    const char *malas[]={"", "PING", "GET_STATUS ", "get_status", "GET_STATUS,x",
        "SET_THRESH", "SET_THRESH,", "SET_THRESH,,600", "SET_THRESH,200,",
        "SET_THRESH,-1,600", "SET_THRESH,+200,600", "SET_THRESH, 200,600",
        "SET_THRESH,200,600 ", "SET_THRESH,200,600,700", "SET_THRESH,200,6x",
        "SET_THRESH,4294967296,600", "SET_THRESH,200,99999999999999999999"};
    app_evento_t intacto=cmd;
    for (unsigned i=0;i<sizeof malas/sizeof malas[0];++i) {
        CHECK(!app_protocolo_parsear(malas[i],&cmd));
        CHECK(memcmp(&cmd,&intacto,sizeof cmd)==0);
    }
    app_control_estado_t estado;
    app_control_iniciar(&estado);
    char texto[UART_TX_MAX+1U];
    CHECK(app_protocolo_estado(&estado,100U,texto,sizeof texto)>0);
    CHECK(strcmp(texto,"STATUS,0,0,0,-,0,0,N,-,200,600,0\n")==0);
    app_evento_medicion_t e={.origen=APP_ORIGEN_PERIODICA,.resultado=US015_OK,
        .intento=1,.fin_tick=10,.medicion={350,2059,1,10}};
    CHECK(app_control_procesar(&estado,&e));
    CHECK(app_protocolo_medicion(&e,texto,sizeof texto)==strlen("MEAS,1,350,P\n"));
    CHECK(strcmp(texto,"MEAS,1,350,P\n")==0);
    e.intento=2; e.origen=APP_ORIGEN_BOTON; e.resultado=US015_ERR_SIN_ECO;
    CHECK(!app_control_procesar(&estado,&e));
    CHECK(app_protocolo_estado(&estado,100U,texto,sizeof texto)>0);
    CHECK(strcmp(texto,"STATUS,1,1,350,P,90,2,4,B,200,600,250\n")==0);
    CHECK(app_protocolo_medicion(&e,texto,sizeof texto)>0);
    CHECK(strcmp(texto,"ERR,SENSOR,2,4,B\n")==0);
    CHECK(app_protocolo_ack(&estado,texto,sizeof texto)>0);
    CHECK(strcmp(texto,"ACK,SET_THRESH,200,600\n")==0);
    estado.intento_ultima_valida=UINT32_MAX; estado.ultimo_intento=UINT32_MAX;
    estado.ultima_valida.distancia_mm=4000; estado.ultima_valida.tick=1;
    estado.umbral_1_mm=3999; estado.umbral_2_mm=4000;
    CHECK(app_protocolo_estado(&estado,0,texto,sizeof texto)>0);
    CHECK(strlen(texto)<=UART_TX_MAX);
    size_t necesaria=strlen(texto);
    for (size_t cap=0;cap<=necesaria;++cap)
        CHECK(app_protocolo_estado(&estado,0,texto,cap)==0);
    CHECK(app_protocolo_estado(&estado,0,texto,necesaria+1)==necesaria);
    CHECK(app_protocolo_ack(&estado,texto,4)==0);
    CHECK(app_protocolo_medicion(&e,texto,4)==0);

    /* Ambos origenes usan el mismo formato, sin marca de tick adicional. */
    e.resultado=US015_OK;
    CHECK(app_protocolo_medicion(&e,texto,sizeof texto)>0);
    CHECK(strcmp(texto,"MEAS,2,350,B\n")==0);
    e.origen=APP_ORIGEN_PERIODICA; e.intento=UINT32_MAX;
    e.resultado=US015_ERR_SIN_ECO;
    CHECK(app_protocolo_medicion(&e,texto,sizeof texto)>0);
    CHECK(strcmp(texto,"ERR,SENSOR,4294967295,4,P\n")==0);
    e.resultado=US015_OK; e.medicion.distancia_mm=4000U;
    CHECK(app_protocolo_medicion(&e,texto,sizeof texto)>0);
    CHECK(strcmp(texto,"MEAS,4294967295,4000,P\n")==0);
    necesaria=strlen(texto);
    for (size_t cap=0;cap<=necesaria;++cap)
        CHECK(app_protocolo_medicion(&e,texto,cap)==0);
    CHECK(app_protocolo_medicion(&e,texto,necesaria+1)==necesaria);

    serial_linea_t linea={0};
    CHECK(serial_linea_byte(&linea,'G',false,0xfffffff0U)==SERIAL_NADA);
    CHECK(serial_linea_expirar(&linea,183U)==SERIAL_NADA);
    CHECK(serial_linea_expirar(&linea,184U)==SERIAL_INCOMPLETA);
    CHECK(serial_linea_byte(&linea,'X',false,185U)==SERIAL_NADA);
    CHECK(serial_linea_byte(&linea,'\n',false,186U)==SERIAL_NADA);
    const char *s="GET_STATUS\r\n";
    unsigned listas=0;
    for (uint32_t i=0;s[i];++i) {
        serial_linea_resultado_t r=serial_linea_byte(&linea,(uint8_t)s[i],false,200U+i);
        if (r==SERIAL_LISTA) { ++listas; CHECK(app_protocolo_parsear(linea.texto,&cmd)); }
    }
    CHECK(listas==1 && cmd.tipo==APP_CMD_ESTADO);
    /* Encuadre final: limite exacto, exceso, vacias y recuperacion. */
    CHECK(serial_linea_byte(&linea,'\n',false,230U)==SERIAL_NADA);
    for (unsigned i=0;i<SERIAL_LINEA_MAX;++i)
        CHECK(serial_linea_byte(&linea,'A',false,240U+i)==SERIAL_NADA);
    CHECK(serial_linea_byte(&linea,'\n',false,304U)==SERIAL_LISTA);
    CHECK(strlen(linea.texto)==SERIAL_LINEA_MAX);
    for (unsigned i=0;i<SERIAL_LINEA_MAX;++i)
        (void)serial_linea_byte(&linea,'B',false,310U+i);
    CHECK(serial_linea_byte(&linea,'X',false,374U)==SERIAL_LARGA);
    CHECK(serial_linea_byte(&linea,'\n',false,375U)==SERIAL_NADA);
    CHECK(serial_linea_byte(&linea,'G',false,380U)==SERIAL_NADA);
    CHECK(serial_linea_byte(&linea,0U,false,381U)==SERIAL_INVALIDA);
    CHECK(serial_linea_byte(&linea,'\n',false,382U)==SERIAL_NADA);
    CHECK(serial_linea_byte(&linea,'G',true,383U)==SERIAL_PERDIDA);
    CHECK(serial_linea_byte(&linea,'\n',false,384U)==SERIAL_NADA);
    for (unsigned i=0;i<100U;++i) {
        for (unsigned j=0;s[j];++j)
            if (serial_linea_byte(&linea,(uint8_t)s[j],false,400U+i*20U+j)==SERIAL_LISTA)
                ++listas;
    }
    CHECK(listas==101U);
    CHECK(app_protocolo_parsear("REQ,101,GET_STATUS", &cmd));
    CHECK(cmd.tipo == APP_CMD_ESTADO && cmd.request_id == 101U);
    CHECK(app_protocolo_parsear("REQ,4294967295,SET_THRESH,400,800", &cmd));
    CHECK(cmd.request_id == UINT32_MAX && cmd.datos.umbrales.u1_mm == 400U);
    CHECK(app_protocolo_parsear("GET_STATUS", &cmd) && cmd.request_id == 0U);
    const char *req_malas[] = {"REQ,0,GET_STATUS", "REQ,-1,GET_STATUS",
        "REQ,4294967296,GET_STATUS", "REQ,,GET_STATUS", "REQ,1",
        "REQ,1,GET_STATUS,x", "REQ,1,SET_THRESH,20,", "MEASURE"};
    for (unsigned i = 0; i < sizeof(req_malas)/sizeof(req_malas[0]); ++i) {
        app_evento_t previo = cmd;
        CHECK(!app_protocolo_parsear(req_malas[i], &cmd));
        CHECK(memcmp(&previo, &cmd, sizeof(cmd)) == 0);
    }
    CHECK(app_protocolo_request_id("REQ,42,PING") == 42U);
    CHECK(app_protocolo_request_id("REQ,42,") == 42U);
    CHECK(app_protocolo_request_id("REQ,42x,PING") == 0U);
    CHECK(app_protocolo_request_id("REQ,0,PING") == 0U);
    CHECK(app_protocolo_request_id("REQ,4294967296,PING") == 0U);
    CHECK(app_protocolo_parsear("REQ,5,MEASURE", &cmd));
    CHECK(cmd.tipo==APP_CMD_MEDIR && cmd.request_id==5U);
    e.origen=APP_ORIGEN_WEB;
    CHECK(app_protocolo_medicion(&e,texto,sizeof(texto))>0U);
    CHECK(strstr(texto,",W\n")!=NULL);
    char rsp[UART_TX_MAX + 1U];
    CHECK(app_protocolo_error(42U, "COMMAND", rsp, sizeof(rsp)) > 0U);
    CHECK(strcmp(rsp, "RSP,42,ERR,COMMAND\n") == 0);
    CHECK(app_protocolo_error(0U, "COMMAND", rsp, sizeof(rsp)) > 0U);
    CHECK(strcmp(rsp, "ERR,COMMAND\n") == 0);
    size_t n = app_protocolo_estado(&estado, UINT32_MAX, rsp, sizeof(rsp));
    CHECK(app_protocolo_respuesta(UINT32_MAX, rsp, sizeof(rsp), n) == n + 15U);
    CHECK(strncmp(rsp, "RSP,4294967295,STATUS,", strlen("RSP,4294967295,STATUS,")) == 0);
    /* 15 bytes de prefijo + 113 de payload = 128, incluido LF. */
    memset(rsp, 'X', 112U); rsp[112] = '\n'; rsp[113] = 0;
    CHECK(app_protocolo_respuesta(UINT32_MAX, rsp, sizeof(rsp), 113U) == 128U);
    CHECK(rsp[127] == '\n' && rsp[128] == 0);
    memset(rsp, 'X', 113U); rsp[113] = '\n'; rsp[114] = 0;
    CHECK(app_protocolo_respuesta(UINT32_MAX, rsp, sizeof(rsp), 114U) == 0U);
    strcpy(rsp, "ERR,THRESH\n");
    CHECK(app_protocolo_respuesta(1U, rsp, 17U, 11U) == 0U);
    CHECK(app_protocolo_respuesta(1U, rsp, sizeof(rsp), 0U) == 0U);
    return test_failed_line!=0;
}
