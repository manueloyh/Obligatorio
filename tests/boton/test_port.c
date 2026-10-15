#include "port_boton.h"
#include "stm32f1xx_hal.h"
volatile uint32_t test_checks, test_failed_line;
#define CHECK(x) do { test_checks++; if (!(x) && !test_failed_line) test_failed_line=__LINE__; } while (0)
GPIO_TypeDef test_gpio_b;
uint32_t test_pending, test_clock_afio, test_clock_gpio;
static uint32_t notices, enabled;
void HAL_GPIO_Init(GPIO_TypeDef *port, GPIO_InitTypeDef *config) {
    CHECK(port==GPIOB && config->Pin==GPIO_PIN_13);
    CHECK(config->Mode==GPIO_MODE_IT_RISING_FALLING && config->Pull==GPIO_PULLUP);
}
GPIO_PinState HAL_GPIO_ReadPin(GPIO_TypeDef *port, uint16_t pin) {
    CHECK(port==GPIOB && pin==GPIO_PIN_13);
    return (port->IDR & pin) ? GPIO_PIN_SET : GPIO_PIN_RESET;
}
void HAL_NVIC_SetPriority(IRQn_Type irq, uint32_t priority, uint32_t sub) {
    CHECK(irq==EXTI15_10_IRQn && priority==5U && sub==0U);
}
void HAL_NVIC_EnableIRQ(IRQn_Type irq) { CHECK(irq==EXTI15_10_IRQn); enabled++; }
void boton_cambio_desde_isr(void) { notices++; }
int test_main(void) {
    test_pending=GPIO_PIN_13|(1U<<12);
    CHECK(port_boton_init());
    CHECK(test_clock_afio==1 && test_clock_gpio==1 && enabled==1);
    CHECK(test_pending==(1U<<12));
    test_gpio_b.IDR=GPIO_PIN_13;
    CHECK(!port_boton_pulsado());
    test_gpio_b.IDR=0;
    CHECK(port_boton_pulsado());
    port_boton_irq(); CHECK(notices==0 && test_pending==(1U<<12));
    test_pending|=GPIO_PIN_13;
    port_boton_irq(); CHECK(notices==1 && test_pending==(1U<<12));
    port_boton_irq(); CHECK(notices==1);
    test_pending=0;
    port_boton_irq(); CHECK(notices==1);
    return test_failed_line!=0;
}
