# Prueba 1 del driver de LED

## Objetivo y estructura de las pruebas

Comprobar una etapa antes de integrar la siguiente. Para cada módulo: contrato de su API, comprobación física del port y comportamiento de su tarea. Registrar qué se ejecutó realmente y qué queda por verificar. No depender de UART para comprobar el LED.

Este ensayo se selecciona con APP_PRUEBA_LED en app_pruebas_config.h; actualmente esta seleccionado APP_PRUEBA_SENSOR. app_init() crea solo las tareas del ensayo elegido. No es todavía la aplicación completa del sensor. El driver está basado en la práctica 4 y conserva la separación API -> lógica -> port -> HAL. Se adaptó PC13 activo en bajo a PB12 activo en alto. La aplicación no llama a HAL para operar el LED.

Archivos del driver: Proyecto/Drivers/led/Inc/led.h y port_led.h; Src/led.c y port_led.c. Prueba: Proyecto/App/Src/app_prueba_led.c. Arranque: Proyecto/App/Src/app.c. El .cproject incorpora Proyecto y Middlewares e incluye los headers para Debug y Release.

## Prueba del contrato de la API

Al arrancar se comprueban nueve resultados: init(NULL), prender(NULL), apagar(NULL) y toggle(NULL) devuelven LED_ERR_PARAM; prender, apagar y toggle antes de init devuelven LED_ERR_STATE; primera init devuelve LED_OK y deja apagado; segunda init devuelve LED_ERR_STATE.

Son comprobaciones de la interfaz pública. Se ejecutan en el micro, antes del scheduler; todavía requieren cargar y ejecutar el firmware para obtener un resultado. Los errores esperados son parte del ensayo. Luego la tarea prueba las operaciones válidas. Si una falla, aumenta el contador de fallos y se suspende la prueba.

## Prueba física y de tarea

FreeRTOS usa la interfaz CMSIS_V1 para el arranque generado, con una tarea propia creada mediante la API nativa, como en la práctica 3. Tick a 1000 Hz, heap de 8192 bytes y pila de prueba de 256 palabras. defaultTask se elimina a sí misma. SysTick queda para FreeRTOS; TIM4 mantiene el tick de HAL, sin usar los timers TIM1/TIM3 reservados al sensor.

La secuencia se repite aproximadamente cada nueve segundos:

| Fase | Comportamiento esperado |
| --- | --- |
| ENCENDIDO | LED encendido durante 2 segundos |
| APAGADO | LED apagado durante 2 segundos |
| ALTERNANDO | Seis cambios de estado separados por 500 ms, tres ciclos de 1 Hz |
| PAUSA | LED apagado durante 2 segundos; aumenta ciclos |

La tarea espera con vTaskDelay() o vTaskDelayUntil(): no hay HAL_Delay ni espera activa en la prueba. vTaskDelayUntil conserva el calendario del tramo de alternancias. Los períodos son de comprobación, no las frecuencias finales por distancia.

## Cómo ejecutar en CubeIDE

1. Detener una sesión previa de depuración. Refrescar el proyecto y cerrarlo/reabrirlo en Project Explorer para releer .cproject si el IDE conserva la configuración anterior. Cerrar/reabrir el .ioc si estaba abierto. No es necesario regenerar ahora: los fuentes y FreeRTOS ya están preparados.
2. Build Project. Deben compilar Proyecto/App/Src/app.c, app_prueba_led.c, led.c, port_led.c y Middlewares/Third_Party/FreeRTOS. Un build que no incluya esas carpetas usa la configuración anterior.
3. Arrancar OpenOCD con la configuración ya probada. Si sigue ejecutándose, usar esa sesión y evitar otro servidor sobre el ST-Link.
4. Debug con Obligatorio.elf, Load image y Load symbols activados. Continuar con F8 para observar la secuencia completa. No dejar un breakpoint en el bucle durante la observación de tiempos.
5. Live Expressions, si funciona con la configuración GDB, o Suspend + Expressions para inspección detenida: app_led_prueba.comprobaciones_ok (9), app_led_prueba.fallos (0), ciclos (creciente), alternancias (6 por ciclo), fase y pila_libre_min_palabras (mayor que cero).
6. Con el micro detenido, GPIOB->ODR & 0x1000 debe valer 0x1000 en ENCENDIDO y 0 en APAGADO/PAUSA. Confirmar también el LED físico: un bit correcto no prueba orientación ni cableado.

