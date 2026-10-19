# Arquitectura definitiva de referencia — Obligatorio 1 de Sistemas Embebidos

> **Limpieza posterior19/10:** ya no existen modos alternativos ni app_prueba_*.
> App ejecuta siempre seis tareas; el encuadre final se llama serial_linea.
> Este cuerpo conserva el diseño original, no un inventario actual de archivos.
> Consultar [arquitectura actual](../arquitectura-actual.md) y
> [registro de limpieza](../pruebas/21-limpieza-version-final.md).

> **Nota de cierre del repositorio — 19/10/2026:** se conserva debajo la
> especificación original aportada por el equipo. La aplicación de seis tareas
> ya fue implementada y el protocolo simple fue concretado por autorización
> del usuario. Consultar [arquitectura implementada](../arquitectura-actual.md),
> [funcionamiento actual](../funcionamiento-actual.md),
> [protocolo](../protocolo-uart.md) e
> [informe de contraste actualizado](informe_codex_contraste_arquitectura.md).
> El sensor físico ahora es **HC-SR04**: el equipo reportó mejora y decidió
> conservar sin cambios el driver/API `us015` tras la
> [auditoría](../pruebas/18-hc-sr04-compatibilidad.md). Las menciones US-015 y
> puntos pendientes del cuerpo original deben leerse con esa trazabilidad;
> no son instrucciones para deshacer la implementación ni modificar el sensor.
> Las pruebas software no certifican la validación integral en placa.

**Proyecto:** STM32F103C8T6 (Blue Pill) · US-015 · FreeRTOS · UART con segunda placa\
**Fecha de consolidación:** 19/10/2026 · **Edición ampliada y auditada:** 19/10/2026\
**Naturaleza:** especificación de integración y transferencia de contexto a Codex; **no** certifica que la aplicación final esté implementada.\
**Nivel de detalle:** especificación funcional, arquitectónica, de concurrencia, integración, pruebas y defensa.\
**Fuentes de referencia:** `docs/referencias/consigna.docx`, `AGENTS.md`, `CONTINUAR.md`, `SINCRONIZAR.md`, código de `Proyecto/`, `docs/pruebas/15-sensor-simple.md`, `docs/pruebas/11-cierre-15-oct.md` y las decisiones posteriores del equipo.

> **Cómo utilizar este documento:** leerlo después del bloque «Estado vigente» de `CONTINUAR.md` y de `SINCRONIZAR.md`. Para el **diseño de la aplicación final**, las decisiones aquí identificadas como **ACORDADO** prevalecen sobre propuestas de arquitectura más antiguas. Para el **estado del código, pruebas y hardware**, prevalecen el repositorio y la evidencia más reciente. Si hay incompatibilidades, **informarlas antes de modificar código**. No implementar automáticamente por el simple hecho de leer este documento.

## Guía de lectura y trazabilidad

Este documento reúne **todas las decisiones relevantes que quedaron suficientemente claras** en la discusión y separa explícitamente lo que todavía hay que resolver. Está destinado a los integrantes del equipo y al agente Codex que implemente el firmware. **No sustituye al código, a la consigna ni a las pruebas físicas**.

**Convenciones obligatorias:**

- **[CONS]**: exigencia textual o fielmente reformulada de la consigna docente.
- **[DEC]**: decisión del equipo consolidada durante la conversación; guía la aplicación final, aunque todavía no esté codificada.
- **[OBS]**: hecho observado directamente en los archivos del ZIP revisado o confirmado por el usuario en su PC; no presupone que la rama local siga idéntica.
- **[PROP]**: diseño recomendado por el equipo, pero detalle aún no ratificado.
- **[PEND]**: punto abierto; Codex debe presentarlo como pregunta o alternativa, no asumirlo.
- **[DESC]**: alternativa discutida y descartada/sustituida.

**Jerarquía práctica de fuentes:** para requerimientos manda la consigna; para comportamiento implementado manda el código de la rama local; para intención de arquitectura final mandan las decisiones [DEC] más recientes de este documento, siempre que no violen la consigna; para eventos reales mandan los registros de prueba. Si hay contradicción, **detener la edición afectada y comunicarla**.

**Precisión sobre el alcance:** se revisaron el ZIP `Obligatorio-main(2).zip`, el DOCX original de la consigna, archivos de `Proyecto/`, `Core/`, `AGENTS.md`, `CONTINUAR.md`, `SINCRONIZAR.md`, `docs/pruebas/15-sensor-simple.md` y `docs/referencias/arquitectura-revisada-v2.md`. **No se accedió directamente a la carpeta de Windows `C:\Dev\Obligatorio`**; Codex debe comparar lo aquí documentado con la rama local, cuya evolución podría ser posterior al ZIP.

### Índice principal

- **1–2**: objetivos, requisitos y estado real.
- **3–5**: capas, tareas, prioridades y comunicación entre tareas.
- **6–9**: sensor US-015, Control/LED, UART, interrupciones.
- **10–13**: arranque, implementación incremental, decisiones abiertas y descartadas.
- **14**: requisitos y evidencias trazables de la consigna.
- **15**: contratos de todos los módulos y APIs.
- **16**: protocolo de datos y modelos de eventos/estado.
- **17**: análisis detallado de concurrencia, temporalidad y fallos.
- **18**: configuración física, eléctrica y límites de plataforma.
- **19**: implementación por archivos, pruebas y criterios de aceptación.
- **20**: defensa técnica, explicaciones conceptuales y preguntas frecuentes.
- **21**: colaboración Git/Codex/CubeIDE y protocolo de cambios.
- **22**: catálogo de decisiones con identificadores.
- **23**: checklist de integración y preguntas pendientes.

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


---

# Anexo técnico ampliado — decisiones, contratos y validación

> **Criterio editorial:** las secciones anteriores son el resumen operativo. Este anexo profundiza sus implicaciones técnicas para evitar que una misma decisión vuelva a discutirse o se implemente de varias formas. Cuando aparece un ejemplo de código, de trama o de nombre de archivo, se indica si es ilustrativo o vinculante.

## 14. Matriz completa de cumplimiento de la consigna

La siguiente matriz distingue **lo exigido** de **la decisión tomada** y la **prueba que demostraría cumplimiento**. Un check de implementación sólo se marca tras verificar la rama vigente y, cuando corresponda, el hardware.

| ID | Obligación [CONS] | Decisión de diseño [DEC] / situación [OBS] | Evidencia requerida |
|---|---|---|---|
| R01 | STM32 con FreeRTOS | STM32F103C8T6, Blue Pill, FreeRTOS CMSIS_V1 | Build, scheduler iniciado, tareas visibles en debugger |
| R02 | Sensor en módulo propio | `us015` con `port_us015` y API pública | Lectura por llamada pública, sin HAL en App |
| R03 | Lectura cada 3 s | Tarea Periódica con `vTaskDelayUntil` | Registro de instantes de inicio, múltiples ciclos |
| R04 | Pulsador por IRQ | PB13 EXTI y semáforo binario del driver | Presión produce despertar, sin lectura desde ISR |
| R05 | Lectura adicional por botón | Tarea Botón llama la misma API US-015 | Lectura adicional sin reiniciar calendario periódico |
| R06 | Mutex sensor | Mutex privado en `us015` | Dos productores concurrentes, nunca dos TRIG solapados |
| R07 | LED ≥3 rangos | Estado de bandas decidido por Control | Probar por debajo, en límites, por encima de umbrales |
| R08 | LED sin busy waiting | Tarea LED con espera bloqueante en `q_led` con timeout | Ver estados bloqueados y cambios efectivos de frecuencia |
| R09 | UART a segunda placa | USART2 con NodeMCU ESP8266 como puente de pruebas | Tramas STM32→placa y placa→STM32 |
| R10 | Informar nuevas mediciones | Cada éxito genera evento a Control y se intenta encolar trama TX | Registro de `MEAS` periódica y por botón; tratar cola llena |
| R11 | Consulta de estado | RX parsea `GET_STATUS`, Control usa caché | STATUS consistente sin nuevo TRIG |
| R12 | Configuración remota | RX parsea SET_THRESH; Control valida y actualiza | ACK/ERR y nueva banda al cambiar umbrales |
| R13 | RX en cola, parser fuera de ISR | Cola RX privada del driver, tarea UART RX | Comandos fragmentados y concatenados; ISR breve |
| R14 | TX centralizada en cola | Cola TX del driver y una sola tarea UART TX en App | Dos productores, tramas completas y serializadas |
| R15 | Timeout real | US-015, RX parcial, cola TX y/o cola de eventos | Falta de eco y línea truncada, sin bloqueo infinito |
| R16 | Drivers con encapsulamiento | `Proyecto/Drivers/{led,boton,us015,uart}` | Cabeceras públicas sin HAL y `ports` privados |
| R17 | Sin `HAL_Delay` tras scheduler | `vTaskDelayUntil` y bloqueos RTOS | Inspección de fuentes y trazas de tareas |
| R18 | Sin trabajo pesado en ISR | `...FromISR`, HAL callbacks mínimos | Revisión de handlers, no parser ni sprintf en IRQ |
| R19 | Diagrama de capas | Secciones 3 y 15 | Incluir diagrama breve en la entrega |
| R20 | Descripción del protocolo | Sección 16, con puntos todavía abiertos | Documento ratificado y ensayado con segunda placa |
| R21 | Justificación de decisiones | Sección 20 y registros de pruebas | Defensa con ejemplos ejecutados y valores reales |

**[CONS] Recordatorio de entrega:** la letra disponible consigna fecha 20/10/2026 21:00 y defensa 21/10/2026. Menciona subir un archivo comprimido y documentos de texto en PDF; hay redacciones distintas sobre la cantidad máxima de integrantes y formatos en distintas partes del DOCX. **Confirmar en Gestión/avisos del curso** antes de preparar la entrega; no inferir un requisito definitivo de esos fragmentos contradictorios. La consigna exige declarar el uso de herramientas de IA y verificar personalmente el material generado.

## 15. Contratos por capa y por módulo

### 15.1. Regla central de propiedad

**[DEC] Propiedad significa quién puede modificar un estado o consumir un recurso.** No equivale a que sólo una función pueda leerlo. Si varios módulos necesitan conocer la distancia, no se crea una variable global compartida: Control envía la información que corresponda como evento, respuesta o configuración.

| Elemento | Único propietario funcional | Quién puede solicitarle trabajo | Sincronización |
|---|---|---|---|
| Instantes del período de muestreo | Tarea Periódica | Scheduler | `vTaskDelayUntil`, tick |
| Estados físicos y adquisición US-015 | Driver `us015` | Periódica y Botón | Mutex interno + cola ECHO |
| Confirmación de pulsación estable | Driver `boton` | Tarea Botón | EXTI + semáforo privado + mutex privado |
| Estado global y umbrales | Tarea Control | Eventos en `q_eventos` | Un único escritor, cola FIFO |
| Configuración deseada del LED | Control | Tarea LED la recibe | `q_led`, longitud 1 |
| Conmutaciones y fase del LED | Tarea LED | Control sólo configura | Espera bloqueante y GPIO mediante driver |
| Bytes UART RX | Driver UART | Tarea UART RX | Cola RX privada + mutex lector |
| Estado del parseo parcial | Tarea UART RX | Bytes del driver | Una tarea consumidora |
| Cola de tramas UART TX | Driver UART | Control y productores autorizados | Cola TX privada (copia por valor) |
| Secuencia física de transmisión | Tarea UART TX + driver UART | Todos usan `uart_enviar()` | Un consumidor + semáforo privado de fin TX |
| Inicialización de HAL y periféricos | `Core` generado/ports | `main()`/inicializaciones definidas | Orden antes del scheduler |

