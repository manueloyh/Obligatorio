# Arquitectura acordada — Obligatorio 1 de Sistemas Embebidos

**Proyecto:** STM32F103C8T6 (Blue Pill) · US-015 · FreeRTOS · UART con segunda placa\
**Fecha de consolidación:** 19/10/2026\
**Naturaleza:** especificación de integración y transferencia de contexto a Codex; **no** certifica que la aplicación final esté implementada.\
**Fuentes de referencia:** `docs/referencias/consigna.docx`, `AGENTS.md`, `CONTINUAR.md`, `SINCRONIZAR.md`, código de `Proyecto/`, `docs/pruebas/15-sensor-simple.md`, `docs/pruebas/11-cierre-15-oct.md` y las decisiones posteriores del equipo.

> **Cómo utilizar este documento:** leerlo después del bloque «Estado vigente» de `CONTINUAR.md` y de `SINCRONIZAR.md`. Para el **diseño de la aplicación final**, las decisiones aquí identificadas como **ACORDADO** prevalecen sobre propuestas de arquitectura más antiguas. Para el **estado del código, pruebas y hardware**, prevalecen el repositorio y la evidencia más reciente. Si hay incompatibilidades, **informarlas antes de modificar código**. No implementar automáticamente por el simple hecho de leer este documento.

## 1. Objetivo y alcance

Construir el firmware definitivo del obligatorio **sobre los drivers ya desarrollados**, no reescribir desde cero el proyecto. La consigna exige:

- Una medición del sensor cada **3 segundos** desde una tarea periódica que se bloquea entre adquisiciones.
- Una adquisición adicional al presionar el botón, detectado mediante **interrupción**; la ISR no realiza la medición.
- **Mutex** para serializar accesos al US-015 desde tareas distintas.
- LED con **al menos tres rangos de distancia** y diferentes frecuencias, sin espera activa.
- Comunicación bidireccional **UART** con una segunda placa: enviar mediciones; recibir al menos consulta de estado y configuración.
- RX por **cola**, interpretación fuera de ISR; TX de múltiples productores por **cola** y un único contexto transmisor.
- Manejo explícito de **timeout/ausencia de información**, encapsulamiento, drivers públicos y `ports` de hardware.

Las **seis tareas** descritas a continuación son una decisión del equipo, **no un número impuesto por la consigna**. Los nombres exactos de archivos, comandos, estructuras y umbrales son de integración y pueden ajustarse conservando las invariantes.

## 2. Estado comprobado del repositorio (NO confundir con la aplicación final)

Revisión de `Obligatorio-main(2).zip` y documentación incluida; debe volver a compararse con la rama local antes de editar.

| Componente | Situación observada |
|---|---|
| Plataforma | STM32CubeIDE 1.19.0; STM32CubeF1 v1.8.7; HSI 8 MHz; FreeRTOS CMSIS_V1; tick 1 ms. |
| Memoria configurada | Linker: 64 KiB Flash, 20 KiB RAM; `configTOTAL_HEAP_SIZE = 12288`; `configMAX_PRIORITIES = 7`. No inferir memoria utilizable extra por un reporte del programador. |
| LED | Driver y port presentes; LED externo PB12 activo alto; `led_init`, `led_prender`, `led_apagar`, `led_toggle`. |
| Botón | Driver y port presentes; PB13/EXTI; API bloqueante `boton_esperar_pulsacion`; antirrebote estable de 30 ms, sin autorrepetición. |
| US-015 | Driver y port presentes; lectura bloqueante `us015_leer`, mutex propio, cola privada de captura y errores; implementación simplificada ya probada en placa según registro del 18/10. |
| UART | USART2 9600/8N1; RX con cola de bytes y detección de discontinuidad; TX con cola de tramas copiadas e interrupción. **Actualmente `uart_init()` crea internamente la tarea transmisora:** hay que refactorizarlo. |
| Aplicación | `Proyecto/App/Src/app.c` crea **tareas de prueba**; `APP_PRUEBA_ACTIVA` por defecto es `APP_PRUEBA_TODO_UART`. No existe todavía el flujo final Control → LED por rangos ni la lectura adicional integrada del botón. |
| Herramientas | El usuario confirmó compilación y depuración funcional con OpenOCD externo, ST-Link V2 y `127.0.0.1:3333`. Esto valida el entorno, no la aplicación definitiva. |
| Segunda placa | El repositorio documenta puente con **NodeMCU ESP8266**; el ensayo UART ha presentado pérdidas/errores. No declararlo validado de extremo a extremo sin una nueva prueba. |