Para observar que la tarea espera, agregar app_led_task_handle a Expressions. Se puede consultar eTaskGetState(app_led_task_handle) desde la consola GDB con la sesión detenida, pero eso ejecuta código en el dispositivo; los campos internos del TCB o la vista RTOS permiten inspección sin llamar funciones. En sus esperas la tarea está Blocked y la idle puede ejecutar. La inspección paso a paso altera los tiempos del ensayo.

## Si no coincide

- Sin luz, comprobar PB12 -> 330 Ohm -> ánodo y cátodo a GND. Confirmar que se cargó el ejecutable nuevo y que el programa está Running.
- LED fijo o ciclos sin avanzar: revisar ubicación actual, fallos, fase y hooks de FreeRTOS antes de cambiar cableado.
- Fallo de creación o desborde de pila queda marcado con fase ERROR y fallos; los hooks detienen la ejecución para diagnosticarla y registran app_rtos_error, independiente del ensayo seleccionado.
- Si falla SWD, revisar el mensaje de OpenOCD; esta prueba no introduce NOJTAG ni modifica los pines de programación.

## Evidencia actual

Compilación Debug mediante STM32CubeIDE 1.19.0: 0 errores y 0 warnings. Tamaños iniciales del ejecutable: text 18340 bytes, data 16 bytes, bss 11032 bytes; el heap del kernel está incluido en bss. La compilación también se verificó en la carpeta real del proyecto, incluyendo el arranque y los handlers de SysTick/TIM4 en el ejecutable. El intento del agente de abrir el ST-Link con OpenOCD terminó en open failed antes de cargar firmware. Posteriormente, el usuario compiló, cargó el firmware y confirmó que la placa realiza la secuencia prevista. Informó brillo tenue. Esta observación pertenece al usuario; el agente no cargó el firmware ni comprobó visualmente el montaje. Los contadores de diagnóstico y el margen de pila todavía no se inspeccionaron.

Luego: conservar el resultado físico registrado y pasar al driver US-015 cuando el usuario lo solicite. La tarea de prueba será reemplazada por la lógica final del LED cuando haya Control y q_led; el driver se conserva.

## Ajuste del NVIC de la placa usada (14/10/2026)

La primera ejecucion quedo detenida en xPortStartScheduler, en la comprobacion
`configASSERT((portMAX_PRIGROUP_BITS - ulMaxPRIGROUPValue) == configPRIO_BITS)`.
El usuario midio `ulMaxPRIGROUPValue = 4` y el byte en `0xE000E400 = 0xE0`
mientras FreeRTOS mantenia escrito 0xFF para detectar los bits implementados.
Esto indica 3 bits de prioridad; la configuracion generada para STM32F103 esperaba 4.
Esta lectura no identifica por si sola el fabricante/modelo real del silicio.

Se agrega `OBLIGATORIO_NVIC_PRIO_BITS=3U` en el compilador C de Debug y Release.
El header CMSIS stm32f103xb.h tiene una adaptacion local que toma ese valor antes
de incluir core_cm3.h; sin la definicion conserva el valor original de ST (4).
FreeRTOSConfig.h incluye ese mismo header en USER CODE Includes. Asi HAL/CMSIS
y FreeRTOS codifican igual las prioridades. Kernel, PendSV y tick HAL usan nivel 7
(byte 0xE0); el limite de APIs FromISR permanece en nivel 5 (byte 0xA0).
NVIC_PRIORITYGROUP_4 conserva todos los bits disponibles como preemption.
Las IRQ que usen FreeRTOS deben tener prioridad logica 5, 6 o 7. Se conserva
configASSERT y el codigo del port del kernel sin cambios.

CubeMX puede reemplazar el header CMSIS al copiar la biblioteca: tras regenerar,
revisar esta adaptacion y la definicion del compilador. El .ioc conserva las
prioridades 7. Otra placa debe medirse: una con 4 bits requiere seleccion 4,
prioridad minima/tick 15 y el ajuste correspondiente del .ioc. No copiar esta
configuracion a otra placa sin verificar su NVIC.