**No** compartir `huart2`, `TIM_HandleTypeDef`, `GPIO_TypeDef *` o semáforos internos con la aplicación. Las APIs públicas deben contener tipos comprensibles por la lógica de producto.

### 15.2. Driver LED

**[OBS] API existente:**

```c
led_t *led_instancia(void);
led_status_t led_init(led_t *dev);
led_status_t led_prender(led_t *dev);
led_status_t led_apagar(led_t *dev);
led_status_t led_toggle(led_t *dev);
```

- Inicializar una vez y comprobar retorno; respetar errores del driver.
- El pin físico es PB12, activo alto; no introducir una segunda fuente de verdad en App.
- **[DEC]** La tarea LED es la única que alterna el estado durante la operación. Control jamás calcula flancos individuales.
- **[DEC]** Antes de la primera medición válida: LED apagado. Después de un error de sensor: conservar la configuración derivada de la última medición válida.
- **[DEC]** Una configuración nueva en `q_led` actualiza la velocidad sin necesitar una lectura adicional del sensor.
- **[PEND]** Concretar al 100 % la semántica de «frecuencia»: Hz de *ciclo completo* encendido+apagado, duty aproximado de 50 %, qué hacer si el período es impar en ticks. Esto debe documentarse antes de defender valores experimentales.

**[PROP] Recomendación de diseño interno de la tarea:** almacenar la configuración vigente, el tiempo del próximo cambio y el nivel lógico actual. Calcular `ticks_hasta_cambio` desde `xTaskGetTickCount()` usando aritmética modular. Si llega una configuración, actualizar período y opcionalmente reiniciar fase; si vence el timeout, alternar el GPIO. En OFF, apagar y esperar `portMAX_DELAY`. No llamar a una función de LED con `NULL` o antes de init.

### 15.3. Driver botón

**[OBS] API y contrato actual:**

```c
boton_t *boton_instancia(void);
boton_status_t boton_init(boton_t *dev);
boton_status_t boton_esperar_pulsacion(
    boton_t *dev, boton_evento_t *evento, uint32_t timeout_ms);
```

El valor `timeout_ms` debe estar entre **1 y 1000**. `BOTON_OK` entrega `numero` y `tick_confirmacion`; los estados de error son `BOTON_ERR_PARAM`, `BOTON_ERR_STATE`, `BOTON_TIMEOUT`, `BOTON_ERR_OCUPADO`. No se altera la estructura de salida al fallar.

La implementación usa **dos sincronizadores distintos** por motivos distintos:

1. **Semáforo binario `cambio`**: EXTI señala que hubo transición; la tarea puede despertarse sin sondeo. Agrupa rebotes, pero conserva un contador y marca temporal de flanco para evaluar estabilidad.
2. **Mutex `mutex`**: serializa posibles llamadas concurrentes al *driver del botón*. No es el mutex del sensor. El diseño normal tiene **un solo consumidor de botones**.

Se toma una decisión de pulsación estable después de **30 ms**; un botón ya presionado al arrancar **no cuenta** como nueva pulsación; para otra pulsación debe haber liberación estable; no hay repetición automática mientras está apretado. La comprobación se realiza en contexto de tarea.

**[DEC] Conducta cuando la tarea Botón está midiendo:** esa tarea no está consumiendo el driver de botón durante la lectura. Una presión completa ocurrida en ese lapso **puede no transformarse en una adquisición**. El equipo decidió **aceptar esta limitación** antes que introducir una cola de pulsaciones anteriores o tareas adicionales. Debe documentarse como una limitación deliberada del diseño, no afirmar garantía de captura de todas las pulsaciones a cualquier ritmo. Si el docente exige no perder ninguna, la decisión debe revisarse explícitamente.

**[DEC]** Una pulsación admitida despierta a la tarea, que solicita `us015_leer()` y publica el resultado. Nunca se toma el mutex del sensor ni se llama al sensor desde EXTI.

### 15.4. Driver US-015

**[OBS] API real:**

```c
us015_t *us015_instancia(void);
us015_status_t us015_init(us015_t *dev);
us015_status_t us015_leer(
    us015_t *dev, us015_medicion_t *resultado, uint32_t timeout_ms);
```

**Secuencia de una transacción real:**

1. Verificar punteros, rango 1–1000 ms, driver listo y scheduler corriendo.
2. Registrar tick inicial y convertir presupuesto a ticks.
3. Tomar **mutex interno** con el presupuesto restante. Si no se puede, devolver `US015_ERR_OCUPADO`; no disparar TRIG.
4. Si hubo un disparo previo, cumplir **100 ms entre disparos efectivos**; durante el `vTaskDelay` conserva el mutex y libera la CPU.
5. En sección crítica corta: cancelar captura anterior, resetear cola ECHO, comprobar estado de ECHO y solicitar al port iniciar captura/TRIG.
6. Si ECHO está alto sin TRIG, devolver `US015_ERR_ECHO_ALTO`; si el port no inicia, `US015_ERR_CAPTURA`.
7. Si hay disparo, actualizar `ultimo_disparo`, `disparado` y el contador interno `numero`.
8. Esperar en cola privada de longitud 1 el resultado `port_eco_t` con tope de **100 ms**, sin exceder el presupuesto total restante.
9. Interpretar resultado o timeout: ausencia de subida → `US015_ERR_SIN_ECO`; subida sin bajada → `US015_ERR_ECO_INCOMPLETO`; desborde con subida → `US015_ERR_RANGO`; captura inválida → `US015_ERR_CAPTURA`.
10. Convertir ancho válido a mm con aritmética entera: `mm = (pulso_us * 17 + 50) / 100`; aceptar sólo **20–4000 mm**. No redondear un error de rango como 4000 mm medidos.
11. Cerrar/cancelar captura, vaciar resultados tardíos y **liberar mutex en todos los caminos**.
12. Modificar `*resultado` **únicamente en `US015_OK`**. En error la aplicación debe leer el código devuelto, no el contenido previo del struct.

**[DEC] No alterar gratuitamente el comportamiento simplificado del 17/10**. La captura por TIM1 a 1 MHz y disparo por TIM3 de ~50 µs están suficientemente integrados para seguir; las recuperaciones RCC y los cambios GPIO/AF por operación fueron retirados tras no resolver la falla física. En la prueba confirmada por el usuario el 18/10 el sensor volvió a funcionar apuntando a una superficie adecuada. Esa confirmación no es una caracterización metrológica completa.

**Punto delicado del tiempo:** el presupuesto público (recomendado inicialmente **200 ms** desde la tarea) incluye **espera del mutex, separación mínima entre TRIG, captura y cierre**. El máximo interno de 100 ms para el eco no se suma obligatoriamente a 200 ms; se calcula sobre el presupuesto remanente. No equiparar duración del pulso ECHO con tiempo bloqueado de la tarea.

### 15.5. Driver UART y refactor de propiedad de tarea

**[OBS] Constantes y API:**

```c
#define UART_TX_MAX  96U
#define UART_TX_COLA 4U
#define UART_RX_COLA 64U

uart_driver_t *uart_instancia(void);
uart_status_t uart_init(uart_driver_t *dev);
uart_status_t uart_activar_rx(uart_driver_t *dev);
uart_status_t uart_enviar(
    uart_driver_t *dev, const uint8_t *datos, uint16_t longitud,
    uint32_t timeout_ms);
uart_status_t uart_recibir(
    uart_driver_t *dev, uart_rx_t *dato, uint32_t timeout_ms);
```

- `uart_enviar()` copia el mensaje a un **elemento de cola** de hasta 96 bytes; `UART_OK` significa que se copió a cola. Un reinicio, un error de HAL o una cola vacía del consumidor pueden impedir la entrega física posterior.
- La cola TX contiene **4 tramas**. Cada elemento interno incluye longitud y 96 bytes; esto afecta el heap incluso para mensajes cortos.
- La cola RX contiene **64 elementos** `byte_rx_t` (número de secuencia más byte, con alineación de estructura); no son simplemente 64 bytes de heap.
- UART RX expone `uart_rx_t { byte, discontinuidad }`. La discontinuidad se deduce de la secuencia interna, para no interpretar como íntegra una línea que perdió bytes o sufrió un error de RX.
- El driver usa un **mutex lector** para impedir consumidores RX simultáneos y un **semáforo binario de fin TX** para que el transmisor espere al periférico sin girar en un bucle.
- El port de TX usa **interrupción** y mantiene el buffer de datos estable hasta terminar/abortar la transferencia.
- `uart_activar_rx()` se invoca **desde tarea**, con scheduler iniciado; puede reintentarse ante un rearme RX fallido.

**[OBS] Brecha precisa:** `uart_init()` crea actualmente `tarea_tx` con `xTaskCreate` y prioridad 2, pila 256 palabras. Esto viola nuestra **decisión nueva**, no una prohibición que ya cumpla el código. En la aplicación definitiva:

1. `uart_init()` inicializa colas, semáforos y port, **sin crear tarea**.
2. El driver exporta **una operación bloqueante que consume una sola trama**, con un nombre por acordar (`uart_procesar_tx`, `uart_atender_tx` o equivalente).
3. Esa operación toma una trama privada de la cola, prepara TX, llama al port, espera hasta 250 ms a la señal de fin y aborta/limpia TX ante fallo. Debe diferenciar cuando no había mensaje de cuando hubo fallo de hardware, de modo que App no registre erróneamente un error cada vez que vence la espera de cola.
4. **La aplicación** crea exactamente una `Tarea UART TX` que llama en bucle al método del driver.
5. No aparecen `HAL_UART_Transmit*` ni estructuras `trama_t` privadas en App.
6. No crear un segundo consumidor en paralelo, ni olvidar actualizar los comentarios del header y los contadores `uart_diag`.
7. Mantener RX activo al abortar TX porque **USART2 comparte interrupciones y estado HAL**; usar el mecanismo ya probado de cancelación sólo de TX.

**[PEND]** Nombre de la nueva API, contrato de timeout si no llega trama, criterio de recuperación ante error y tratamiento del diagnóstico `pila_tx_libre_min_palabras`. La decisión de propiedad de tarea sí está cerrada.

### 15.6. Diferencia entre módulos `App`, `Drivers`, `ports` y `Core`

| Pregunta | Dónde se resuelve |
|---|---|
| ¿Cada cuánto medir? | Tarea Periódica en App |
| ¿Debe medirse ante botón? | Tarea Botón en App |
| ¿Se puede acceder al US-015 mientras otra tarea lo usa? | Driver US-015 con mutex |
| ¿Qué GPIO genera TRIG y cuánto dura el pulso? | Port US-015 con TIM3 |
| ¿Cómo se calcula distancia a partir de ECHO? | Driver US-015 |
| ¿Qué frecuencia corresponde a 350 mm? | Control con umbrales configurados |
| ¿Cuándo conmuta el LED? | Tarea LED |
| ¿Qué pin se conmuta? | Port LED |
| ¿Cómo entran bytes UART? | Port + ISR + cola RX en driver |
| ¿Qué significa `SET_THRESH`? | Parser en RX + validación semántica en Control |
| ¿Quién escribe sobre el periférico UART? | Port a solicitud del único consumidor TX |
| ¿Quién construye una respuesta STATUS? | Control/serializador App, nunca ISR |
| ¿Quién inicializa reloj y periféricos HAL? | `Core/main.c` generado y MSP |

**Criterio de revisión:** si una nueva tarea conoce `GPIOB`, `HAL_TIM_*`, `huart2` o los handles internos del sensor, se está atravesando una frontera de abstracción y hay que justificarlo antes de integrar.

## 16. Modelo completo de datos y protocolo de aplicación