**Importante:** `AGENTS.md`, documentos históricos y la arquitectura revisada de 17/10 proponen otra distribución de prioridades. Esas prioridades no estaban implementadas; la tabla de la sección 4 registra lo acordado **posteriormente** para nuestra aplicación. Los límites NVIC de FreeRTOS se mantienen por separado.

## 3. Capas, propiedad y comunicaciones

```text
                           APLICACIÓN (Proyecto/App)
   Tarea Periódica ──┐
                     ├── us015_leer() ──────────────┐
   Tarea Botón ──────┘                              │
        │                           eventos tipados │
        └─────────────────────► q_eventos ◄──────────┘
                                      ▲
   Tarea UART RX ─► parseo ─► comando tipado ───────┘
                                      │
                                      ▼
                                Tarea Control
                                 │        │
                                 │        └────► uart_enviar() ─► cola TX privada
                                 ▼                              ▲
                       q_led (longitud 1)                       │
                                 │                          Tarea UART TX
                                 ▼                              │
                              Tarea LED                   driver UART/port
                                 │
                              driver LED/port

     Driver botón ↔ EXTI       Driver US-015 ↔ TIM1/TIM3
     Driver UART ↔ ISR RX/TX   Ports ↔ STM32 HAL y periféricos
```

**Reglas de dependencia (ACORDADO):**

1. **Aplicación**: crea tareas y objetos de comunicación *entre tareas*; mantiene calendario, estados, umbrales, formatos de mensaje y reglas funcionales. Puede usar APIs FreeRTOS; **no usa HAL para operar dispositivos**.
2. **Driver**: expone API pública, valida argumentos y encapsula sus mutex, semáforos, colas internas y estado. No conoce las colas de negocio de la aplicación. Para la **versión final**, **ningún driver crea tareas**.
3. **Port**: adapta driver a GPIO, TIM, EXTI, USART y HAL. Las ISR/callbacks son breves; notifican con primitivas `...FromISR` y `portYIELD_FROM_ISR` cuando corresponda.
4. **Código generado**: sigue siendo responsable de init de periféricos, reloj, HAL MSP y arranque. Conservar modificaciones dentro de `USER CODE` y **no regenerar `.ioc` por rutina**.
5. UART generada por IOC puede conservar macros en `main.h`; LED y otros dispositivos pueden usar macros privados en `port.c`, tal como recoge la aclaración docente vigente. No imponer una regla universal distinta a la de `AGENTS.md`.

**Propiedad de estado:** sólo **Control** modifica estado funcional (última distancia válida, resultado del último intento, umbrales y banda). Ni LED ni UART RX deben modificarlo directamente. Los drivers conservan exclusivamente su estado de dispositivo.

## 4. Tareas FreeRTOS acordadas

Las prioridades son **relativas a `tskIDLE_PRIORITY`** y se aplicarán **al crear las tareas definitivas**. Mayor número = mayor prioridad; **no son números de interrupción NVIC**.

