#ifndef PORT_US015_H
#define PORT_US015_H
#include <stdbool.h>
#include <stdint.h>

/* El inicio distingue entrada alta de fallo de preparacion. */
typedef enum { PORT_INICIO_OK, PORT_INICIO_ECHO_ALTO, PORT_INICIO_NO_LISTO } port_inicio_t;

typedef enum { PORT_ECO_OK, PORT_ECO_INVALIDO, PORT_ECO_DESBORDE, PORT_ECO_AUSENTE } port_eco_estado_t;
typedef struct {
    uint32_t pulso_us;
    port_eco_estado_t estado;
} port_eco_t;

/* Diagnostico del port para el debugger; no comunica datos entre tareas. */
typedef enum {
    PORT_DIAG_INACTIVO = 0,
    PORT_DIAG_ESPERA_SUBIDA,
    PORT_DIAG_ESPERA_BAJADA,
    PORT_DIAG_OK,
    PORT_DIAG_SIN_ECO,
    PORT_DIAG_DESBORDE,
    PORT_DIAG_SOBRECAPTURA,
    PORT_DIAG_PULSO_YA_BAJO,
    PORT_DIAG_ORDEN,
    PORT_DIAG_ECHO_ALTO,
    PORT_DIAG_LISTO,
    PORT_DIAG_ERROR_INIT
} port_us015_razon_t;
typedef struct {
    uint32_t flags;
    uint32_t inicio_us;
    uint32_t fin_us;
    uint32_t pulso_us;
    uint32_t echo_en_irq;
    port_us015_razon_t razon;
    bool inicializado;
    /* Acumulados desde el arranque, no se borran en cada intento. */
    uint32_t capturas_ok;
    uint32_t sin_eco;
    uint32_t desbordes_con_subida;
    uint32_t capturas_invalidas;
    uint32_t rechazos_echo_alto;
    uint32_t rearmes, fallos_rearme;
} port_us015_diag_t;
extern volatile port_us015_diag_t port_us015_diag;

bool port_us015_init(void);
/* Solo tarea, mutex tomado y IRQ protegidas. Reconstruye TIM1/TIM3 tras fallo;
 * no reinicia el MCU ni el modulo US-015 y conserva acumulados de diagnostico. */
bool port_us015_recuperar(void);
typedef struct {
    uint32_t echo, trig, echo_cfg, trig_cfg, remap;
} port_us015_pines_t;
/* Observacion de niveles, modos GPIO y remapeo; no configura ni conduce ECHO. */
port_us015_pines_t port_us015_leer_pines(void);
bool port_us015_echo_alto(void);
port_inicio_t port_us015_iniciar(void);
void port_us015_cancelar(void);
bool port_us015_hubo_subida(void);
void port_us015_irq(void);
/* Aviso interno port -> driver: copia datos minimos, no calcula distancia. */
void us015_fin_desde_isr(const port_eco_t *eco);
#endif