### 16.1. `q_eventos`: hechos que requieren decisión de Control

**[DEC] `q_eventos` es la cola FIFO que concentra hechos de la aplicación**. No es la cola del eco ni la cola de bytes UART. Sus productores son, como mínimo, Periódica, Botón y UART RX; su consumidor único es Control.

**[PROP] Esquema lógico de tipos, ilustrativo:**

```c
/* Esquema de diseño: NO es un header implementado ni el contrato final. */
typedef enum {
    EV_MEDICION_OK,
    EV_MEDICION_ERROR,
    EV_CMD_GET_STATUS,
    EV_CMD_SET_THRESH
} app_evento_tipo_t;

typedef enum {
    ORIGEN_PERIODICA,
    ORIGEN_BOTON
} origen_medicion_t;

typedef struct {
    app_evento_tipo_t tipo;
    uint32_t secuencia_intento; /* por definir en todos los errores */
    TickType_t tick_evento;
    union {
        struct {
            origen_medicion_t origen;
            us015_status_t estado;
            us015_medicion_t medicion; /* usar sólo si OK */
        } sensor;
        struct {
            uint32_t u1_mm;
            uint32_t u2_mm;
        } umbrales;
    } datos;
} app_evento_t;
```

**Importante:** no copiar este `struct` literalmente sin resolver `secuencia_intento`, tamaño/alineación, independencia de headers y políticas de error. Es un mapa semántico. El tamaño real multiplicado por la profundidad de la cola determina consumo de RAM.

Una lectura correcta **no** es un comando; una lectura fallida **no** es un valor de distancia. Diferenciar tipos evita interpretar el campo incorrecto del `union`. Si el parser introduce comandos nuevos, Control debe reconocerlos explícitamente o rechazarlos.

### 16.2. `q_led`: configuración vigente, no bitácora

**[DEC]** Cola de **longitud 1**, escrita con `xQueueOverwrite` desde Control. La razón es que una nueva configuración hace obsoletas a las anteriores: el LED debe reflejar **la banda vigente**, no reproducir una historia de velocidades.

Ejemplo de payload ilustrativo:

```c
typedef struct {
    bool habilitado;
    uint32_t semiciclo_ms; /* o TickType_t; definir antes de codificar */
} led_config_t;
```

**Invariantes:**

- `q_led` se crea con longitud exactamente 1 si se usa `xQueueOverwrite`.
- Control publica OFF inicial o la tarea LED empieza en OFF por contrato; comprobar qué ocurre si la tarea arranca antes de Control.
- Control recalcula al llegar medición **válida** y al aplicar nuevos umbrales. No recalcula a partir de una lectura **fallida**.
- Si Control produce varios cambios muy juntos, la tarea LED recibe la **última configuración** disponible. Eso es deliberado; no representa pérdida de datos críticos.

### 16.3. Modelo de estado de Control

**[DEC] Dividir conceptualmente en tres dimensiones distintas:**

1. **Última lectura válida**: flag `hay_valida`, distancia en mm, instante, origen y metadatos si corresponde. Persiste aun si los intentos posteriores fallan.
2. **Último intento**: origen, resultado (`US015_OK` o error), identificador y tick. Representa qué pasó en la operación más reciente según la política de orden ratificada.
3. **Configuración vigente**: umbrales y banda calculada; la fase instantánea del LED **no pertenece** a Control.

Esto evita responder erróneamente a `GET_STATUS` diciendo «sensor OK» porque alguna vez midió, o «distancia=0» porque el último intento falló. `hay_valida=false` es un estado legítimo de arranque.

**Ejemplos semánticos:**

| Historial | Última válida | Último intento | LED esperado |
|---|---|---|---|
| Inicio, sin lecturas | No existe | Ninguno | OFF |
| Éxito a 350 mm | 350 mm | OK | Banda de 350 mm |
| Después, SIN_ECO | Sigue 350 mm | SIN_ECO | Misma banda |
| Luego, éxito a 750 mm | 750 mm | OK | Nueva banda |
| SET_THRESH aceptado | Sigue 750 mm | Conserva resultado previo | Se recalcula con nuevos U1/U2 |
| GET_STATUS | No cambia | No cambia | No cambia |

**[DEC]** Control modifica U1 y U2 **en una sola transición lógica** al procesar un evento. No publicar primero uno y después el otro. Como hay un único escritor, no es necesario introducir un mutex adicional para protegerlos entre tareas si ninguna otra los escribe directamente.

### 16.4. Identificación de intentos y orden de eventos

Este fue uno de los problemas de diseño más sutiles de nuestra discusión. **No está resuelto en el driver actual.**

- El campo `numero` de `us015_medicion_t` se incrementa cuando ocurre **TRIG real** y sólo es visible al llamador si `us015_leer()` devuelve `US015_OK`.
- Un error por mutex ocupado, ECHO alto o fallo inicial no genera necesariamente un número utilizable en App.
- Dos tareas pueden aceptar solicitudes en un orden y terminar en otro; además, el mutex crea un orden de acceso al hardware distinto del orden de pulsación/activación.

**[DEC]** No debe llegar un resultado atrasado que sobrescriba injustificadamente un resultado que la política de Control considera más reciente. **[PEND]** Definir si «último intento» significa: (a) último solicitado, (b) último admitido por el sensor, (c) último finalizado, o (d) último recibido en Control.

**[PROP]** La solución de menor intervención podría consistir en crear un contador de orden del lado App, protegido por una sección crítica mínima o primitiva atómica, y asignarlo cuando se admite una solicitud. Otra alternativa sería ampliar el contrato del driver de manera acotada para devolver metadatos también ante error. **Codex debe argumentar el punto de asignación, el comportamiento con wrap de `uint32_t` y el tratamiento de solicitudes que nunca tomaron el mutex.** No modificar el algoritmo de ECHO para resolver un problema de orden de eventos.

**Ejemplo de carrera:** Periódica comienza a t=3000 y Botón recibe pulsación a t=3010. Botón tiene prioridad 3, pero no debe cancelar la transacción que ya tiene el mutex. La lectura de Botón se ejecutará después, si la espera alcanza, y el orden de llegada de eventos dependerá de los desbloqueos y de la cola. El estado debe seguir una regla determinista, documentada y testeada.

### 16.5. Protocolo UART: separación entre funciones acordadas y sintaxis pendiente

**[DEC] Funciones definitivas mínimas:**

- Notificación automática de una **medición válida**, con origen Periódica/Botón.
- Comunicación de **errores de adquisición** de forma controlada, diferenciándolos de una distancia.
- Comando **consultar estado** sin disparar US-015.
- Comando **ajustar umbrales** con validación de rango y orden.
- Respuesta de confirmación, rechazo por sintaxis y rechazo por semántica.
- Detección de línea incompleta, demasiado larga, con discontinuidad de RX o comando desconocido.

**[PROP] Gramática de trabajo para validar con el puente:**

```text
GET_STATUS\n
SET_THRESH,<U1_mm>,<U2_mm>\n
MEAS,<seq>,<mm>,<PERIODICA|BOTON>\n
STATUS,<campos-a-confirmar>\n
ACK,<campos-a-confirmar>\n
ERR,<codigo>,<contexto-opcional>\n
```

**No hay que afirmar que este texto ya constituye una gramática cerrada.** En particular faltan reglas para el número de campos, límites numéricos, CRLF versus LF transmitido, rechazo de negativos, ceros a la izquierda, espacios, respuestas bajo congestión y truncamiento de `snprintf`.

**[PROP] Formato ASCII con `\n` como fin de línea y aceptación de `\r\n` en entrada.** El parser puede reutilizar la idea del `serial_prueba.c` probado, pero debe revisarse al adaptar su timeout y comandos. El código de prueba actual tiene `SERIAL_LINEA_MAX=63`, `SERIAL_ENTRE_BYTES_MS=1000`; el plan final había propuesto **64 caracteres** y **200 ms** respectivamente. **Esto es una diferencia explícita entre estado existente y propuesta**, no una constante ya implementada.

**Regla de seguridad de serialización:** cualquier trama construida debe tener longitud real `1..UART_TX_MAX`, comprobada antes de `uart_enviar`. Una llamada `snprintf` que devuelve `n >= capacidad` indica truncamiento: **no transmitir el texto truncado como trama válida**.

### 16.6. Parser RX como máquina de estados

**[DEC]** El parser vive en UART RX, no en una ISR; una línea bien formada se transforma en **comando tipado** antes de llegar a Control.

Estados conceptuales:

1. **RECIBIENDO**: acumula caracteres permitidos hasta `\n` o `\r\n`.
2. **DESCARTANDO**: después de pérdida de byte, carácter inválido o exceso de longitud, ignora los restantes hasta delimitador válido; evita ejecutar un sufijo como nuevo comando.
3. **INCOMPLETA**: si ya se inició una línea y excede tiempo entre bytes, marcar fallo y tratar el resto según política acordada (el helper actual pasa a descartar hasta delimitador).
4. **LISTA**: sólo cuando existe un terminador íntegro, validar comando y publicar en `q_eventos`.

**Ejemplos obligatorios de prueba:**

```text
GET_STA + TUS\n         -> un único GET_STATUS
SET_THRESH,200,600\r\n -> comando válido
SET_THRESH,600,200\n  -> sintaxis numérica válida; semántica inválida
GET_STATUS [pérdida RX] \n -> descartar, NO ejecutar
GET_STATUS sin terminador -> no ejecutar
SET_THRESH,ABC,600\n   -> error de sintaxis
línea de > límite        -> error, descartar hasta separador
comando desconocido      -> ERR, sin modificar estado
```

**[PEND]** Elegir el tratamiento de un separador CR aislado según la convención de la segunda placa; el parser de prueba actual acepta CR o LF como terminador y suprime LF inmediatamente posterior. Evitar modificarlo sin comprender esa conducta.

### 16.7. Backpressure: qué pasa cuando una cola se llena

**[PEND]** La política exacta no se cerró, pero **no puede quedar tácita**:

| Recurso | Posible saturación | Política que debe decidirse |
|---|---|---|
| `q_eventos` | Botón y Periódica producen mientras Control está ocupado | Espera acotada, descarte con diagnóstico o reintento; determinar trazabilidad |
| `q_led` | Varias mediciones/comandos antes de que LED despierte | **Resuelto [DEC]:** sobrescribir la configuración antigua |
| UART RX privada | Explosión de bytes o parser más lento que fuente | Driver señala discontinuidad; descartar línea incompleta |
| UART TX privada | Control genera tramas más rápido que su consumo | `uart_enviar` retorna error de cola; contabilizar y no fingir transmisión |
| ECHO privada | Notificación tardía o repetida | Driver limpia la cola antes/después de cada transacción; mutex impide superposición |
| Botón semáforo privado | Rebotes/flancos agrupados | Semáforo binario y antirrebote; no guardar historial |

**Regla general [DEC]:** el error de cola llena no debe bloquear indefinidamente el sistema. Una fila de eventos FIFO tiene semántica distinta de un buzón de configuración que admite overwrite. Cualquier política de descarte debe quedar registrada en pruebas y documentación.

## 17. Análisis minucioso de FreeRTOS, temporización, concurrencia y fallas

### 17.1. ¿Qué se ejecuta como tarea, qué se ejecuta como función y qué se ejecuta como ISR?

**[DEC] Una tarea es un hilo planificable con pila y prioridad; un driver no necesita ser una tarea.** Ésta fue una de las distinciones fundamentales al diseñar el obligatorio.