La correccion requiere volver a cargar Debug/Obligatorio.elf y reiniciar desde
Reset_Handler antes de continuar. El usuario confirmó la secuencia visual después de compilar y cargar la corrección.
Los valores de los contadores siguen pendientes de inspección.

Verificacion de la correccion: build Debug real de CubeIDE con 0 errores y 0 warnings; text 18388, data 16, bss 11032 bytes. Se comprobo la definicion de 3 bits en las ordenes de compilacion de HAL y del port GCC ARM_CM3, y en el ejecutable las dos comprobaciones de prioridad comparan contra 3. El usuario confirmó después la carga y el patrón visual correctos.

## Por qué fue necesario el ajuste de prioridades

NVIC es el controlador de interrupciones del procesador. Estos niveles son
prioridades de interrupción de hardware; son distintos de las prioridades de
tareas usadas en xTaskCreate. El proyecto generado para STM32F103 suponía 4 bits,
es decir, 16 niveles. La lectura en esta placa devolvió 0xE0 después de escribir
0xFF: únicamente los tres bits superiores conservaron un 1, por lo que dispone
de 8 niveles. En esa comprobación ulMaxPRIGROUPValue era 4 y 7 - 4 daba 3,
distinto del configPRIO_BITS configurado como 4.

FreeRTOS se detuvo en configASSERT antes de empezar a ejecutar la tarea del LED.
La compilación podía terminar correctamente porque esta diferencia solo se
detecta al leer el hardware durante el arranque. La parada protege contra una
configuración incorrecta de prioridades y de BASEPRI, que el kernel utiliza
para enmascarar ciertas interrupciones durante sus secciones críticas.

Cambiar solo la comprobación o desactivarla no corrige la codificación: CMSIS/HAL
y FreeRTOS deben usar el mismo ancho. Por eso se seleccionaron 3 bits para ambos,
prioridad mínima 7 y límite FromISR 5. Con 3 bits, los valores de registro son
7 << 5 = 0xE0 y 5 << 5 = 0xA0. El port de FreeRTOS y sus comprobaciones se
conservaron. La medición describe esta placa y no demuestra por sí sola su
fabricante o modelo; el valor normal del header ST permanece en 4 si no se
define la adaptación del proyecto.

## Qué se ejecuta ahora y cómo retirar el ensayo

1. El arranque del micro inicializa memoria y llega a main(). main() configura
   HAL, reloj y periféricos; luego llama a app_init() antes del scheduler.
2. app_init() llama a app_prueba_led_init(): nueve comprobaciones de contrato,
   incluida la inicialización del driver. Crea con xTaskCreate la tarea
   app_prueba_led_task, con pila de 256 palabras y prioridad idle + 1.
3. osKernelStart() arranca FreeRTOS. defaultTask se elimina a sí misma. La tarea
   de prueba ejecuta la secuencia en bucle y espera con vTaskDelay y
   vTaskDelayUntil; no ocupa el procesador mientras espera. SysTick mantiene el
   tick del kernel y TIM4 mantiene el tick HAL.
4. Cada operación recorre tarea -> API led -> port_led -> HAL -> GPIO PB12.
   app_led_prueba conserva diagnóstico para el debugger, no controla el LED.

Cuando se integre Control y q_led, app_init() inicializará el driver y creará la
tarea LED definitiva en lugar de llamar al inicio del ensayo y crear su tarea.
El driver led.c/led.h y port_led.c se conservan. Los hooks de error de FreeRTOS
que hoy escriben app_led_prueba también pasarán al diagnóstico general de la
aplicación para eliminar su dependencia del ensayo. Recomendación para esa etapa:
guardar el ensayo como una variante de prueba seleccionable y excluirlo de la
compilación final, para no dejar código de prueba mezclado con la aplicación.
La etapa del sensor incorporó selección entre APP_PRUEBA_LED y APP_PRUEBA_SENSOR. La aplicación definitiva todavía no está implementada. No se modificó código ejecutable al documentar y publicar este resultado.
