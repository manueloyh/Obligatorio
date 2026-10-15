#ifndef TEST_BOTON_MAIN_H
#define TEST_BOTON_MAIN_H
#include <stdint.h>
typedef struct { uint32_t IDR; } GPIO_TypeDef;
typedef struct { uint32_t Pin, Mode, Pull, Speed; } GPIO_InitTypeDef;
typedef enum { GPIO_PIN_RESET, GPIO_PIN_SET } GPIO_PinState;
typedef enum { EXTI15_10_IRQn = 40 } IRQn_Type;
extern GPIO_TypeDef test_gpio_b;
extern uint32_t test_pending, test_clock_afio, test_clock_gpio;
#define GPIOB (&test_gpio_b)
#define BOTON_GPIO_Port GPIOB
#define BOTON_Pin (1U << 13)
#define GPIO_PULLUP 1U
#define GPIO_MODE_IT_RISING_FALLING 0x10310000U
#define __HAL_RCC_AFIO_CLK_ENABLE() (test_clock_afio++)
#define __HAL_RCC_GPIOB_CLK_ENABLE() (test_clock_gpio++)
#define __HAL_GPIO_EXTI_GET_IT(pin) (test_pending & (pin))
#define __HAL_GPIO_EXTI_CLEAR_IT(pin) (test_pending &= ~(pin))
void HAL_GPIO_Init(GPIO_TypeDef *port, GPIO_InitTypeDef *config);
GPIO_PinState HAL_GPIO_ReadPin(GPIO_TypeDef *port, uint16_t pin);
void HAL_NVIC_SetPriority(IRQn_Type irq, uint32_t priority, uint32_t sub);
void HAL_NVIC_EnableIRQ(IRQn_Type irq);
#endif