- **Tarea Periódica:** despierta en su calendario, llama a una función ordinaria `us015_leer()` y queda bloqueada dentro del driver si espera mutex o eco. Al volver, empaqueta un evento.
- **Tarea Botón:** se bloquea en una función ordinaria `boton_esperar_pulsacion()`. Ésta internamente utiliza un semáforo avisado por ISR. Al confirmar la pulsación, la *misma tarea* solicita `us015_leer()`.
- **Tarea UART TX:** es la única tarea que consume tramas, pero el protocolo físico y las llamadas HAL permanecen en el driver y su port.
- **ISR del ECHO:** reconoce/entrega una captura mediante primitiva de FreeRTOS para ISR. No crea tareas ni calcula bandas del LED.
- **ISR del botón:** avisa de un flanco. No lee distancia y no aplica retardo de antirrebote.
- **ISR de UART:** recibe bytes o confirma fin de transmisión; no contiene `strcmp`, `snprintf`, parser ni cambios de umbrales.

**Consecuencia:** cuando una tarea llama a un driver bloqueante, el scheduler sigue pudiendo ejecutar otras tareas listas. La pila y la prioridad que usa el driver son, en ese momento, las de su llamador. Agregar un `.c` de driver no agrega una tarea.

### 17.2. Semáforo binario, mutex y cola: elección justificada

| Mecanismo | Qué representa | Quién toma/recibe | Quién da/envía | Particularidad |
|---|---|---|---|---|
| Semáforo binario del botón | Ha ocurrido un cambio físico | Función llamada por tarea Botón | EXTI con `xSemaphoreGiveFromISR` | Puede agrupar varios flancos; no conserva historia |
| Mutex del botón | Exclusividad en la API bloqueante | Consumidor de `boton_esperar_pulsacion` | El mismo consumidor | Se usa por coherencia del estado del driver |
| Mutex US-015 | Propiedad exclusiva de la transacción física | Periódica o Botón mediante `us015_leer` | La misma tarea al salir de `us015_leer` | Admite herencia de prioridad; **no se da desde ISR** |
| Cola ECHO | Resultado de la captura en curso | Driver dentro de `us015_leer` | ISR/port US-015 | Elemento `port_eco_t`; longitud 1 |
| Cola UART RX | Secuencia de bytes recibidos | Tarea RX mediante driver | ISR/port UART | Detecta discontinuidad para descartar líneas corruptas |
| Cola UART TX | Tramas completas pendientes | Una tarea TX a través del driver | Control y productores autorizados | Evita mezcla física de transmisiones |
| `q_eventos` | Medidas, errores y comandos tipados | Control | Periódica, Botón, UART RX | FIFO: cada evento tiene significado propio |
| `q_led` | Última orden de parpadeo | LED | Control | Longitud 1; `xQueueOverwrite` |

**Diferencias conceptuales que debemos defender:**

- `xSemaphoreTake` sobre un binario representa **esperar una señal disponible**, no adquirir «propiedad» de un evento pasado. `xSemaphoreGive` lo marca disponible hasta el próximo take, con capacidad 1.
- `xSemaphoreTake` sobre un mutex representa **adquirir propiedad exclusiva**. El mutex debe liberarlo la tarea propietaria; FreeRTOS puede aplicar **herencia temporal de prioridad**.
- Un semáforo contador podría representar varios eventos pendientes, pero se decidió no usarlo para acumular pulsaciones porque requeriría definir qué hacer con ellas cuando el sensor todavía está ocupado.
- Una cola **transporta datos por valor** cuando se usa `xQueueSend`: receptor y productor no necesitan conservar un puntero a una variable local.
- `xQueueOverwrite` **no** reemplaza una cola FIFO de varios elementos: sólo se usa en `q_led` con longitud 1.
- Una notificación directa a tarea también sería posible para algunos avisos; **no sustituimos los mecanismos de drivers ya implementados** sólo por preferencia estilística.

### 17.3. Prioridades definitivas de aplicación y por qué

**[DEC] Prioridades acordadas para el firmware final:**

```text
Prioridad FreeRTOS +3  Tarea Botón
Prioridad FreeRTOS +2  Tarea Periódica
Prioridad FreeRTOS +2  Tarea LED
Prioridad FreeRTOS +1  Tarea Control
Prioridad FreeRTOS +1  Tarea UART RX
Prioridad FreeRTOS +1  Tarea UART TX
Prioridad FreeRTOS  0  Idle
```

**Motivaciones:**

1. **Botón +3:** respuesta rápida cuando el driver detecta una pulsación estable. «Inmediata» significa que no espera a la próxima medición periódica, pero **no cancela una medición que ya tiene el mutex ni evita el tiempo físico del sensor**.
2. **Periódica +2:** frecuencia temporal estable para iniciar adquisiciones, sin que las actividades de estado y UART la retrasen innecesariamente.
3. **LED +2:** conservar la regularidad visual de la conmutación sin exigir prioridad por encima de Botón.
4. **Control +1:** procesa eventos sin una carga de cómputo pesada. Su prioridad menor obliga a que las colas tengan tamaño, tiempos de servicio y política de saturación adecuados.
5. **RX y TX +1:** tareas bloqueantes que deben realizar trabajo corto y ceder CPU. RX no se ejecuta por cada bit recibido; la ISR deposita bytes. **No equivale a garantía de cero pérdidas** bajo cualquier ráfaga UART.

**Esta distribución sustituye las propuestas antiguas de 17/10**, que priorizaban Periódica/Botón en +3, Control/RX/TX en +2 y LED +1. No afirmar que la nueva tabla está ya codificada: en el ZIP los ensayos aún utilizan otras prioridades y TX se crea en el driver. Codex debe efectuar y verificar los cambios.

**[PEND] Validación experimental de esta tabla:** medir continuidad RX, atraso de Control y jitter del LED. Sólo si se observan problemas reales plantear ajustes, documentados y aprobados por el equipo. No permitir que Codex «optimice» prioridades por su cuenta.

### 17.4. Herencia de prioridad: qué resuelve y qué no

Supongamos que Periódica (+2) está leyendo el sensor y mantiene su mutex. En ese instante Botón (+3) confirma una pulsación y trata de adquirirlo:

1. Botón entra en estado **Blocked**, porque el mutex está ocupado.
2. El mutex de FreeRTOS puede elevar **temporalmente** la prioridad efectiva de Periódica mientras ésta sea su propietaria y Botón de mayor prioridad espere por él.
3. Periódica puede finalizar su transacción y liberar el mutex sin quedar innecesariamente postergada por tareas intermedias.
4. Botón adquiere el mutex y realiza la siguiente medición, siempre sujeto a la separación física mínima de TRIG.
5. La prioridad efectiva de Periódica vuelve a la que corresponda cuando se libera la propiedad del mutex.

**Lo que no hace:** no transmite una medición a Botón, no pone a las dos tareas a medir al mismo tiempo, no obliga a que Periódica acabe antes del timeout de Botón, no anula errores de hardware y no convierte una señal EXTI en «lectura instantánea».

### 17.5. Estados Ready, Running y Blocked en el funcionamiento real

- **Blocked**: `xQueueReceive`, `xSemaphoreTake`, `vTaskDelayUntil` o espera del driver. No gasta CPU ejecutando un while vacío.
- **Ready**: un evento/timeout liberó la tarea, pero puede haber otra de mayor prioridad usando el CPU.
- **Running**: la tarea usa el procesador y puede ser preemptada por una tarea de prioridad superior que quede Ready.
- **Suspended**: no es el estado operativo normal de las seis tareas en esta arquitectura.

**[OBS]** FreeRTOS del proyecto configura `configUSE_PREEMPTION = 1`; no planificamos implementarlo como sistema puramente cooperativo. Una tarea que recorre un bucle sin bloquearse podría monopolizar a otras de igual/menor prioridad; por eso **cada bucle de tarea debe tener una espera o una carga de trabajo finita y acotada**.

### 17.6. ISR y prioridades NVIC: dos escalas diferentes

**Reglas técnicas verificadas en el ZIP:**

- `configMAX_PRIORITIES = 7` significa siete niveles FreeRTOS disponibles, del 0 al 6.
- `configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY = 5` implica que toda IRQ que use las APIs `...FromISR` debe situarse dentro del rango permitido en la configuración actual: prioridad NVIC numéricamente **5, 6 o 7** (con los 3 bits efectivos configurados).
- En tareas, **número mayor = mayor prioridad**. En IRQ NVIC Cortex-M, **número menor = interrupción más urgente**.
- Las IRQ de captura ECHO, EXTI y UART actualmente están planteadas/ensayadas en NVIC 5; una propuesta histórica era experimentar con UART/EXTI en 6, pero **no fue acordado como cambio necesario**.
- `portYIELD_FROM_ISR(xHigherPriorityTaskWoken)` o macro equivalente solicita conmutación al salir de la interrupción **si** se desbloqueó una tarea que la requiere; no es un cambio de contexto incondicional en toda IRQ.

**No hacer:** asignar NVIC 0–4 a una ISR que llama a `xQueueSendFromISR` o `xSemaphoreGiveFromISR`; desactivar `configASSERT` para ocultar un error; mezclar números FreeRTOS con valores de prioridades NVIC; cambiar agrupamiento sin analizar el port de FreeRTOS Cortex-M3 utilizado.

### 17.7. Línea temporal nominal y excepciones

**Calendario Periódica [DEC]:** primera llamada a US-015 al comenzar la tarea; luego `vTaskDelayUntil(&ultimo_despertar, pdMS_TO_TICKS(3000))` (o patrón equivalente correcto) para mantener una base de tiempo de 3 s. No usar `vTaskDelay(3000)` al final de cada medición porque eso acumularía el tiempo de adquisición en el intervalo.

**Ejemplo ilustrativo, sin asumir tiempos físicos exactos:**

```text
 t ≈ 0 s  Periódica intenta medir; bloquea esperando ECHO; publica evento.
 t ≈ 3 s  Próxima activación periódica; publica lectura/error.
 t ≈ 4 s  Botón estable: Botón intenta medir de inmediato, sin alterar t≈6 s.
 t ≈ 6 s  Siguiente activación periódica.
```

**Casos especiales:**

- Si Botón está usando el sensor a t=6 s, Periódica puede bloquearse en mutex y medir a continuación. El calendario deseado sigue anclado a los 3 s, no se reinicia desde el botón.
- Si una iteración de Periódica excede el período (no esperado en operación normal, pero posible ante errores), `vTaskDelayUntil` no garantiza una espera positiva: puede quedar Ready y tratar de recuperar el calendario. Debe verificarse que esto no produce una ráfaga peligrosa de intentos; el driver impone 100 ms entre TRIG.
- Si el valor del período en ticks no coincide exactamente con 3000 ms por cambio futuro de tick, documentar conversión. Actualmente tick = 1 ms.
- Si la cola de eventos está llena, la tarea debe ejecutar la política de envío acordada sin bloquear indefinidamente, para no romper su calendario.

### 17.8. Separación temporal del US-015

**[OBS]** Hay al menos cuatro escalas de tiempo distintas, que no deben mezclarse:

| Mecanismo | Escala | Responsable |
|---|---|---|
| Ancho del pulso TRIG | ≈ 50 µs | TIM3 / port |
| Ancho del eco ECHO | µs y desborde en 65,536 ms | TIM1 captura / port |
| Espera de eco y intervalo entre disparos | Máximo espera interna 100 ms; intervalo mínimo 100 ms | Driver US-015 |
| Presupuesto total por llamada | 1–1000 ms; ensayo 200 ms | App elige, driver aplica |
| Activación periódica | 3000 ms | Tarea Periódica |

**Ejemplo:** si Periódica inicia una lectura y aparece Botón, no es correcto emitir dos TRIG separados 5 ms sólo porque Botón tiene mayor prioridad. El mutex y `INTERVALO_MINIMO_MS` protegen la operación y la recuperación del sensor.

