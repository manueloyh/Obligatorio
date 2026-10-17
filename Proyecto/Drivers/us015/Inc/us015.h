#ifndef US015_H
#define US015_H
#include <stdint.h>

typedef enum {
    US015_OK = 0,
    US015_ERR_PARAM,
    US015_ERR_STATE,
    US015_ERR_OCUPADO,
    US015_ERR_SIN_ECO,
    US015_ERR_ECO_INCOMPLETO,
    US015_ERR_ECHO_ALTO,
    US015_ERR_RANGO,
    US015_ERR_CAPTURA
} us015_status_t;

typedef struct us015 us015_t;
typedef struct {
    uint32_t distancia_mm;
    uint32_t pulso_us;
    uint32_t numero;
    uint32_t tick;  /* Tick de FreeRTOS al terminar; 1 ms en este proyecto. */
} us015_medicion_t;

/* Foto de diagnostico de plataforma, sin tipos HAL. motivo apunta a texto
 * inmutable del driver; es seguro copiarlo en la cola del ensayo. */
typedef struct {
    const char *motivo;
    uint32_t inicio_us, fin_us, pulso_us, flags;
    uint32_t echo_en_irq, echo_ahora;
    uint32_t capturas_ok, desbordes_con_subida, sin_eco, rechazos_echo_alto;
    uint32_t duracion_ms, rearmes, fallos_rearme;
    uint32_t trig_ahora, echo_config, trig_config, remap;
} us015_diagnostico_t;
/* Solo tarea: foto atomica bajo mutex, sin esperar si otra lectura lo posee.
 * No inicia, cancela ni modifica mediciones. Salida intacta ante error.
 * En el ensayo se llama tras leer; no asocia la foto a una lectura concurrente. */
us015_status_t us015_obtener_diagnostico(us015_t *dev, us015_diagnostico_t *out);

us015_t *us015_instancia(void);
/* Una vez, antes del scheduler, despues de inicializar GPIO/TIM1/TIM3. */
us015_status_t us015_init(us015_t *dev);
/* Solo desde tarea. Presupuesto total de 1..1000 ms, incluyendo mutex y
 * recuperacion. Solo modifica *resultado si devuelve US015_OK.
 * SIN_ECO indica ausencia de informacion: no identifica su causa fisica. */
us015_status_t us015_leer(us015_t *dev, us015_medicion_t *resultado,
                          uint32_t timeout_ms);
#endif
