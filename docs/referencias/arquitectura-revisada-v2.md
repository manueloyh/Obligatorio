REVISIÓN 2  /  01  /  17 OCT 2026

Plan revisado del obligatorio

STM32 Blue Pill + US-015 + FreeRTOS + UART con NodeMCU ESP8266



**Documento vigente de planificación.** Sustituye arquitectura-base.pdf del 13/10/2026. La revisión del plan no modifica el firmware. Las prioridades propuestas en esta versión aún deben implementarse y medirse.

Qué cambia y por qué

Tema | Decisión de esta revisión

--- | ---

Pines y capas | UART: IOC/CubeMX conserva sus definiciones generadas en main.h. LED y dispositivos discretos: se permiten macros privados en el port.c. No se impone la misma regla a todos los módulos.

Prioridades | Dar preferencia al camino de adquisición del sensor. Separar números de tareas FreeRTOS de números NVIC. No convertir la recomendación en subir todas las interrupciones a 0.

Estado real | Los drivers y ensayos conjuntos ya existen. Control/LED por rangos, lectura adicional por botón y protocolo final siguen pendientes.

Comunicación | La segunda placa de prueba es NodeMCU ESP8266, no Arduino Uno. El puente ya existe; la estabilidad UART sigue en diagnóstico.

Aporte docente y alcance

Nacho aclaró, según el mensaje aportado por el usuario: <i>“los de la UART es mejor dejarlos en main.h nomas que eso se encargue el IOC, pero para el LED o algunas cosas asi podes poner las definiciones nuevas en el port.c”</i>. Esto permite una política por módulo; no obliga a incluir main.h desde la aplicación ni a mover ahora los pines UART al port.

El usuario transmitió además la recomendación de revisar las prioridades y privilegiar al sensor. Los números concretos de esta revisión son una **propuesta de ingeniería del equipo**, no una cita ni una configuración aprobada por el docente.

Cómo leer el plan

**Actual** describe fuentes y evidencia disponibles. **Propuesto** describe una decisión pendiente de aplicar. **Validación** indica la prueba que permite aceptar o revisar esa decisión. La consigna fija requisitos; no prescribe estos nombres de tareas, tamaños de colas ni umbrales.

REVISIÓN 2  /  02  /  17 OCT 2026

Hardware y propiedad de los pines

Una fuente de configuración por recurso, con responsabilidades explícitas.



Recurso | Mapeo vigente | Quién lo configura

--- | --- | ---

UART STM32 | USART2: PA2 TX / PA3 RX; 9600/8N1 | IOC genera main.h y MSP. Port opera huart2 y la IRQ.

US-015 TRIG | PA6 / TIM3_CH1 | IOC prepara AF/timer; port completa el pulso de disparo.

US-015 ECHO | PA10 / TIM1_CH3 | IOC y port deben coincidir. Captura y diagnóstico en el port.

LED externo | PB12, activo alto | Macros privados en port_led.c; inicialización de plataforma coherente.

Pulsador | PB13 a GND, pull-up, ambos flancos | Port del botón: EXTI y configuración fina; antirrebote desde tarea.

Depuración | PA13 SWDIO / PA14 SWCLK | Mantener SWD y reservas actuales. No agregar NOJTAG como arreglo preventivo.

UART: el código ya sigue la aclaración

Core/Inc/main.h contiene UART_TX_Pin, UART_TX_GPIO_Port, UART_RX_Pin y UART_RX_GPIO_Port. HAL_UART_MspInit consume esos nombres generados. port_uart_driver.c usa STM32 HAL directamente y declara extern huart2; no vuelve a configurar los pines con macros propios. **No necesita incluir main.h si no consume sus macros.**

La aplicación llama a la API uart_driver. No distribuye huart2 ni usa HAL para operar la UART. main.h sigue siendo una dependencia aceptable del código generado y, si es necesario, de la adaptación de plataforma; no se convierte en una dependencia general de los drivers públicos.

LED, botón y sensor

Las definiciones privadas actuales del LED, botón y ECHO pueden mantenerse. Si cambia un pin, actualizar IOC y port y comprobar que coinciden. Duplicar la representación exige esa verificación; no significa que haya dos decisiones independientes de cableado.

Conexiones que no cambian con esta revisión

STM32 a 3,3 V, sensor a 5 V y GND común. ECHO pasa por slider y divisor: 10 kOhm hacia PA10 y 18 kOhm de PA10 a GND. LED: PB12, resistencia de 330 Ohm y LED a GND. NodeMCU: D5 RX recibe PA2 TX; D6 TX va a PA3 RX; GND común. USB del puente a 115200; enlace STM32 a 9600/8N1. Detectar el COM real de cada PC.

Pruebas de arquitectura