### 17.9. Errores del sensor: semántica y reacción

| Retorno de `us015_leer` | Descripción segura | Qué debe hacer App |
|---|---|---|
| `US015_OK` | Distancia válida en estructura de salida | Publicar medición con origen, actualizar caché sólo en Control |
| `US015_ERR_PARAM` | Argumentos/timeout inválidos | Registrar defecto de integración; no inventar lectura |
| `US015_ERR_STATE` | Driver no listo o scheduler no adecuado | Reportar estado de software |
| `US015_ERR_OCUPADO` | No se obtuvo mutex o se agotó presupuesto antes de completar | Evento de intento fallido; no suponer sensor desconectado |
| `US015_ERR_SIN_ECO` | No se detectó subida válida de ECHO | Señalar ausencia de información; revisar desconexión/alimentación si se prueba |
| `US015_ERR_ECO_INCOMPLETO` | Se inició eco sin completarse dentro de espera | Error temporal; no calcular distancia |
| `US015_ERR_ECHO_ALTO` | ECHO ya alto antes de disparar | No emitir TRIG, registrar condición |
| `US015_ERR_RANGO` | Pulso/desborde o distancia no aceptada en rango | No publicar `4000` como distancia medida |
| `US015_ERR_CAPTURA` | Port/captura inválida o no iniciada | Reportar fallo de adquisición |

**[DEC]** Una desconexión simulada con el slider debe provocar **algún error controlado**, típicamente ausencia de ECHO, pero no se garantiza el código exacto en todos los estados físicos. La aplicación **nunca afirma que detectó una causa eléctrica definitiva** a partir de un solo status del driver.

### 17.10. Fallos de inicialización, heap, pila y errores no recuperables

**[OBS]** Configuración FreeRTOS vigente en archivos revisados: `configTOTAL_HEAP_SIZE=12288`, 20 KiB SRAM para linker, `configCHECK_FOR_STACK_OVERFLOW=2`, malloc failed hook activo, pilas expresadas en **palabras** cuando se pasan a `xTaskCreate` en este port. Hay código de diagnóstico `app_rtos_error`, `app_heap_libre_tras_init_bytes` y contadores de UART.

**[DEC]** No asumir que 12 KiB de heap son suficientes para seis tareas por el solo hecho de que el firmware de prueba compile. Tampoco asumir que aumentar heap es gratis: SRAM incluye `.data`, `.bss`, stacks del sistema, heap y variables estáticas.

Se debe verificar:

1. Retorno de `xQueueCreate`, `xSemaphoreCreate*` y `xTaskCreate`, sin arrancar un sistema parcialmente inicializado como si fuese correcto.
2. Tamaño real de cada `app_evento_t`, multiplicado por longitud de `q_eventos`.
3. Tamaño real de cada elemento UART TX (longitud + `UART_TX_MAX`, con padding), más estructura de control de cola.
4. Suma de **pilas** de las seis tareas; `256` en `xTaskCreate` **no significa 256 bytes**, sino unidades `StackType_t`.
5. `xPortGetFreeHeapSize` al finalizar init y `xPortGetMinimumEverFreeHeapSize` tras una prueba de carga.
6. `uxTaskGetStackHighWaterMark` por tarea (pila mínima libre en palabras). Una pila que no desborda en una prueba corta no necesariamente tiene margen suficiente.
7. Tamaño final de Flash/RAM según `.map` y `size` del ELF generado; **no ampliar linker a 256 KiB** sólo por una lectura de identificación del ST-Link.
8. Hooks de desbordamiento y de fallo malloc; el firmware debe dejar diagnóstico y comportamiento determinista.

**[PEND]** Tamaños concretos de pila y profundidad de `q_eventos`. Codex debe proponerlos desde las estructuras reales, justificar el presupuesto y medirlos. No fijar números ornamentales en este documento.

### 17.11. Condiciones de carrera y casos de prueba específicos

**Carrera A: dos adquisiciones simultáneas.** Botón y Periódica llaman `us015_leer` en instantes cercanos. El mutex debe garantizar una sola transacción; probar que el segundo acceso espera y no se produce superposición de TRIG.

**Carrera B: ECHO tardío de un intento fallido.** El driver cancela captura y limpia cola al cerrar; una señal vieja no debe completar una lectura nueva. Confirmar con tests existentes y montaje si se investiga.

**Carrera C: cambio de umbrales con una medición entrando.** Ambos eventos entran a `q_eventos`. Control los procesa en un orden concreto; tras cada procesamiento la banda debe ser consistente con **una versión completa** de umbrales.

**Carrera D: error de adquisición después de éxito.** El error actualiza «último intento» pero no cambia el último valor válido ni la banda. No ejecutar `xQueueOverwrite(q_led, OFF)` por el mero hecho de no haber ECHO.

**Carrera E: configuración LED recibida justo cuando vence toggle.** La tarea debe escoger una política determinista (cambio inmediato de fase o continuar fase); ambas pueden ser válidas si están descritas y no generan busy waiting.

**Carrera F: RX pierde bytes en medio de SET_THRESH.** Detectar discontinuidad y descartar resto de línea; no aplicar accidentalmente un comando truncado que casualmente tenga dos números válidos.

**Carrera G: RX y Control generan mensajes simultáneos.** Ambos deben entrar a una **sola cola TX** de tramas completas; no mezclar caracteres en el periférico. La cola limita el orden a **orden de encolado**, no a orden ideal según prioridad.

**Carrera H: UART TX se interrumpe por error y RX sigue habilitada.** Evitar un abort total del periférico que inutilice la recepción. El port actual ya intenta cancelar únicamente TX.

**Carrera I: botón presionado y mantenido.** Debe producir **un** evento admitido mientras permanezca apretado, no lecturas repetidas. Tras una liberación estable, otra presión puede producir otro evento.

**Carrera J: recepción UART mientras está el sensor esperando eco.** La tarea de adquisición estará bloqueada gran parte del tiempo; UART RX debe seguir acumulando bytes y procesándolos. La prueba debe incluir tráfico en paralelo con mediciones, no sólo UART aislada.

## 18. Plataforma, cableado, alimentación y herramientas

### 18.1. Mapeo eléctrico consolidado

| Recurso | Pin STM32 | Señal/configuración | Restricción práctica |
|---|---|---|---|
| Sensor TRIG | PA6 / TIM3_CH1 | Pulso por hardware | No conducir TIM3 continuamente como PWM |
| Sensor ECHO | PA10 / TIM1_CH3 | Input Capture | ECHO del módulo 5 V debe acondicionarse a 3,3 V |
| LED externo | PB12 | Salida activo alto | PB12 → 330 Ω → ánodo LED; cátodo → GND |
| Pulsador | PB13 | Entrada pull-up/EXTI13 ambos flancos | Pulsador entre PB13 y GND |
| UART STM32 TX | PA2 / USART2_TX | 9600 baudios, 8N1 | A RX de la segunda placa |
| UART STM32 RX | PA3 / USART2_RX | 9600 baudios, 8N1 | Desde TX de la segunda placa |
| Depuración | PA13 / PA14 | SWDIO / SWCLK | Reservar SWD para ST-Link |
| Sensor VCC | 5 V | US-015 | Confirmar alimentación verdadera del módulo |
| MCU VCC | 3,3 V | Blue Pill | No confundir 3V3 con el pin marcado 5V |

**[OBS] Montaje descrito** del ECHO: `ECHO → contacto del slider → COM → resistencia 10 kΩ → nodo PA10`; desde ese nodo, `18 kΩ → GND`. El otro contacto del slider se deja libre para simular ausencia de señal. La fracción ideal es `18/(10+18) ≈ 0,643`, por lo que un ECHO de 5 V se reduce aproximadamente a 3,21 V. **La continuidad exacta del slider depende de su posición y cableado real; comprobar con multímetro si hay duda.** No conectar directamente un ECHO de 5 V al pin sin considerar límites eléctricos del MCU.

**[OBS] Pulsadores de dos/cuatro patas:** para el montaje elegido importa conectar **los contactos que se cierran al presionar**, no confundir pares internos permanentemente conectados en pulsadores de cuatro terminales. El diseño lógico elegido utiliza un solo botón en PB13.

### 18.2. Segunda placa y UART

**[OBS]** La segunda placa probada/documentada es **NodeMCU ESP8266**, no Arduino Uno aunque la consigna genérica y algún mensaje antiguo mencionaran otra placa. Puente:

```text
STM32 PA2 / USART2 TX  ------>  NodeMCU D5 / RX del puente
STM32 PA3 / USART2 RX  <------  NodeMCU D6 / TX del puente
STM32 GND              -------- NodeMCU GND

STM32 ↔ NodeMCU: 9600, 8N1, lógica 3,3 V
NodeMCU ↔ PC USB: monitor serial 115200 (según sketch del puente)
```

- D5/D6 son nombres **del firmware del puente**, no necesariamente los pines hardware UART0 del ESP8266: revisar sketch actual antes de recablear.
- No alimentar una placa apagada por una línea UART de otra placa encendida. Hubo observación previa de **LED tenue** compatible con alimentación parásita; es una hipótesis documentada, no un diagnóstico definitivamente comprobado.
- GND común obligatorio para referenciar niveles UART, ambas placas correctamente alimentadas.
- No cambiar la velocidad 9600/8N1 del STM32 sin modificar y comprobar simultáneamente ambos extremos.
- El enlace existente mostró al menos mensajes correctos (`PONG`) y eventos `ERR PERDIDA_RX`; no decir que el protocolo final esté validado todavía.

### 18.3. Timers y clocks

- HSI de **8 MHz**, sin PLL, según configuración revisada.
- TIM1 y TIM3 con prescaler apropiado para ticks de **1 µs**; el contador de 16 bits tiene ventana **65,536 ms** antes de wrap.
- TIM3 genera TRIG en modo de pulso único / PWM2/OPM según port vigente; revisar código y `.ioc` como conjunto si se altera.
- TIM1 captura ancho de ECHO con cambios de flanco controlados por el port.
- TIM4 se usa para base temporal HAL, SysTick para FreeRTOS según la configuración revisada; no sustituir arbitrariamente.
- El sistema tiene precauciones específicas sobre NVIC con **3 bits**, por lo que tocar agrupamiento por automatismo de CubeMX puede dejar inválidas las llamadas `FromISR`.

### 18.4. PC de desarrollo, OpenOCD y perfil GDB

**[OBS] Confirmado por el usuario en esta PC:**

| Componente | Estado |
|---|---|
| Carpeta clonada | `C:\Dev\Obligatorio` |
| Rama de trabajo inicial | `feature/arquitectura-freertos` (comprobar antes de editar) |
| VS Code + extensión Codex | Funcionales, Codex leyó repo sin modificar |
| STM32CubeIDE 1.19.0 | Compilación de Debug confirmada |
| Git for Windows | Instalado y funcionando |
| ST-Link V2 | Detectado como `STLINK V2J46S7` en prueba OpenOCD |
| Tensión de destino reportada | ~3,267 V, no una medición de fuente de 5 V |
| MCU reportada | Cortex-M3 r2p0; SWD respondió correctamente |
| OpenOCD | `start_openocd.bat`, servidor GDB en `127.0.0.1:3333` |
| Debug en CubeIDE | Confirmado funcional por el usuario |

**Regla de operación:** no abrir dos procesos OpenOCD que compitan por el mismo ST-Link. Mantener terminal servidor activa durante depuración externa. El perfil `.launch` de esta PC y `tool_paths.txt` no se versionan; el `.example` y BAT sí. El perfil configura imagen/símbolos `Debug/Obligatorio.elf`, GDB de la instalación local y ejecuta `monitor reset halt` antes/después de cargar; verificar en CubeIDE que imagen/código cargados coincidan y reanudar con F8. **Compilar y depurar la aplicación de prueba no verifica todavía la aplicación final.**