| Tarea | Prioridad | Disparador/bloqueo | Responsabilidad | Salida |
|---|---:|---|---|---|
| **Botón** | **3** | Espera bloqueante en `boton_esperar_pulsacion()` | Tras pulsación estable, solicita una medición US-015. No altera el calendario periódico. | Evento de medición/error a `q_eventos`. |
| **Periódica** | **2** | `vTaskDelayUntil`, período **3000 ms** | Lectura al iniciar la tarea y, después, activaciones periódicas. | Evento de medición/error a `q_eventos`. |
| **LED** | **2** | `xQueueReceive(q_led, ..., timeout)` | Aplica última configuración y conmuta LED según tiempo local, sin `HAL_Delay` ni espera activa. | API del driver LED. |
| **Control** | **1** | `xQueueReceive(q_eventos, ...)` | Único dueño del estado; valida reglas de negocio; calcula rango; publica configuración LED; prepara respuestas UART. | `q_led`, `uart_enviar()`. |
| **UART RX** | **1** | `uart_recibir()` bloqueante | Reconstruye líneas, comprueba sintaxis y entrega comandos tipados a Control. | `q_eventos`; errores de formato por cola TX. |
| **UART TX** | **1** | API bloqueante nueva del driver UART | Consume cola TX privada, inicia transmisión por interrupción y espera confirmación/timeout. | UART física. |

**Nota de planificación:** esta distribución expresa la decisión conversada, no rendimiento medido. Confirmar que las tareas no monopolizan CPU y que RX no pierde bytes bajo carga. **No cambiar prioridades para “arreglar” errores UART sin diagnosticar**; medir pérdidas, ocupación de colas, pila y latencias. La tarea Botón de prioridad 3 puede esperar internamente el mutex del sensor si la Periódica ya mide: FreeRTOS aplica herencia de prioridad al dueño del mutex.

**Pulsaciones durante una lectura:** acordamos un comportamiento **simple**, basado en el driver existente. Si una pulsación muy breve ocurre mientras la tarea Botón está ocupada midiendo, puede no registrarse como una nueva solicitud; **no** implementar una cola histórica ni un mecanismo adicional de pulsaciones pendientes para resolver ese caso, salvo que la prueba del obligatorio demuestre que es necesario.

## 5. Objetos FreeRTOS y políticas

| Objeto | Propietario | Función y política |
|---|---|---|
| `q_eventos` | Aplicación | Cola FIFO de **eventos tipados**: lecturas correctas, errores del sensor y comandos UART aceptados sintácticamente. Múltiples productores; un consumidor (Control). **Capacidad pendiente de dimensionar**. No enviar punteros a buffers temporales. |
| `q_led` | Aplicación | Cola de **longitud 1** con la configuración vigente. Control escribe con **`xQueueOverwrite`**; LED toma la última. Una configuración nueva reemplaza la anterior porque sólo interesa el estado actual. |
| Mutex US-015 | Driver US-015 | Exclusión mutua durante **toda la transacción**: espera entre disparos, TRIG, ECHO, timeout, limpieza. No crear otro mutex del sensor en App. |
| Cola ECHO | Driver US-015 | Cola privada de longitud 1 entre ISR/captura y la tarea que espera la medición. No es `q_eventos` ni se expone a la aplicación. |
| Semáforo/evento EXTI | Driver botón | Notificación privada desde ISR para despertar la API bloqueante; antirrebote fuera de ISR. |
| Cola RX | Driver UART | Bytes copiados desde ISR; `uart_recibir()` informa discontinuidades para descartar líneas incompletas. Capacidad actual: 64 elementos. |
| Cola TX + semáforo fin | Driver UART | Tramas **copiadas** y evento de finalización IT. Capacidades actuales: 4 tramas de hasta 96 bytes. Sólo una tarea transmite. |

**Reglas de saturación (ACORDADO en principio, diseño exacto pendiente):** toda operación de encolado tiene retorno y/o timeout finito; nunca bloquear indefinidamente productores importantes. Contabilizar fallos de `q_eventos` y `uart_enviar()` para diagnóstico. Si un evento de sensor se pierde por cola llena, **no inventar que Control lo procesó**. Para `q_led` no acumular órdenes antiguas. Definir capacidad de `q_eventos` a partir del tamaño real del evento y el heap disponible; no fijarla de forma arbitraria en este documento.

## 6. Contrato funcional de medición

### 6.1. Driver real: conservar su funcionamiento

API pública actual:

```c
us015_t *us015_instancia(void);
us015_status_t us015_init(us015_t *dev);
us015_status_t us015_leer(us015_t *dev,
                          us015_medicion_t *resultado,
                          uint32_t timeout_ms);
```

- Pines: **PA6 / TIM3_CH1 TRIG**, **PA10 / TIM1_CH3 ECHO**; alimentación del US-015 5 V; señal ECHO acondicionada hacia 3,3 V con divisor y slider para simular desconexión.
- Driver: mutex interno; intervalo mínimo **100 ms** entre disparos reales; pulso TRIG por TIM3 (**50 μs**); captura ECHO TIM1 a **1 MHz**, ventana de contador de **65,536 ms**; espera en cola con límite interno de **100 ms** y cierre/limpieza tras éxito o error.
- `us015_leer()` recibe un **presupuesto total** en ms (1..1000). La prueba actual utiliza **200 ms**; conservar inicialmente ese valor funcional y medir antes de modificarlo.
- Distancia de 20 a 4000 mm según límites actualmente implementados. Conversión actual entera: `distancia_mm = (pulso_us * 17 + 50) / 100`.
- `us015_medicion_t` entrega `distancia_mm`, `pulso_us`, `numero` y `tick`, **sólo en `US015_OK`**. Ante error, no modifica la estructura de salida.
- Estados reales: `US015_OK`, `US015_ERR_PARAM`, `US015_ERR_STATE`, `US015_ERR_OCUPADO`, `US015_ERR_SIN_ECO`, `US015_ERR_ECO_INCOMPLETO`, `US015_ERR_ECHO_ALTO`, `US015_ERR_RANGO`, `US015_ERR_CAPTURA`.
- **No sustituir** el driver simplificado por las recuperaciones RCC, tramas DIAG extensas o reconfiguración GPIO/AF descartadas el 17/10. No reinterpretar `US015_ERR_RANGO` como una distancia exacta.

### 6.2. De la lectura al evento de aplicación

**ACORDADO:** tanto Botón como Periódica deben invocar **la misma API del driver** y producir un evento con:

- Tipo: lectura correcta / error de adquisición.
- Origen: `BOTON` o `PERIODICA`.
- Resultado: distancia y metadatos **sólo si hubo éxito**; código de error si falló.
- Identificador/orden de intento para evitar que un resultado antiguo reemplace al más reciente.

**Brecha concreta:** el `numero` actual del driver se incrementa cuando se emite TRIG, pero **sólo se comunica al llamador en un resultado válido**. Por tanto, **no alcanza como identificador común de éxitos y errores**, ni cubre fallas anteriores a TRIG (por ejemplo, mutex ocupado). Codex debe presentar una solución **pequeña y explícita**, sin modificar el algoritmo de captura del sensor: por ejemplo, asignar un identificador de intento en la capa de aplicación cuando se admite una solicitud, o ampliar controladamente el contrato del driver para exponer el identificador también en error. Evaluar qué significa “más reciente” (orden de solicitud/admisión frente a orden de finalización). **No afirmar que ya está resuelto.**

**ACORDADO:** los errores cuentan como último **resultado de intento**, pero **no eliminan** la última **distancia válida**. Si el sensor está desconectado o fuera de rango, se emite error y el LED continúa con la última banda válida. Al arrancar, sin lectura válida, el LED permanece apagado.

**Detalle a cuidar:** la tarea Botón tiene mayor prioridad que la Periódica, pero esto **no implica** que preempte una transacción ya protegida y la interrumpa. El mutex obliga a esperar; FreeRTOS puede elevar temporalmente la prioridad efectiva del propietario mediante herencia de prioridad.

## 7. Control: estado y bandas del LED

**ACORDADO:** Control es el único escritor del estado lógico. Modelo conceptual (no obliga a estos nombres C):

```c
estado_app = {
    hay_medicion_valida,
    ultima_distancia_mm,
    ultimo_intento: { origen, estado, identificador },
    umbral_1_mm,
    umbral_2_mm,
    banda_led
};
```