tests/ports/run.py prohíbe actualmente main.h en los cuatro ports. Ese resultado describe el código actual, pero ya no debe interpretarse como una prohibición docente universal. Si un futuro port UART requiere los macros generados, ajustar el test de UART y documentar el motivo; conservar el control de dependencias de App y la comparación de pines.

REVISIÓN 2  /  03  /  17 OCT 2026

Módulos, datos y esperas

La arquitectura final sigue separando aplicación, drivers y plataforma.



Capa | Responsabilidad y límites

--- | ---

Aplicación | Calendario, protocolo, rangos y eventos. Usa las APIs públicas de dispositivos y FreeRTOS; no opera GPIO/timers/UART mediante HAL.

Drivers | Contratos, validación, estado privado, mutex y esperas. Tipos opacos cuando corresponda. No necesitan una tarea interna por definición.

Ports / plataforma | HAL, handles y configuración concreta. Integra interrupciones. La propiedad de los pines se decide por módulo como en la página 2.

Core generado | Reloj, inicialización, MSP y arranque del kernel. Cambios manuales acotados a USER CODE y revisión después de regenerar.

Flujo final propuesto

**Periódica + Botón → adquisición común con mutex → cola de eventos → Control.**
Control → buzón de orden LED → tarea LED.
UART RX → bytes en cola → parser → comandos a Control.
Control y productores autorizados → tramas completas en cola TX → única tarea UART TX.

Control es dueño de la última medición válida, configuración, rango y error. El LED es dueño de sus flancos. Las colas copian datos, no punteros a buffers temporales. Un buzón LED de longitud 1 conserva la orden vigente; comandos y tramas conservan orden FIFO.

Qué existe y qué falta

Actual, comprobado en fuentes | Pendiente de integración

--- | ---

Modo APP_PRUEBA_TODO_UART: ensayos de LED, sensor, botón y comandos temporales. UART TX tiene tarea propia. | Tareas finales Periódica/Botón que usen la misma adquisición. El botón de ensayo solo cuenta.

Sensor con mutex privado, captura hardware y timeout; UART RX/TX con colas. | Control por rangos y tarea LED que reciba órdenes. No sustituir el patrón de ensayo sin esa etapa.

PING, ECO, ESTADO y CONFIG 0..100 temporales. | Definir con el equipo el protocolo de producto; CONFIG actual no modifica umbrales.

El bloqueo es parte del diseño

Esperar el eco, una cola o un semáforo debe liberar CPU. La adquisición mantiene el mutex mientras espera para impedir mediciones superpuestas; eso no impide que otras tareas ejecuten. No usar HAL_Delay después de iniciar el scheduler para temporizar tareas ni usar volatile como sustituto de comunicación sincronizada.

REVISIÓN 2  /  04  /  17 OCT 2026

Prioridades: favorecer la adquisición

Propuesta pendiente de implementación. Tareas y NVIC son dos escalas distintas.



En FreeRTOS, un número mayor da preferencia a una tarea lista. En NVIC Cortex-M, un número menor tiene mayor urgencia. Una función del driver no tiene prioridad propia: ejecuta con la prioridad de su tarea llamadora o, si es ISR, con la de su interrupción.

Paso inmediato: modo de ensayos actual

Tarea | Actual | Propuesta inicial | Criterio

--- | --- | --- | ---

prueba_us015 | 1 | 3 | Preferencia al despertar y cerrar la medición; sigue bloqueando entre lecturas.

uart_tx | 2 | 2 | Conservar servicio de transmisión asíncrona.

prueba_uart | 1 | 2 | Atender RX sin elevarlo sobre adquisición; procesar trabajo acotado.

prueba_led / prueba_boton | 1 / 1 | 1 / 1 | Mantener ensayos. El botón aún no adquiere.

idle / defaultTask | 0 / 0 | 0 / 0 | defaultTask se elimina. No aumentar para diagnosticar.

Al integrar la aplicación final

Propuesta: Periódica=3 y Botón que adquiere=3; Control=2, UART RX=2, UART TX=2 y LED=1. Ambas tareas que llaman a us015_leer comparten nivel alto y la misma API con mutex. Igual prioridad no significa ejecución simultánea ni elimina el antirrebote. Si RX satura, revisar buffers, tráfico y duración del trabajo antes de atribuirlo solo al número de prioridad.

Interrupciones: mantener el límite seguro

Interrupción | Actual | Propuesta a validar

--- | --- | ---

TIM1_CC / TIM1_UP del sensor | 5 / 5 | 5 / 5: máxima urgencia permitida a las IRQ que usan FromISR con el límite actual.

USART2 y EXTI15_10 | 5 y 5 | Evaluar 6 y 6 para dar precedencia al sensor. No aplicarlo hasta medir el margen de recepción UART.