## 19. Plan de implementación por archivos, integración y pruebas

### 19.1. Estado inicial que debe confirmar Codex antes de cambiarlo

Los siguientes archivos se observaron en el ZIP revisado y deben encontrarse en la rama local o Codex debe describir su reemplazo:

```text
Proyecto/
  App/
    Inc/app.h
    Inc/app_pruebas_config.h
    Inc/serial_prueba.h
    Src/app.c
    Src/app_prueba_led.c
    Src/app_prueba_sensor.c
    Src/app_prueba_boton.c
    Src/app_prueba_uart.c
    Src/serial_prueba.c
  Drivers/
    led/{Inc,Src}/...
    boton/{Inc,Src}/...
    us015/{Inc,Src}/...
    uart/{Inc,Src}/...
Core/
  Src/main.c
  Inc/FreeRTOSConfig.h
AGENTS.md
CONTINUAR.md
SINCRONIZAR.md
tools/openocd/
docs/pruebas/
```

**[OBS]** El modo actualmente seleccionado en el ZIP es `APP_PRUEBA_TODO_UART`. `app.c` crea tareas de ensayo mediante `xTaskCreate`; el driver UART crea su propia TX. **[DEC]** Las tareas de ensayo no deben ejecutarse en paralelo con las tareas de aplicación definitiva cuando compiten por el mismo botón/sensor/UART. Conservar código y pruebas existentes como referencia, pero seleccionar explícitamente el modo final.

**[OBS] Precisión de arranque:** `Core/Src/main.c` del ZIP **sí crea un `defaultTask` de CMSIS** antes de llamar `app_init` en `USER CODE BEGIN RTOS_THREADS`. Aunque la documentación histórica menciona «defaultTask eliminado», el archivo inspeccionado contiene esa creación. Codex debe decidir si mantener una tarea ociosa inocua o retirarla de forma controlada **sin regenerar IOC ni asumir que ya no existe**. La prioridad +0 / normal y memoria que consume deben comprobarse. Esta diferencia merece atención especial porque el resumen de etapas anterior no la reflejaba totalmente.

### 19.2. Cambios sugeridos por módulo — no son órdenes de editar sin inspección

**Etapa A: Periódica → Control → LED.**

- [PROP] Definir tipos compartidos de eventos y estado en un header de `Proyecto/App/Inc` (por ejemplo `app_eventos.h`) y mantener privados los tipos internos de drivers.
- [PROP] Crear/editar archivos de tareas independientes (`tarea_periodica.c`, `tarea_control.c`, `tarea_led.c`, o estructura compacta equivalente) para facilitar lectura y defensa.
- [DEC] Crear `q_eventos`, `q_led`, estado inicial y tareas **desde App**, no drivers.
- [DEC] Usar driver US-015 vigente y API LED; no introducir nuevas llamadas HAL en App.
- [DEC] Separar pruebas y aplicación final por selección de modo comprensible y reproducible.
- [PEND] Resolver identificadores de intento antes de afirmar que un error atrasado puede descartarse de manera correcta.

**Etapa B: Botón.**

- [DEC] Crear una tarea con prioridad +3; consumir `boton_esperar_pulsacion` y, al obtener `BOTON_OK`, llamar `us015_leer` con presupuesto acotado.
- [DEC] Publicar resultado con origen BOTON en la misma `q_eventos`.
- [DEC] No agregar cola de pulsaciones históricas ni tocar la ISR salvo que una prueba evidencie un defecto concreto.
- [DEC] El período de Periódica permanece independiente de lecturas por botón.

**Etapa C: UART final.**

- [DEC] Quitar `xTaskCreate` de `uart_init` y crear TX desde App.
- [DEC] Exponer función de driver de una trama; conservar la cola TX, el buffer y el semáforo en driver.
- [DEC] Crear UART RX con parser de líneas, comandos tipados a `q_eventos` y errores sintácticos a TX.
- [DEC] Control responde consultas y aplica configuración, **sin leer sensor desde `GET_STATUS`**.
- [PEND] Ratificar tramas y pruebas con sketch NodeMCU vigente.

**Etapa D: diagnóstico y entrega.**

- [DEC] Medir pila/heap, UART, colas y funcionamiento con la desconexión simulada.
- [DEC] Capturar evidencias reproducibles de cambios de frecuencia por rangos y por configuración UART.
- [DEC] Actualizar documentación breve de entrega con lo **realmente implementado**, no copiar una especificación de intención como si fuese informe final.

### 19.3. Secuencia por cambio mínimo reversible

Cada modificación debe tener la siguiente unidad de control:

1. **Estado inicial:** `git status`, nombre de rama y último commit; no sobrescribir cambios de tu compañero.
2. **Propuesta:** Codex lista archivos a modificar, APIs existentes afectadas y riesgo principal.
3. **Autorización:** equipo acepta el bloque concreto; no usar un prompt de lectura como autorización para reescribir todo.
4. **Edición limitada:** cambiar módulos mínimos. Preservar `.ioc`, pinout, temporizadores y HAL generado salvo necesidad justificada.
5. **Comprobación estática:** revisar `git diff`, warnings, nuevas dependencias HAL en App, usos `FromISR` y tareas duplicadas.
6. **Build:** en CubeIDE, guardar, refrescar proyecto, compilar Debug; confirmar 0 errores y explicar warnings nuevos.
7. **Placa:** iniciar servidor OpenOCD y Debug cuando el usuario lo autorice, reanudar y hacer la prueba física correspondiente.
8. **Registro:** indicar exactamente qué se observó, qué no se probó y si el firmware cambió de modo.
9. **Versión:** commit pequeño con descripción; push solamente bajo coordinación del equipo.

**Prioridad temporal del proyecto:** la fecha de entrega cercana recomienda conseguir pronto un circuito **Periódica+Control+LED** funcional; después Botón y UART. Eso no justifica sacrificar la detección de errores ni volver a escribir los cuatro drivers que ya funcionan.

### 19.4. Plan de pruebas funcionales observables

| Caso | Estímulo | Resultado esperado | Mecanismo que demuestra |
|---|---|---|---|
| T01 | Reset de placa con sensor conectado | LED OFF hasta primer OK; primera lectura al iniciar | Inicio y estado sin lectura |
| T02 | Mantener objeto a distancia fija por 12–15 s | Lecturas periódicas espaciadas ~3 s, sin deriva acumulada | `vTaskDelayUntil` |
| T03 | Objeto en banda 1 | Patrón LED correspondiente | Control por rangos |
| T04 | Objeto exactamente en U1 | Aplicar banda 2 según `U1 <= d` | Comparadores sin ambigüedad |
| T05 | Objeto exactamente en U2 | Aplicar banda 3 según `U2 <= d` | Segundo límite |
| T06 | Presión estable entre dos períodos | Lectura adicional, siguiente activación periódica no se reinicia | EXTI + tarea Botón |
| T07 | Mantener botón presionado | Una lectura por presión estable; no repetición continua | Antirrebote y borde lógico |
| T08 | Presionar mientras Periódica usa sensor | No hay TRIG simultáneos; espera o error acotado | Mutex y timeout |
| T09 | Slider abierto antes de medir | Error de sensor, aplicación y scheduler siguen vivos | Timeout/ausencia ECHO |
| T10 | Slider abierto tras un éxito | Conservar última distancia y frecuencia, actualizar último intento | Separación último válido/último intento |
| T11 | Slider cerrado nuevamente | La siguiente lectura válida recupera estado y banda | Recuperación sin reset RCC |
| T12 | UART GET_STATUS | Respuesta sin nuevo TRIG | Caché de Control |
| T13 | UART SET_THRESH válido | ACK; recomputar banda aun sin nueva medición | Escritura única de estado |
| T14 | UART SET_THRESH con U1>=U2 | ERR; ningún umbral cambia | Validación semántica |
| T15 | UART línea incompleta | Timeout/error; no aplicar nada | Parser bloqueante, timeout |
| T16 | UART pérdida de bytes | `discontinuidad`, descartar línea hasta delimitador | Cola RX, integridad |
| T17 | Comandos + mediciones simultáneos | Respuestas/telemetría completas, sin caracteres intercalados | Cola TX, consumidor único |
| T18 | Saturación inducida de `q_eventos` | Comportamiento definido, diagnóstico visible, sin bloqueo infinito | Gestión de congestión |
| T19 | Varios cambios rápidos de umbral | LED representa sólo la última configuración | `q_led` longitud 1 |
| T20 | Ejecutar >=1 min bajo carga | Sin overflow, sin fuga evidente de heap, sin pérdida irrecuperable de UART | Margen temporal y memoria |

**Indicadores a registrar en cada prueba:** versión Git/commit, fecha y placa, montaje, modo del firmware, estímulo exacto, comportamiento observado, códigos de error, heap mínimo y margen de pila cuando proceda. Escribir **“pendiente de prueba”** si sólo se verificó compilación o lectura de fuentes.

### 19.5. Pruebas de unidad y revisión que ya existen

**[OBS]** El repositorio incluye pruebas de drivers y tests de puertos en `tests/` y un archivo `docs/pruebas/15-sensor-simple.md` que reporta ensayos de software de la versión simplificada del sensor, con build de 0 errores/advertencias en ese momento. Estos registros son evidencia de **aquella revisión**, no evidencia automática del código nuevo que implementará Codex. Tras refactor UART es importante actualizar tests que asuman que `uart_init()` crea una tarea.

**[OBS]** Algunos tests de ports imponían históricamente una prohibición rígida de `main.h`. La aclaración docente de 17/10 permite una política por módulo (UART puede mantener definiciones de IOC en `main.h`, mientras que LED usa macros privados del port). Ajustar tests de dependencias **sólo si un cambio real lo requiere** y documentar el motivo; nunca debilitar indiscriminadamente el control de capas.

### 19.6. Criterios de aceptación por fase

**Etapa A aprobada cuando:** tres tareas definitivas creadas por App; LED arranca OFF; mediciones cada 3 s; clasificación en tres bandas con límites correctos; fallo US-015 no borra última válida; sin `HAL_Delay` ni UART de prueba compitiendo por recursos; build + placa confirmados.

**Etapa B aprobada cuando:** Botón conmuta de Blocked a Ready tras EXTI; pulsación estable añade lectura; mismo mutex protege ambas tareas; no duplica adquisiciones mientras se mantiene apretado; calendario Periódica no se altera; prueba concurrente reproducible.

**Etapa C aprobada cuando:** UART TX se crea sólo en App; RX parsea fuera de ISR; comandos de estado/configuración funcionan; tramas de dos productores no se mezclan; saturaciones/errores no traban sensor/LED; segunda placa confirma intercambio bidireccional.

**Entrega aprobada cuando:** cumplimiento R01–R21 respaldado por evidencia o limitaciones declaradas, código fuente compilable, diagramas y protocolo consistentes, memoria revisada, documentación presentada en formato requerido y equipo capaz de explicar cada mecanismo.

## 20. Defensa técnica: razonamientos que todos deben poder explicar

### 20.1. Por qué seis tareas y no una por periférico de manera automática

**[DEC]** El número de tareas surge de los **ritmos y responsabilidades de negocio**: Periódica define calendario, Botón define evento inmediato, Control centraliza estado, LED controla su tiempo, RX interpreta comandos y TX serializa tramas. Los cuatro drivers **no necesitan** cuatro tareas propias porque sus funciones se ejecutan en el contexto del llamador y/o reaccionan a ISR. Si el docente pregunta por sobrecarga, explicar que seis pilas cuestan RAM y que hay que medirlo; seis tareas son un **diseño elegido**, no un mínimo literal de la consigna.

