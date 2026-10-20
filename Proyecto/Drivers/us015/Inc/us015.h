#ifndef US015_H
#define US015_H
#include <stdint.h>

/* Codigos publicos usados en ERR,SENSOR y STATUS. SIN_ECO: sin subida;
 * ECO_INCOMPLETO: timeout software con subida; RANGO: wrap con subida o
 * distancia fuera de limites; CAPTURA: informacion inconsistente del port. */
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

/* Tipo opaco: mutex, cola y contadores internos no se manipulan desde App.
 * El nombre historico se conserva aunque hoy se conecte HC-SR04. */
typedef struct us015 us015_t;
typedef struct {
    uint32_t distancia_mm;
    uint32_t pulso_us;
    uint32_t numero;
    uint32_t tick;  /* Tick de FreeRTOS al terminar; 1 ms en este proyecto. */
} us015_medicion_t;

/* Objeto unico estatico; numero de medicion cuenta TRIG reales del driver,
 * no el ID de intento asignado por la adquisicion de App. */
us015_t *us015_instancia(void);
/* Una vez, antes del scheduler, despues de inicializar GPIO/TIM1/TIM3. */
us015_status_t us015_init(us015_t *dev);
/* Solo desde tarea. Presupuesto total de 1..1000 ms, incluyendo mutex y
 * recuperacion. Solo modifica *resultado si devuelve US015_OK.
 * SIN_ECO indica ausencia de informacion: no identifica su causa fisica. */
us015_status_t us015_leer(us015_t *dev, us015_medicion_t *resultado,
                          uint32_t timeout_ms);
#endif
