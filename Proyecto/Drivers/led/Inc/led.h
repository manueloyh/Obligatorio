#ifndef LED_H
#define LED_H

/* API basada en la practica 4. No expone GPIO ni tipos de HAL. */
typedef enum {
    LED_OK = 0,
    LED_ERR_PARAM,
    LED_ERR_STATE
} led_status_t;

typedef struct led led_t;

led_t *led_instancia(void);
/* Llamar una vez, luego de configurar el GPIO. Deja el LED apagado. */
led_status_t led_init(led_t *dev);
led_status_t led_prender(led_t *dev);
led_status_t led_apagar(led_t *dev);
led_status_t led_toggle(led_t *dev);

#endif