### 20.2. Por qué el sensor usa mutex y no semáforo binario

Una sola transacción US-015 puede estar activa; **la tarea que adquiere el mutex debe liberarlo** al concluir. La propiedad y la herencia de prioridad son ventajas del mutex. Un semáforo binario no comunica identidad del propietario y puede ser apropiado para avisos ISR→tarea, como ECHO o botón, pero es conceptualmente distinto de proteger un recurso exclusivo. El driver usa además una **cola de resultado ECHO** porque necesita entregar `pulso_us` y estado, no sólo anunciar «ocurrió algo».

### 20.3. Por qué no hacemos la medición dentro de la ISR

La ISR debe ser corta y determinista. `us015_leer` puede esperar un mutex, temporización mínima de 100 ms y un ECHO de hasta 100 ms; esas esperas no son apropiadas dentro de una interrupción. La ISR sólo avisa, usando APIs `FromISR`. La tarea bloquea sin consumir CPU hasta que haya datos o venza el presupuesto.

### 20.4. Por qué `vTaskDelayUntil` y no `vTaskDelay`

Una tarea con `vTaskDelay(3000)` después de tardar 150 ms en medir arrancaría el siguiente período aproximadamente a los 3150 ms; repetiría ese retraso cada ciclo. `vTaskDelayUntil` usa la referencia del **último despertar**, preservando activaciones nominales de 3 s, salvo demoras reales por prioridad y recursos compartidos. La medición disparada por botón no modifica esa referencia.

### 20.5. Qué significa que la medición por botón sea «inmediata»

No significa latencia cero ni prioridad absoluta sobre el hardware: significa que, después de confirmar una pulsación estable, la tarea Botón intenta adquirir el sensor **sin esperar al próximo período de 3 s**. Debe respetar el mutex y los tiempos físicos del US-015. La decisión de no guardar un backlog de pulsaciones implica una limitación de respuesta ante pulsaciones durante lecturas en curso.

### 20.6. Por qué el LED recibe la configuración por buzón

Control decide la banda a partir de la **última lectura válida**. El LED sólo necesita la **configuración más reciente** para producir su patrón. Una cola FIFO de velocidades antiguas haría que el LED reprodujera configuraciones obsoletas; por eso un único elemento actualizado con `xQueueOverwrite` es adecuado. La tarea LED espera con timeout hasta el próximo flanco en vez de consultar el tiempo en un `while(1)` ocupado.

### 20.7. Por qué Control es el único dueño del estado

Con un único escritor se evita que RX cambie U1 mientras Periódica cambia banda a partir de U2 antiguo, o que LED borre la distancia válida por un error. Los comandos y medidas se convierten en **eventos tipados**, procesados en orden por Control. No es necesario exponer todos los campos mediante globales `volatile`; `volatile` no ofrece atomicidad de estructuras ni sustituye colas/mutex.

### 20.8. Por qué hay dos colas de UART y una sola tarea TX

RX y TX son flujos independientes: RX deposita bytes y una tarea los interpreta; TX recibe **tramas completas** de múltiples productores y una sola tarea las transmite secuencialmente. Si Control y Botón enviaran directamente por HAL, sus buffers y cadenas podrían solaparse y producir líneas corruptas. Encolar una trama copia los datos y preserva sus límites; `UART_OK` de `uart_enviar()` significa **encolado**, no «recibido por la segunda placa».

### 20.9. Cómo defendemos el timeout/desconexión

El slider simula retirar ECHO de entrada. `us015_leer()` no espera para siempre: a lo sumo su presupuesto definido, y reporta un estado de error. Control conserva la última lectura válida y su banda; simultáneamente informa que el **último intento falló**. Esto separa integridad de datos previos y salud actual de la adquisición. **Ausencia de ECHO** es un síntoma, no prueba por sí sola de que el sensor se haya desenchufado.

### 20.10. Qué implica una cola saturada o RX corrupta

El diseño tiene que reconocer limitaciones finitas: 4 tramas TX, 64 slots RX y heap acotado. Si el canal se satura, el sistema no debe inventar entrega exitosa. El driver ofrece códigos (`UART_ERR_COLA`, `UART_TIMEOUT`) y discontinuidad de RX. Parser descarta líneas parciales para no ejecutar comandos ambiguos. Se deben exhibir al docente las políticas reales y los contadores de error si se interroga por robustez.

### 20.11. Qué significa «real-time» en este trabajo

**No** afirmamos hard real-time con garantía matemática de peor caso sin medición WCET/latencias. El sistema es concurrente, priorizado, con periodos y timeouts conocidos, y usa captura hardware para tiempos de microsegundos. Afirmar «tiempo real» aquí exige explicar qué plazos importan (3 s, botón, eco, LED), qué los afecta (mutex, IRQ, colas) y cómo se verifican experimentalmente.

### 20.12. Preguntas especialmente probables

| Pregunta posible | Respuesta técnica concreta |
|---|---|
| ¿Qué pasa si se presiona mientras el sensor mide? | Botón intenta adquirir el mismo mutex, espera de forma bloqueante o falla por presupuesto; nunca hay doble TRIG simultáneo |
| ¿Y si la tarea de prioridad 2 tiene mutex y llega una de 3? | FreeRTOS puede elevar temporalmente la prioridad de la propietaria mediante herencia |
| ¿Por qué un sensor no necesita tarea exclusiva? | Su función bloqueante se ejecuta dentro de la tarea que lo llama; el driver encapsula recurso y hardware |
| ¿Qué tipo de cola conserva sólo la última frecuencia? | Una cola longitud 1 + `xQueueOverwrite` |
| ¿Qué hace `xHigherPriorityTaskWoken`? | Permite solicitar cambio de contexto al salir de ISR si el aviso despertó una tarea apropiada |
| ¿Cuándo se hace `xSemaphoreGive`? | En el driver al liberar mutex propio, o desde ISR para notificar con API `FromISR`; significados distintos |
| ¿Cómo se calcula ECHO a 1 µs si el tick es 1 ms? | TIM1 captura hardware a 1 MHz; FreeRTOS sólo planifica esperas en ms |
| ¿Se pierde la última distancia al desconectar? | No: hay `hay_valida` y estado de último intento separados |
| ¿Un `UART_OK` confirma llegada? | No: confirma copia a la cola de transmisión; no existe ACK físico implícito |
| ¿Por qué `GET_STATUS` no mide? | Es una consulta del estado de Control; medir alteraría carga del sensor, tiempos y semántica del comando |
| ¿Quién puede tocar HAL? | Ports y Core generado; nunca lógica de negocio App |
| ¿Dónde está el mayor riesgo de RAM? | Seis pilas, colas por valor, buffers UART TX, heap FreeRTOS limitado; hay que medir |
| ¿Ya está implementada toda la arquitectura? | No en el ZIP revisado: modo de prueba, prioridades antiguas, UART TX interna y protocolos de ensayo |

## 21. Colaboración entre el equipo, GitHub, VS Code, Codex y CubeIDE

### 21.1. Dos herramientas complementarias

**[DEC] Este chat** se usa para discutir requisitos, analizar trade-offs, comprender FreeRTOS y revisar decisiones de arquitectura. **Codex en VS Code** se usa para leer el repositorio real, proponer cambios pequeños e implementar después de recibir aprobación. **STM32CubeIDE** compila, programa y depura en placa. Las decisiones duraderas se escriben en el repositorio, para que no dependan de la persistencia de una sesión de chat.

### 21.2. Documento de referencia y `AGENTS.md`

Copiar este archivo, por ejemplo como `docs/arquitectura-acordada.md` (sin duplicar versiones activas que diverjan), y agregar al principio de `AGENTS.md`:

```md
## Arquitectura acordada de aplicación final

Antes de proponer cambios en la aplicación FreeRTOS, leer
`docs/arquitectura-acordada.md`, `CONTINUAR.md` (Estado vigente)
y `SINCRONIZAR.md`, además de verificar las APIs en el código.

Las decisiones marcadas [DEC] del documento rigen la intención de la
aplicación final. [OBS] describe un snapshot que debe contrastarse con
la rama actual; [PROP] y [PEND] no autorizan decisiones silenciosas.
Si se detecta contradicción con la consigna, código real o una decisión
posterior explícita del equipo, informar y pedir aprobación antes de editar.
```

**Importante:** no sobrescribir `AGENTS.md` existente, que contiene información de firmware actual y aclaraciones docentes; sólo añadir una referencia breve y mantener intacto el resto, salvo que el equipo autorice corregir documentación obsoleta.

### 21.3. Ramas, sincronización y separación de responsabilidades

**[OBS]** Repositorio compartido `manueloyh/Obligatorio`; rama creada en esta PC `feature/arquitectura-freertos`. `SINCRONIZAR.md` describe un flujo histórico que hace commits/push a `main`; **no aplicarlo sin revisión al trabajo en rama feature**.

**[DEC] Buen criterio para la integración:**

1. Confirmar `git branch --show-current` y `git status` antes de editar.
2. No regenerar `.ioc` ni modificar archivos generados si no existe una necesidad real.
3. Mantener commits acotados: tipos/colas, tres tareas base, botón, UART refactor, protocolo, pruebas, etc.
4. Coordinar con el compañero los archivos compartidos, especialmente `app.c`, `.ioc`, `FreeRTOSConfig.h` y `uart_driver.c`.
5. Compartir la rama tras revisar diff y confirmar que no se envían `.launch`, tool_paths.txt, `Debug/` ni datos locales.
6. Fusionar cambios sólo cuando haya un estado compatible y compilable; evitar `reset --hard`, `push --force` o cambios destructivos para resolver divergencias sin discutirlo.
7. Tras sincronizar con GitHub, refrescar CubeIDE y recompilar. **Git no actualiza automáticamente cambios entre ramas o entre dos PCs** sin operaciones de sincronización.

### 21.4. Prompt de entrada recomendado para Codex

> Leé `AGENTS.md`, `CONTINUAR.md` (Estado vigente), `SINCRONIZAR.md`, `docs/arquitectura-acordada.md` y el código relevante de `Proyecto/App` y `Proyecto/Drivers`. El documento distingue [DEC], [OBS], [PROP], [PEND] y [DESC]. Quiero implementar por etapas el firmware final FreeRTOS, sin sustituir los drivers simplificados, sin regenerar IOC, sin modificar periféricos y sin programar la placa automáticamente. Primero indicá diferencias entre documento y rama actual; identificá APIs verdaderas, archivos afectados y riesgos; proponé un plan **sólo de la etapa A** (Periódica + Control + LED). No hagas cambios hasta que apruebe ese plan.

### 21.5. Registro mínimo por cambio

| Campo | Valor a registrar |
|---|---|
| Fecha y autor | Quién modificó/revisó |
| Commit/rama | Referencia reproducible |
| Decisiones aplicadas | IDs Dxx de la sección 22 |
| Archivos modificados | Lista real |
| Pruebas software | Comandos y resultados reales |
| Build CubeIDE | Éxito, warnings, tamaño de firmware |
| Prueba física | Qué placa, configuración, estímulo y resultado |
| Fallos/regresiones | Qué se observó, no hipótesis sin evidencia |
| Próximo paso | Acción concreta y responsable |

## 22. Registro consolidado de decisiones (fuente única de intención)

Esta tabla sintetiza lo que **sí** decidimos, para que Codex pueda consultar una lista corta antes de cada edición. Cada ID se refiere a una sección detallada arriba.