- En medición **válida**: actualizar distancia, último intento y banda; avisar a UART; publicar en `q_led` la configuración necesaria.
- En **error**: actualizar último intento y emitir mensaje de error; **conservar** última distancia y frecuencia. Si nunca se midió correctamente, LED apagado.
- En `GET_STATUS`: responder a partir del estado almacenado; **no activar el sensor**.
- En `SET_THRESH`: validar `0 < U1 < U2` y rango de operación permitido; cambiar **ambos umbrales como una sola operación** dentro de Control; recalcular inmediatamente la banda desde la última distancia válida y actualizar `q_led` si corresponde.
- **Tres bandas** según distancia: `d < U1`, `U1 <= d < U2`, `d >= U2`. Elegir valores por defecto y frecuencias concretas **antes de cerrar la implementación**; propuestas históricas: **U1=200 mm, U2=600 mm** y **5 Hz, 2 Hz, 0,5 Hz**, respectivamente. **No son valores exigidos por la consigna ni confirmados como definitivos**.

**Tarea LED:** sólo recibe una configuración de parpadeo y gestiona el instante de la siguiente conmutación. Patrón bloqueante recomendado:

1. Esperar en `xQueueReceive(q_led, ..., tiempo_hasta_siguiente_toggle)`.
2. Si llegó configuración, reemplazar inmediatamente el período y reiniciar el calendario local si es necesario.
3. Si expiró el tiempo de espera, llamar `led_toggle()` y calcular el próximo vencimiento.
4. Para OFF, llamar `led_apagar()` y quedar esperando una nueva orden sin sondeo.

No incluir cálculo de bandas dentro de LED, ni `HAL_Delay`, ni bucles de espera activa. Precaución con `pdMS_TO_TICKS`, `TickType_t` y desbordes de tick; no asumir que recibir una orden implica que acaba de ocurrir una medición.

## 8. UART: responsabilidades y protocolo

### 8.1. Driver real y refactor mínimo necesario

API actual: `uart_init`, `uart_activar_rx`, `uart_recibir`, `uart_enviar`; RX entrega `uart_rx_t { byte, discontinuidad }`; `uart_enviar()` copia hasta **96 bytes** a la cola TX y `UART_OK` significa **encolado**, no transmisión confirmada.

**Cambio pendiente y acordado:** extraer la rutina de consumo TX de la función privada `tarea_tx()` y **eliminar `xTaskCreate` dentro de `uart_init()`**. Exponer una operación bloqueante pública del driver, con nombre a acordar (por ejemplo, `uart_procesar_tx(dev, timeout_ms)`), que atienda **una trama**: esperar en cola privada → iniciar HAL UART TX IT a través del port → esperar semáforo de terminación con timeout → limpiar/recuperar → devolver estado. La **tarea UART TX** pertenece a App y repite la operación. Mantener en el driver las colas, el semáforo y el estado de transmisión; **no mover HAL a App**.

**Revisar cuidadosamente** el contrato de timeout de esa API y los contadores `uart_diag`: la tarea actual espera hasta 1000 ms por una trama y usa presupuesto interno 250 ms para TX. El refactor no debe introducir una segunda tarea transmisora ni bloquear la recepción UART. Preservar la detección de discontinuidad de RX.

### 8.2. Tarea UART RX

- Leer bytes mediante `uart_recibir()`; activar RX con `uart_activar_rx()` en el momento válido del ciclo de arranque.
- Reconstruir líneas ASCII terminadas con `\n`, aceptando `\r\n`.
- Si llega discontinuidad (`uart_rx_t.discontinuidad`), desbordamiento o línea demasiado larga, **descartar la línea actual** hasta un separador válido y reportar un error acotado; no ejecutar comando parcial.
- Timeout **entre bytes** propuesto: **200 ms**; máximo propuesto de línea: **64 caracteres** (siempre por debajo del límite TX si corresponde). Estos parámetros deben cerrarse con pruebas reales y memoria.
- RX valida **estructura/sintaxis** y construye un comando **tipado** para `q_eventos`. Control valida semántica y actualiza estado; no crear otra tarea para el parser.
- Si hay error léxico/sintáctico que no produce evento, puede generarse una trama `ERR` por `uart_enviar()` sin pasar por Control, pero **ninguna tarea transmite directamente por HAL**.

