#include "led.h"
#include "port_led.h"
#include <stddef.h>

typedef enum { LED_ST_UNINIT = 0, LED_ST_IDLE } led_state_t;
struct led { led_state_t state; };
static struct led s_led;

static led_status_t validar(led_t *dev)
{
    if (dev == NULL) return LED_ERR_PARAM;
    if (dev->state != LED_ST_IDLE) return LED_ERR_STATE;
    return LED_OK;
}

led_t *led_instancia(void) { return &s_led; }

led_status_t led_init(led_t *dev)
{
    if (dev == NULL) return LED_ERR_PARAM;
    if (dev->state != LED_ST_UNINIT) return LED_ERR_STATE;
    port_led_write(false);
    dev->state = LED_ST_IDLE;
    return LED_OK;
}

led_status_t led_prender(led_t *dev)
{
    led_status_t status = validar(dev);
    if (status != LED_OK) return status;
    port_led_write(true);
    return LED_OK;
}

led_status_t led_apagar(led_t *dev)
{
    led_status_t status = validar(dev);
    if (status != LED_OK) return status;
    port_led_write(false);
    return LED_OK;
}

led_status_t led_toggle(led_t *dev)
{
    led_status_t status = validar(dev);
    if (status != LED_OK) return status;
    port_led_toggle();
    return LED_OK;
}