| ID | Estado | Decisión | Dónde se explica |
|---|---|---|---|
| D01 | **[DEC]** | Arquitectura en capas App → driver → port → HAL | 3, 15.1, 15.6 |
| D02 | **[DEC]** | Mantener drivers existentes; cambios mínimos y medibles | 2, 6, 19 |
| D03 | **[DEC]** | Seis tareas definitivas creadas por aplicación | 4, 15, 17.1 |
| D04 | **[DEC]** | Prioridades Botón3 / Periódica2 / LED2 / Control1 / RX1 / TX1 | 4, 17.3 |
| D05 | **[DEC]** | Sensor compartido por Periódica y Botón vía `us015_leer` | 6, 17.2 |
| D06 | **[DEC]** | El único mutex del sensor es **privado de US-015** | 5, 15.4 |
| D07 | **[DEC]** | Periódica: lectura inicial y período de 3000 ms con `vTaskDelayUntil` | 4, 17.7 |
| D08 | **[DEC]** | Botón: espera bloqueante del driver, adquisición adicional | 4, 15.3 |
| D09 | **[DEC]** | Se acepta posible pérdida de presión completa durante adquisición; sin backlog | 12, 15.3 |
| D10 | **[DEC]** | Control único dueño de caché, errores, umbrales y banda | 3, 7, 16.3 |
| D11 | **[DEC]** | Separar último valor válido de resultado del último intento | 6, 16.3 |
| D12 | **[DEC]** | Un error no borra última válida ni fuerza OFF si hubo éxito previo | 6, 17.9 |
| D13 | **[DEC]** | `q_eventos` FIFO con mediciones, errores y comandos tipados | 5, 16.1 |
| D14 | **[DEC]** | `q_led`: longitud 1 con `xQueueOverwrite` | 5, 16.2 |
| D15 | **[DEC]** | LED temporizado y bloqueante, sin busy waiting, comienza apagado | 7, 15.2 |
| D16 | **[DEC]** | Al modificar umbrales, Control recalcula inmediatamente banda | 7, 16.3 |
| D17 | **[DEC]** | USART2 PA2/PA3 9600/8N1 y NodeMCU como puente de prueba | 8, 18.2 |
| D18 | **[DEC]** | RX: bytes por cola privada, parser en tarea, comandos tipados | 8, 16.6 |
| D19 | **[DEC]** | TX: colas/ISR privadas del driver y única tarea creada en App | 8, 15.5 |
| D20 | **[DEC]** | `uart_enviar` por productores, nunca TX HAL directo desde App | 8, 15.5 |
| D21 | **[DEC]** | No tocar simplificación US-015 ni revivir resets RCC / DIAG retirados | 6, 15.4 |
| D22 | **[DEC]** | Conservar captura TIM1/TIM3 y presupuestos existentes hasta medir | 6, 17.8 |
| D23 | **[DEC]** | Mantener mapeo/pines/ports/IOC salvo justificación autorizada | 3, 18 |
| D24 | **[DEC]** | No cambiar NVIC 5..7, agrupamiento o clock sin diagnóstico | 9, 17.6 |
| D25 | **[DEC]** | `GET_STATUS` sólo consulta caché, jamás inicia medición | 7, 16.5 |
| D26 | **[DEC]** | Protocolo debe distinguir MEAS/STATUS/ACK/ERR y configuración | 8, 16.5 |
| D27 | **[DEC]** | Validar sintaxis en RX y semántica de umbrales en Control | 8, 16.6 |
| D28 | **[DEC]** | No ejecutar pruebas y tareas finales compitiendo en paralelo | 10, 19.1 |
| D29 | **[DEC]** | Etapas A → B → C → D con build/placa/commit por bloque | 10, 19 |
| D30 | **[DEC]** | Codex informa discrepancias y pide autorización antes de editar | 13, 21 |
| D31 | **[PEND]** | Identificador total de intentos OK/error y semántica de orden | 6, 16.4 |
| D32 | **[PEND]** | Tamaño y política de lleno de `q_eventos` | 5, 16.7 |
| D33 | **[PEND]** | Umbrales iniciales definitivos U1/U2 y 3 frecuencias | 7, 15.2 |
| D34 | **[PEND]** | Formato ASCII exacto, STATUS/ACK/ERR y final de línea | 8, 16.5 |
| D35 | **[PEND]** | Límite RX definitivo y timeout entre bytes | 8, 16.6 |
| D36 | **[PEND]** | Nombre y contrato de la nueva API TX bloqueante | 8, 15.5 |
| D37 | **[PEND]** | Pilas y verificación de margen de RAM para 6 tareas | 11, 17.10 |
| D38 | **[OBS]** | DefaultTask aún aparece creado en Core/main.c del ZIP | 19.1 |
| D39 | **[DEC]** | Guardar contexto en documento del repo, no copiar historial completo | 21 |
| D40 | **[DESC]** | No introducir notificaciones históricas complejas de botón | 12, 15.3 |

**Advertencia sobre D09:** «puede perderse una pulsación» es una **limitación tolerada** de la primera versión, no un comportamiento deseable para todos los escenarios. La consigna exige reacción por botón; hay que demostrarla dentro de condiciones operativas razonables y explicar el límite. Si pruebas de defensa muestran fallos incluso con pulsaciones normales, revisar implementación, no ampararse en esa limitación.

## 23. Lista de verificación final y preguntas abiertas al equipo

### 23.1. Antes de pedir implementación a Codex

- [ ] `git status` está revisado; rama actual identificada.
- [ ] Documento presente en `docs/arquitectura-acordada.md` y referenciado desde `AGENTS.md`.
- [ ] Codex leyó estados vigentes y detectó cualquier diferencia frente al ZIP.
- [ ] Se distinguen las tareas de prueba de las definitivas; no se ejecutan ambas simultáneamente.
- [ ] El equipo comprende el flujo Periódica → US-015 → q_eventos → Control → q_led → LED.
- [ ] Están claros los límites de intervención: no `.ioc`, ports, NVIC ni hardware sin necesidad autorizada.

### 23.2. Decisiones que deben cerrarse antes de codificar cada módulo

**Antes de Control/LED:** definir umbrales y frecuencias definitivos o aprobar valores **provisionales explícitos**; representación `led_config_t`; semántica del índice de intento y orden; profundidad/error de `q_eventos`.

**Antes de UART:** definir tramas, respuestas y códigos de error; 64 caracteres y 200 ms o valores alternativos; nuevo contrato de `uart_procesar_tx`; aceptación de `\r`/`\n`; prueba física con firmware vigente de NodeMCU.

**Antes de entrega:** tamaños de pilas y heap mínimo; jitter medido; pruebas de saturación; evidencia de desconexión; diagrama definitivo; declaración de uso de IA según consigna; empaquetado exigido en Gestión.

### 23.3. Checklist de seguridad y corrección del firmware final

- [ ] Todos los usos de ISR→RTOS usan APIs `FromISR` y prioridades NVIC compatibles.
- [ ] Ninguna ISR llama `us015_leer`, parser, HAL transmit bloqueante ni lógica de negocio.
- [ ] Ninguna tarea llama HAL directamente para operar botón/sensor/LED/UART.
- [ ] Sólo una tarea consume la cola UART TX; el driver no crea otra.
- [ ] Ambas tareas de sensor pasan por el mismo mutex privado.
- [ ] Ningún camino de error deja el mutex del sensor tomado.
- [ ] `us015_leer` sólo informa distancia válida en `US015_OK`.
- [ ] LED no tiene while ocupado ni `HAL_Delay` después de iniciar kernel.
- [ ] Control conserva última válida a través de errores.
- [ ] Umbrales modificados como un único cambio consistente.
- [ ] El parser UART no ejecuta línea incompleta, corrupta o truncada.
- [ ] Todos los envíos UART comprueban longitud y retorno de cola.
- [ ] Se registran comportamientos cuando `q_eventos` está llena.
- [ ] Las pilas y heap se verificaron con seis tareas reales bajo carga.
- [ ] Firmware de entrega compilado y cargado en hardware real.

### 23.4. Preguntas al equipo que NO deben resolverse silenciosamente

1. **Tres bandas:** ¿confirmamos U1=200 mm y U2=600 mm o escogemos umbrales más convenientes para la demostración física? ¿Cuáles son las tres frecuencias (5, 2, 0,5 Hz eran ejemplo)?
2. **Secuencia:** ¿«último intento» corresponde a última solicitud admitida o último intento terminado? ¿Queremos descartar eventos atrasados o procesarlos en orden de recepción?
3. **Cola principal:** ¿cuántos elementos tendrá `q_eventos` y qué hacemos si se llena durante un timeout del sensor o una ráfaga de comandos?
4. **Formato:** ¿ratificamos exactamente `GET_STATUS`, `SET_THRESH,U1,U2`, `MEAS`, `STATUS`, `ACK`, `ERR`? ¿Qué campos precisos llevará STATUS?
5. **RX:** ¿preferimos mantener el helper probado de 63 caracteres y 1000 ms mientras se integra, o modificamos a ~64 y 200 ms con nuevas pruebas?
6. **TX:** ¿qué nombre y semántica tendrá la función pública del driver que atiende una sola trama? ¿Cómo reportará cola vacía versus fallo de transmisión?
7. **Memoria:** ¿qué pilas y profundidad de cola caben en los 12 KiB de heap? **Respuesta debe venir de compilación/medición**, no de suposición.
8. **Tarea CMSIS:** `defaultTask` aparece creada en `main.c` del snapshot. ¿Se elimina manualmente de manera segura, o permanece y se documenta como tarea ajena a las seis funcionales?
9. **Segunda placa:** ¿confirmamos que el NodeMCU y su sketch actuales siguen siendo el puente final, con ambas alimentaciones verificadas y la UART funcional bajo carga?

---

## Apéndice de procedencia y límites de certeza

**Fuente primaria de requisitos:** `Obligatorio_1_Sistemas_Embebidos_v3(1).docx`, copia de la consigna presente en los archivos proporcionados y también en `docs/referencias/consigna.docx` del repositorio. Los requisitos se preservaron sin atribuir al docente decisiones específicas del equipo (por ejemplo: número de tareas, prioridades, umbrales o formato textual exacto de los mensajes).

**Fuente primaria de APIs y estado del firmware:** ZIP `Obligatorio-main(2).zip` y la copia de inspección de `Proyecto`, `Core`, `AGENTS.md` y documentación dentro de ese ZIP. El snapshot ya incluye `UART_TX_MAX=96`, colas RX/TX privadas, mutex US-015, `APP_PRUEBA_TODO_UART`, `configTOTAL_HEAP_SIZE=12288` y creación de `defaultTask` en `main.c`.

**Fuente de cambios históricos vigentes:** `docs/pruebas/15-sensor-simple.md` para el sensor simplificado del 17/10 y la confirmación física del 18/10; `docs/referencias/arquitectura-revisada-v2.md` para aclaración docente de ports y prioridades antiguas que fueron propuestas pero no aplicadas; `CONTINUAR.md` y `SINCRONIZAR.md` para historia y coordinación entre PCs.

**Fuente de decisiones de diseño posteriores:** conversación técnica del equipo consolidada hasta el 19/10/2026: seis tareas (3/2/2/1/1/1), propiedad App de UART TX, estado centralizado, buzón LED, lectura adicional por botón, error que conserva último válido, rechazo de backlog de pulsaciones y desarrollo incremental.

**Límite explícito:** este documento fue ampliado mediante análisis estático y de la consigna. **No se ejecutó una nueva compilación, ni pruebas de hardware, ni depuración GDB durante su generación.** La existencia del archivo `.md` no es evidencia de que las tareas finales ya estén integradas; ese trabajo es el siguiente paso.