### 8.3. Protocolo de aplicación: propuesta por validar con la segunda placa

Los comandos actuales `PING`, `ECO`, `ESTADO`, `CONFIG0..100` son **de prueba** y no deben confundirse con el protocolo final. Propuesta acordada a nivel funcional, **gramática exacta pendiente de ratificación**:

| Sentido | Trama ASCII sugerida | Efecto |
|---|---|---|
| Segunda placa → STM32 | `GET_STATUS\n` | Solicita último estado conservado, sin medir otra vez. |
| Segunda placa → STM32 | `SET_THRESH,200,600\n` | Solicita modificar U1/U2, validados por Control. |
| STM32 → segunda placa | `MEAS,<seq>,<mm>,<origin>\n` | Nueva medición válida, sea periódica o por botón. |
| STM32 → segunda placa | `STATUS,...\n` | Estado: última distancia válida si existe, resultado último intento, umbrales/banda. Formato exacto a cerrar. |
| STM32 → segunda placa | `ACK,...\n` | Confirmación de comando aplicado. |
| STM32 → segunda placa | `ERR,...\n` | Error de adquisición, comando inválido, fuera de rango u otro caso controlado. |

**No incluir 4000 mm como medida real** cuando se reciba `US015_ERR_RANGO`: 4000 es el límite implementado, no una distancia determinada. Acordar nombres/representación de `origin` (`PERIODICA`/`BOTON`) y estados de error antes de codificar el serializador. La respuesta a `GET_STATUS` debe distinguir **sin medición válida** de medición previa seguida por un error.

### 8.4. Segunda placa

Para el montaje documentado: **NodeMCU ESP8266** como puente con PC. STM32 USART2 **PA2 TX → RX D5 del puente**, **PA3 RX ← TX D6**, GND común. **STM32 ↔ puente: 9600/8N1**; **puente ↔ monitor PC: 115200** según firmware existente del NodeMCU. Verificar sketch vigente y niveles 3,3 V antes de probar. Alimentar correctamente **ambas placas** para evitar alimentación parásita por UART.

## 9. ISR, prioridades de interrupción y tiempos

- **EXTI botón:** notifica evento/señal privada, con API `FromISR`, y despierta tarea; antirrebote de 30 ms en driver/tarea.
- **Captura ECHO:** ISR/port registra datos y entrega `port_eco_t` a cola privada; la espera de distancia corre en tarea.
- **UART RX/TX:** ISR copia byte RX o señala fin TX; el parser y la espera TX se ejecutan en tareas.
- Usar `BaseType_t xHigherPriorityTaskWoken = pdFALSE` y `portYIELD_FROM_ISR` según la implementación concreta.
- FreeRTOS actual usa `configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY = 5`; en STM32F103 los bits efectivos de prioridad y el grouping requieren atención. **Toda IRQ que llame a `...FromISR` debe tener prioridad NVIC compatible (número numérico >= 5 según configuración actual)**. Los números NVIC **no** equivalen a prioridades de tarea. No alterar el grouping o elevar interrupciones a 0 para resolver errores percibidos.
- **Tick de FreeRTOS:** calendario de tareas, timeout y antirrebote; **TIM1/TIM3:** escala de microsegundos. No sustituir temporización física del sensor por un tick de 1 ms.

## 10. Inicialización y secuencia de implementación

### 10.1. Arranque (objetivo)