SysTick / PendSV / tick HAL | 7 | Conservar configuración coherente con la adaptación NVIC actual.

La placa original se configuró con 3 bits NVIC y límite FromISR=5: niveles permitidos para estas IRQ, 5 a 7. **No poner sensor en 0 a 4 mientras sus ISR usen FreeRTOS.** Mantener configASSERT. Ese ancho describe la placa ensayada; verificarlo si cambia el hardware. El mutex aporta herencia de prioridad, pero no corrige sobrecarga ni se toma desde ISR. [F1-F3]

REVISIÓN 2  /  05  /  17 OCT 2026

Sensor: transacción y tiempos

La prioridad alta ayuda al servicio; los microsegundos los mide el hardware.



Secuencia que se conserva

Una llamada us015_leer toma el mutex, respeta recuperación, limpia avisos, arma captura y genera TRIG. Espera un resultado con presupuesto total, valida el pulso y cierra captura/timers en éxito o error. Libera el mutex y publica el resultado desde la aplicación. Un eco tardío no debe completar una lectura posterior.

El presupuesto público incluye mutex, recuperación y espera de eco. El ensayo actual usa 200 ms cada 3 s, con vTaskDelayUntil. Los timers trabajan con base de 1 microsegundo; el tick FreeRTOS de 1 ms no mide el ancho ECHO. TRIG actual usa TIM3 de un pulso; ECHO usa TIM1_CH3 secuencial, subida y luego bajada.

Qué significa privilegiar al sensor

Dar prioridad 3 a la tarea que adquiere hace que ejecute antes que las tareas 1 y 2 cuando queda lista. Mientras espera un eco, permanece bloqueada y deja correr UART/LED. La captura hardware guarda el instante; la ISR debe atender flags, cambiar polaridad cuando corresponde y entregar el aviso con poco trabajo. Ni la prioridad de tarea ni la de ISR garantizan por sí solas una captura estable.

La medición por botón debe usar el mismo camino y no reiniciar el calendario periódico: una pulsación en t=4 s agrega una lectura, pero no desplaza las activaciones previstas de t=6 y 9 s. Si coinciden, el mutex serializa el sensor. El orden de publicación de resultados debe impedir reemplazar una lectura nueva por otra más vieja.

Errores que debemos distinguir

Resultado | Interpretación del software

--- | ---

SIN_ECO | No se registró la subida en la ventana; no identifica por sí solo la causa física.

RANGO | Puede ser pulso completo fuera de límites o desborde tras una subida. Consultar port_us015_diag.

ECO_INCOMPLETO / CAPTURA | Timeout sin bajada o captura rechazada. Registrar flags y contadores antes de modificar el algoritmo.

ECHO_ALTO | La entrada ya estaba alta al intentar iniciar. No forzar otro disparo como arreglo automático.

Criterio de recuperación y salida

Ante error, conservar la última lectura válida y marcar su antigüedad/validez; no presentar cero como distancia medida. Los umbrales iniciales propuestos siguen siendo 200 y 600 mm, con 5 Hz, 2 Hz y 0,5 Hz. Son decisiones pendientes del equipo y validación, no valores impuestos por la letra.

REVISIÓN 2  /  06  /  17 OCT 2026

UART: diagnosticar antes de atribuir

Separar pérdida física, saturación de colas, parser y puente.



UART ya respondió PONG y ESTADO en la PC anterior, con ERR PERDIDA_RX y algún ERR COMANDO. En una captura actual app_uart_prueba mostraba errores_linea=15015, fallos_envio=11460 y comandos_ok=0. Son acumulados de ese ensayo; faltan uart_diag y las condiciones del montaje para identificar la causa. No son prueba de un fallo de prioridad.

Recorrido y presupuestos actuales

RX por interrupción de un byte → cola de 64 bytes con secuencia → tarea parser. TX copia tramas de hasta 96 bytes a cola de 4 → tarea única → HAL_UART_Transmit_IT y semáforo de fin, con 250 ms. A 9600/8N1, 96 bytes tardan aproximadamente 100 ms; una prioridad mayor no aumenta la capacidad del cable.

Ensayo mínimo repetible

1. Ambas placas correctamente alimentadas, GND común y STM32 Running. Monitor del NodeMCU a 115200 y Nueva línea; UART STM32 a 9600/8N1.
2. Enviar una línea por vez: PING, ECO hola y ESTADO. Esperar respuesta. Registrar también banners o pérdidas del puente.
3. Dejar correr sin pausas y luego pausar una sola vez. Registrar una foto completa de contadores. Repetir tras otro intervalo y comparar incrementos.
4. Repetir con sensor, botón y LED activos; recién después probar ráfagas y entradas inválidas.

Indicador | Qué aporta

--- | ---

