# Ports sin dependencia de main.h

**Aclaración docente del 17/10/2026:** este documento conserva la refactorización y prueba histórica. La regla actual admite que IOC/main.h administre pines UART; LED y otros dispositivos pueden tener macros privados en port.c. El port UART actual no necesita incluir main.h porque MSP ya usa sus macros. La prohibición universal del test actual no es una exigencia docente; revisar su alcance si una adaptación UART necesita macros generados. Ver ../referencias/arquitectura-revisada-v2.pdf. No se cambió código en esta revisión.

**Actualización 15/10/2026:** el usuario confirmó funcionamiento en placa tras
corregir el perfil OpenOCD. RX UART desde Arduino Uno/monitor serial queda
pendiente para el16/10. Ver [cierre de etapa](11-cierre-15-oct.md). Las menciones
de verificación física pendiente más abajo describen el estado al escribir
la revisión; no equivalen a validar el enlace serial externo.


Referencia leída: Clase_6.pptx enviada por el usuario. Diapositivas 31–36:
port.c conoce plataforma, MCU, bus, pines, handles y HAL. El ejemplo de la
diapositiva 36 incluye stm32f1xx_hal.h y declara extern I2C_HandleTypeDef hi2c1.
El usuario pidió que sus definiciones queden en los ports sin incluir main.h.

## Cambio

- Los cuatro port_*.c incluyen stm32f1xx_hal.h directamente.
- port_led.c define PORT_LED_GPIO=GPIOB y PORT_LED_PIN=GPIO_PIN_12.
- port_boton.c define PORT_BOTON_GPIO=GPIOB y PORT_BOTON_PIN=GPIO_PIN_13.
- port_us015.c define PORT_US015_ECHO_GPIO=GPIOA y
  PORT_US015_ECHO_PIN=GPIO_PIN_10. Mantiene la selección TIM1/CH3 y TIM3/CH1.
- port_uart_driver.c conoce USART2 y huart2 dentro de la adaptación STM32.
  Ya no obtiene tipos o definiciones a través de main.h.
- Ninguna definición HAL nueva se agregó a las interfaces públicas ni a los
  núcleos led.c, boton.c, us015.c y uart_driver.c. No cambiaron sus APIs.

Ejemplo del port del botón:

```c
#include "port_boton.h"
#include "stm32f1xx_hal.h"

#define PORT_BOTON_GPIO GPIOB
#define PORT_BOTON_PIN  GPIO_PIN_13
```

Los macros generados de Core/Inc/main.h permanecen para el código generado de
arranque. Los ports ya no los consumen. No se introdujo un header intermedio
que vuelva a incluir main.h, porque eso conservaría la dependencia indirecta.

El boot generado por CubeMX sigue inicializando periféricos y configurando
GPIO/AF. Los handles htim1, htim3 y huart2 siguen siendo recursos de esa
infraestructura, declarados extern únicamente dentro de sus ports, como en
el ejemplo de la clase. Este cambio elimina la dependencia del encabezado de
aplicación; no pretende permitir usar un port sin preparar el MCU y sus
periféricos. La inicialización de TIM3/PA6 y USART2/PA2/PA3 sigue en CubeMX.

## Regeneración y cambio de pin

El pin debe corresponder tanto al .ioc como al port que lo usa. Al modificar
el cableado, actualizar CubeMX y las definiciones privadas del port. Ejecutar
python tests/ports/run.py: compara LED, botón y ECHO con el .ioc y falla si
divergen. Las elecciones de reloj, NVIC y temporizadores también son detalles
de plataforma; no deben filtrarse a las interfaces públicas de los drivers.

La clase también presenta OSAL como límite con el RTOS. Esta modificación
atiende el pedido sobre hardware/encabezados; los núcleos siguen usando
FreeRTOS directamente. No afirmar portabilidad completa entre RTOS ni que
se implementó toda la arquitectura de la presentación.

## Verificación

- Cuatro ports compilados aisladamente con Werror, main.h prohibido y sin App.
- Dependencias transitivas comprobadas con GCC; sin main.h ni Proyecto/App.
- Mapeo privado LED PB12, botón PB13 y ECHO PA10 coincide con el .ioc.
- Ports reales con dependencias simuladas: botón 15, sensor 57, UART 45 checks
  pasaron. Los bancos ya no incluyen main.h; el doble de botón se llama
  stm32f1xx_hal.h y no exporta macros BOTON propios de la aplicación.

No se modificaron las operaciones GPIO, los tiempos, las prioridades ni las
tareas. No se cargó, reinició, pausó ni reanudó la placa. La verificación en
hardware de este build queda pendiente del usuario.

Build Debug tras la refactorización: 0 errores y 0 warnings; text=38872,
data=192, bss=15776 bytes, iguales al build anterior. Pasaron los 117 checks
de los ports existentes. La comprobación de capas también pasó desde su
ruta definitiva tests/ports/run.py. Sin validación nueva en placa.