1. `main`/CubeIDE inicializa clock, GPIO, TIM1, TIM3, USART2, HAL y RTOS según el proyecto.
2. Antes de arrancar scheduler: `app_init()` crea/valida drivers, `q_eventos`, `q_led`, estado inicial y **las seis tareas**. UART RX se activa cuando la API permite hacerlo (actualmente requiere scheduler funcionando).
3. LED inicialmente **OFF**. No se requiere esperar una primera línea UART para empezar a medir.
4. Periódica hace primera lectura al comenzar y mantiene calendario relativo de **3 s** con `vTaskDelayUntil` (documentar cómo se comporta si alguna lectura excede el período).
5. Control procesa eventos y conserva estado; RX escucha comandos; TX atiende cola; Botón espera interrupción; LED espera orden o próximo toggle.

### 10.2. Implementación incremental — orden preferido

**Etapa A — Estado mínimo final sin UART nueva**

- Leer APIs reales; definir tipos de eventos y configuración LED, `q_eventos` y `q_led`.
- Implementar y crear **Periódica, Control y LED**. Reutilizar `us015_leer` y `led_*` sin cambios de temporización en el port.
- Comprobar: primera lectura, cada 3 s, tres bandas, LED apagado al arranque, error/desconexión conserva última válida, ausencia de busy waiting.
- Mantener los ensayos de prueba disponibles mediante configuración o una estrategia reversible, pero **no ejecutar tareas de prueba y tareas definitivas simultáneamente** si compiten por el mismo dispositivo.

**Etapa B — Botón**

- Crear tarea Botón y consumir `boton_esperar_pulsacion()`.
- Reutilizar medición US-015 con mutex interno; publicar evento de origen BOTON.
- Comprobar botón entre períodos y durante medición; no reiniciar calendario de Periódica; verificar bloqueos y que ambas tareas liberan el sensor después de error.

**Etapa C — UART TX y RX**

- Refactorizar creación/consumo de TX a tarea de App, **sin romper el driver actual** ni iniciar dos consumidores.
- Implementar UART RX, parser incremental, comandos tipados, serialización de estado/mediciones/errores.
- Validar comandos correctos, inválidos, incompletos, discontinuidades, saturación y concurrencia con lecturas.

**Etapa D — Validación y entrega**

- Pruebas sostenidas con ambas placas y slider de desconexión. Guardar evidencia reproducible de prioridades, mutex, cola de eventos, buzón LED y UART.
- Medir heap libre mínimo, margen de pila por tarea, cola llena, fallos RX/TX y tamaño de `.elf`; verificar builds 0 errores, 0 warnings.
- Documentar protocolo y diagrama de capas; preparar defensa de las decisiones reales, no sólo de las propuestas.

**Cada etapa:** revisar diff → compilar CubeIDE → cargar/debuggear en STM32 → prueba física → commit en la rama de trabajo. No programar hardware ni regenerar IOC sin autorización explícita del usuario.

## 11. Riesgos y cuestiones abiertas (NO tomar como decisiones cerradas)

| Tema | Qué falta decidir o verificar | Restricción |
|---|---|---|
| Secuencia de intentos | Cómo identificar resultados OK y fallidos de ambas tareas, y qué orden define el “más reciente”. | La API `us015_leer()` actual no comunica secuencia en error; no fingir que sí. |
| Capacidad `q_eventos` | Tipo `struct`, tamaño por evento, profundidad y comportamiento concreto al llenarse. | Heap FreeRTOS 12288 bytes; medir tras crear seis tareas. |
| Frecuencias y umbrales | Confirmar U1/U2, frecuencias y comportamiento en valores límite. | Debe haber al menos tres bandas y actualización al cambiar umbrales. |
| UART | Gramática, respuestas, campos de STATUS, códigos ERR/ACK, interbyte timeout, longitud máxima. | No sustituir el protocolo de prueba por uno inventado sin confirmar con segunda placa. |
| Concurrencia/contadores | Diagnóstico de UART bajo carga, latencias reales y prioridades. | No atribuir pérdidas previas a prioridades sin evidencia. |
| Inicialización | Orden exacto de `app_init`, RX y tareas en la configuración CMSIS_V1 actual. | No mezclar tareas de prueba con tareas finales. |
| Desconexión | Distinguir SIN_ECO/ECO_INCOMPLETO/RANGO/ECHO_ALTO. | El código reporta síntoma, no garantiza diagnóstico físico de la causa. |
| Recursos RAM | Pila, tamaño de eventos, colas, TX de 96 B y seis tareas. | Evitar buffer grande dentro de tarea sin revisar high-water mark. |