descartados_rx / errores_rx | Distinguir cola RX llena de errores reportados por UART. Registrar ambos, no inferir uno a partir de ERR PERDIDA_RX.

fallos_rearme_rx / bytes_rx | Comprobar recuperación y recepción efectiva.

cola_llena / fallos_tx / enviadas | Distinguir presión sobre la cola TX de fallo de transmisión.

errores_linea / comandos_ok | Estado del parser y resincronización; no reemplazan a los contadores del driver.

[ESP] ERROR: perdida en RX | Pérdida en el puente SoftwareSerial. No atribuirla automáticamente al driver STM32.

Protocolo final y alcance del puente

Definir mensajes distinguibles de medición, estado y configuración; validar longitud, valores, terminador y recuperación. Los comandos temporales se conservan hasta acordar reemplazo. El puente ESP8266 reenvía bytes y no interpreta órdenes; falta cerrar con el equipo/docente cómo se demuestra el rol de la segunda placa exigida por la consigna.

REVISIÓN 2  /  07  /  17 OCT 2026

Plan de aplicación y aceptación

Cambios pequeños, evidencia por etapa y contexto sincronizado.



Etapa | Cambio | Aceptación antes de avanzar

--- | --- | ---

1. Línea base | Guardar fuentes, configuración y contadores actuales. No regenerar. | Build Debug; arrancar OpenOCD, verificar imagen/símbolos y dejar correr sin pausas.

2. Tareas | Aplicar la tabla de tareas de página 4 mediante constantes con nombres. | Sensor mantiene período, LED/botón responden y UART no empeora bajo carga comparable.

3. IRQ | Solo si hace falta, evaluar USART2/EXTI en 6 frente a sensor en 5. | Medir pérdidas/errores y latencia; comparar una variable a la vez. Sin assert ni fallo RTOS.

4. Aplicación | Botón que adquiere, Control, buzón LED y protocolo final. | Tres rangos y límites; una lectura por pulsación; sin superposición ni pérdida de calendario.

5. Cierre | Errores, recuperación, memoria y defensa. | Registrar timeout, cola llena y recuperación; márgenes de heap/pilas; prueba prolongada.

Verificación de esta revisión documental

Se revisaron el plan anterior, la consigna, fuentes de App/ports, main.h, MSP, FreeRTOSConfig y pruebas de arquitectura. El plan registra el aporte docente recibido por el usuario. **No se cambió firmware, prioridades, pinout ni se programó la placa.** La evidencia física citada corresponde a lo informado por el usuario; propuestas y pruebas pendientes están identificadas.

Qué revisar si luego se implementa

Actualizar App y, si corresponde, los valores NVIC coherentes en IOC/Core/ports; adaptar tests que fijan números o prohíben headers de forma absoluta. Ejecutar regresiones de sensor, UART, botón y capas; compilar Debug y todos los modos afectados. En placa registrar app_rtos_error, port_us015_diag, uart_diag, app_uart_prueba y márgenes de pila/heap. No afirmar validación concurrente a partir de tests con dobles.

Versionado y documentos sustituidos

arquitectura-base.pdf queda marcado DEPRECATED y remite a arquitectura-revisada-v2.pdf. Su contenido histórico no debe usarse como pinout o configuración vigente. Se conserva una copia original en historico/. Leer también CONTINUAR.md. Commit/push tras cerrar la revisión y pull antes de continuar en la otra PC; rutas GDB y perfiles locales no se sincronizan.

Fuentes y trazabilidad

Fuentes del proyecto: consigna.docx, AGENTS.md, CONTINUAR.md, README.md, app.c, uart_driver.c, port_us015.c, port_uart_driver.c, FreeRTOSConfig.h, main.h, MSP y docs/pruebas. Comentarios de Nacho/profesor: aportados por el usuario el 17/10/2026. Entrega indicada en la letra: 20/10/2026 a las 21:00; defensa: 21/10. Confirmar con el curso cualquier cambio.

<link href="https://www.freertos.org/Documentation/02-Kernel/02-Kernel-features/01-Tasks-and-co-routines/03-Task-priorities" color="#087F8C">[F1] FreeRTOS - prioridades de tareas</link>

<link href="https://www.freertos.org/Documentation/02-Kernel/03-Supported-devices/04-Demos/ARM-Cortex/RTOS-Cortex-M3-M4" color="#087F8C">[F2] FreeRTOS - Cortex-M e interrupciones</link>

<link href="https://freertos.org/Real-time-embedded-RTOS-mutexes.html" color="#087F8C">[F3] FreeRTOS - mutex y herencia de prioridad</link>

Uso de IA: Codex apoyó revisión del contexto, contraste de fuentes, redacción y generación del PDF. El equipo debe revisar decisiones, implementar por etapas y medir el comportamiento.