## 12. Decisiones descartadas o sustituidas

Para evitar que Codex reintroduzca ideas discutidas y abandonadas:

- **No** crear una cola adicional de pulsaciones históricas ni un mecanismo complejo de «botón pendiente». El driver actual y la pérdida posible de una pulsación corta mientras la tarea mide son aceptables por ahora.
- **No** crear una segunda exclusión del sensor en la aplicación. El mutex **ya existe** dentro de `us015`.
- **No** hacer que Control o LED llamen directamente a HAL ni accedan a periféricos por handles globales.
- **No** transmitir desde múltiples tareas mediante `HAL_UART_Transmit`/`HAL_UART_Transmit_IT` directamente; usar `uart_enviar()` y un solo consumidor TX.
- **No** hacer que `GET_STATUS` dispare una nueva adquisición.
- **No** borrar la última distancia válida tras fallo de lectura, ni interpretar `RANGO` como una medida exacta.
- **No** reintroducir resets RCC, modos DIAG extensos o cambios de GPIO/AF por disparo en el US-015 simplificado sin un diagnóstico nuevo.
- **No** asumir que las prioridades antiguas del documento del 17/10 están aplicadas. Nuestra tabla de seis tareas es una **decisión nueva pendiente de implementación**.
- **No** modificar pines, TIM, `.ioc`, NVIC o HAL generado simplemente para integrar el flujo de aplicación.

## 13. Instrucción operativa para Codex

Antes de cada etapa:

1. Leer `AGENTS.md`, el bloque «Estado vigente» de `CONTINUAR.md`, `SINCRONIZAR.md` y **este documento**.
2. Comprobar las APIs reales en `Proyecto/Drivers/*/Inc` y el código que se va a tocar en `Proyecto/App`. **No deducir firmas a partir del texto explicativo.**
3. Mostrar **archivos por crear/modificar**, cambios necesarios de inicialización y riesgos de compatibilidad con las pruebas existentes.
4. **Pedir autorización antes de implementar**. Luego hacer cambios pequeños, compilables y reversibles; no reestructurar todo el repositorio de una vez.
5. Si una sección dice **«pendiente»**, presentarla como decisión para el equipo, no escoger un valor silenciosamente.
6. Documentar los resultados **confirmados en placa** separados de compilaciones y pruebas simuladas.

### Cómo vincularlo desde `AGENTS.md`

Agregar, **sin reemplazar el contenido vigente** de `AGENTS.md`, cerca del comienzo:

```md
## Arquitectura de la aplicación final

Para implementar las seis tareas y el protocolo definitivo, leer
`docs/arquitectura-acordada.md`. Distinguir sus decisiones acordadas de los
pendientes y del estado real del código. Ante divergencias con las propuestas
históricas de prioridades, consultar al equipo antes de editar.
```

### Primer pedido recomendado a Codex

> Leé `AGENTS.md`, el estado vigente de `CONTINUAR.md` y `SINCRONIZAR.md`, `docs/arquitectura-acordada.md` y los headers reales de `Proyecto/Drivers/`. Prepará **sólo un plan** para la etapa A (Periódica + Control + LED): archivos concretos a cambiar, tipos de eventos, inicialización y cinco pruebas observables. No modifiques archivos ni cambies `.ioc`, ports, prioridades NVIC o drivers todavía. Indicá cualquier contradicción entre el documento y el repositorio.

---

**Alcance de la verificación:** documento consolidado a partir de la consigna, el ZIP disponible y el contexto de decisiones del equipo. **No se ejecutaron builds, tests, GDB ni pruebas físicas al elaborarlo.** Antes de usarlo como instrucción ejecutable, contrastarlo con la rama de Git activa, que puede ser más reciente que el ZIP revisado.
