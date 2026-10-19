# Arquitectura implementada

Estado del 19/10/2026. Describe el código de la rama
`feature/arquitectura-freertos`. Se ejecuta siempre la aplicacion final de seis tareas; no hay modos alternativos.
La especificación de diseño original está en
[arquitectura_freertos_completa.md](referencias/arquitectura_freertos_completa.md);
el [informe de implementación](referencias/informe_codex_contraste_arquitectura.md)
registra cómo se concretaron sus puntos abiertos.

La limpieza dejó siete fuentes App y retiró ensayos/selector/comandos temporales.
El encuadre final se llama serial_linea. Ver [registro21](pruebas/21-limpieza-version-final.md).

El equipo sustituyó físicamente el US-015 por un **HC-SR04** y reportó una
mejora notable. La auditoría encontró compatible el protocolo de disparo y
captura existente. Por decisión del usuario, **no se modifica el driver**:
conserva nombre `us015`, API, port y códigos. No se cambia ninguna tarea,
cola, prioridad ni política de recuperación por el reemplazo.
Ver [auditoría y alcance de esa observación](pruebas/18-hc-sr04-compatibilidad.md).

## Capas y propiedad

```text
Proyecto/App → API pública del driver → port STM32 → HAL/registros
```

App no incluye HAL ni main.h, ni opera pines/handles. Los ports conocen
la plataforma y usan los handles generados en Core. `Drivers/` contiene
bibliotecas de ST; los drivers propios están en `Proyecto/Drivers/`.

| Módulo propio | Quién lo ejecuta | Qué recibe / qué entrega |
| --- | --- | --- |
| app.c | Arranque | Inicia siempre la aplicacion final e informa fallo de init. |
| app_integracion.c | Arranque y tareas finales | Crea recursos, conecta eventos, estado, LED y UART. |
| app_adquisicion.c | Periódica o Botón | Asigna ID de solicitud, llama al driver y copia resultado a q_eventos. |
| app_control.c | Control, tras inicialización previa al scheduler | Procesa resultados/configuración; conserva última válida y calcula orden LED. |
| app_protocolo.c | RX y Control | Sintaxis estricta y tramas de respuesta; no mide ni opera hardware. |
| serial_linea.c | UART RX | Encuadra bytes en lineas con plazo200ms. |
| app_uart_tx.c | UART TX | Ejecuta repetidamente una operación de transmisión del driver. |
| us015 / port_us015 | Lectores / ISR TIM1 | Transacción exclusiva, disparo TIM3 y captura ECHO TIM1. |
| boton / port_boton | Botón / ISR EXTI | Pulsación estable, sin autorrepetición ni historial. |
| led / port_led | LED | Encender, apagar o alternar PB12. |
| uart_driver / port_uart_driver | RX, TX, productores / ISR UART | Copias TX, bytes RX, sincronización por interrupciones. |

Los drivers no crean tareas. El estado funcional de Control es privado;
`app_integracion_diag` y otros diagnósticos son observación para debugger,
no un canal entre módulos. Control es su único escritor durante la operación.

## Seis tareas funcionales

| Tarea | Prioridad nativa | Pila reservada, palabras | Espera / trabajo |
| --- | ---: | ---: | --- |
| Botón | 3 | 384 | Espera pulsación; tras antirrebote ejecuta una adquisición adicional. |
| Periódica | 2 | 384 | Primera lectura inmediata; calendario de3000ms con vTaskDelayUntil. |
| LED | 2 | 256 | Espera orden o vencimiento del semiperíodo; único escritor del LED. |
| Control | 1 | 384 | Consume q_eventos; procesa medida/error/comando y publica LED/TX. |
| UART RX | 1 | 384 | Activa RX desde tarea, espera bytes hasta20ms, encuadra y parsea. |
| UART TX | 1 | 256 | Espera trama hasta1000ms y finalización IT hasta250ms adicionales. |

Las pilas suman2048palabras,8192bytes. Sus márgenes reales siguen pendientes
de medición. La tarea CMSIS defaultTask es transitoria:128palabras,
prioridad nativa3 y autoeliminación existente. Idle tiene reserva estática.
No son tareas funcionales adicionales del diseño de seis tareas.

IRQ sensor/UART/botón permanecen en5. NVIC efectivo3bits, tick del kernel
en prioridad7, límite FromISR5 y configASSERT conservado. No confundir
prioridades de tareas con prioridades NVIC.

## Flujo y comunicaciones

```mermaid
flowchart LR
  P[Periódica] --> A[Adquisición común]
  B[Botón] --> A
  A --> S[Driver sensor con mutex privado]
  A --> Q[q_eventos]
  R[UART RX: líneas y comandos] --> Q
  Q --> C[Control: estado/configuración]
  C --> L[q_led: overwrite]
  L --> T[Tarea LED]
  C --> X[Cola TX del driver]
  R --> X
  X --> U[Tarea UART TX]
```

| Canal | Capacidad | Elemento real del ELF ARM | Política |
| --- | ---: | ---: | --- |
| q_eventos | 4 | 32bytes | Resultado o comando copiado; espera máxima20ms, descarte contado al vencer. |
| q_led | 1 | 4bytes | Semiperíodo;0 es OFF; overwrite de orden vigente. |
| Cola TX del driver | 4 | 98bytes | Longitud y hasta96bytes de trama copiada. |
| Cola RX del driver | 64 | 8bytes | Byte y secuencia para detectar discontinuidad. |
| Cola interna de fin de sensor | 1 | Tipo port_eco_t | Resultado mínimo de ISR a lector; transacción protegida por mutex. |

Los tamaños dependen del ABI: se comprobaron en el ELF, sin suponer tamaño
de enum. No hay espera indefinida al publicar eventos/tramas. Si un resultado
se pierde, Control no lo conoce; si un comando no entra, no se aplica y RX
intenta responder ERR,EVENT_QUEUE. Una respuesta también puede perderse por
TX llena. No hay reintento ni garantía de entrega frente a ráfagas.

La espera de eventos usa APP_EVENTOS_ESPERA_PUBLICAR_MS=20 en app_eventos.h.
Sólo bloquea si la cola está llena y termina antes si Control libera espacio.
El sensor ya liberó su mutex; los20ms son adicionales a su presupuesto200ms.
TX mantiene envío0 y el buzón LED mantiene overwrite. Ver la justificación y
pruebas de la [etapa19](pruebas/19-eventos-espera-acotada.md).

## Adquisición, actualidad y estado

Botón y Periódica llaman la misma rutina y usan el único mutex del sensor.
No hay mutex adicional en App ni cola de solicitudes de medición. Botón no
reinicia el calendario periódico ni acumula pulsaciones mientras mide.

Cada solicitud recibe un ID uint32 antes de entrar al driver. Control compara
IDs con aritmética modular y separación menor a2^31 solicitudes. La actualidad
es **orden de solicitud**, no instante del pulso ni orden de llegada de eventos.
Guarda por separado último intento y última válida, incluidos sus orígenes.
Una válida atrasada puede completar el cache sin borrar un error más reciente.

Se retiró la marca temporal inicio_tick tras la comprobación del usuario.
El evento conserva fin_tick y la medida conserva su tick para gestionar
antigüedad. MEAS y ERR,SENSOR terminan con el origen P/B. El elemento de
eventos vuelve a32bytes y la cola4 libera16bytes respecto al diagnóstico.
Ver [etapa22](pruebas/22-retiro-ticks-periodica.md).

Error conserva última distancia/frecuencia válidas; sin válida, LED apagado.
Defaults200/600mm; semiperíodos100/250/1000ms para5/2/0,5Hz. Una orden que
cambia semiperíodo reinicia fase encendida; una orden equivalente no la reinicia.

GET_STATUS consulta cache. SET_THRESH valida20<=U1<U2<=4000, cambia ambos
umbrales en Control y recalcula LED con la válida previa. No hay persistencia
en Flash ni comando de lectura forzada. Contrato completo:
[protocolo-uart.md](protocolo-uart.md).

## Sensor reutilizado y plataforma

HC-SR04 en el montaje actual; driver `us015` conservado:

- TRIG PA6/TIM3_CH1, PWM2/OPM, pulso nominal50µs.
- ECHO PA10/TIM1_CH3,1MHz, captura secuencial subida/bajada y filtro4.
- Separación mínima100ms entre disparos; presupuesto App200ms.
- Ventana absoluta TIM1 de65,536ms desde el armado; wrap rechazado.
- Conversión `(pulso_us*17+50)/100`, rango20–4000mm y salida intacta ante error.
- Cancelación, limpieza y nuevo intento, sin resets RCC ni forzar ECHO.

Se mantiene STM32F103C8T6, HSI8MHz, linker64KiB/20KiB y heap RTOS12288bytes.
TIM4 es timebase HAL; SysTick pertenece al kernel. UART USART2 PA2/PA3 a
9600/8N1 y puente NodeMCU D5/D6, USB a115200.

## Evidencia y límites

La integración inicial pasó builds7/8/9 y1548 comprobaciones C en ARM emulado,
además de checks de capas y arranque; ver [etapa17](pruebas/17-integracion-uart-final.md).
La limpieza posterior pasó1269checks C App/UART y un único build final;
las pruebas que sólo correspondían al protocolo temporal fueron retiradas.
Tras retirar la marca de tick, el banco init final con kernel real/ports simulados dejó992bytes de heap
libres antes del scheduler. No valida pilas/preempción/carga real en placa.

La mejora con HC-SR04 es observación del equipo, sin duraciones, valores ni
matriz completa aportados. No sustituye la validación integral de las seis
tareas, memoria, comandos, periodicidad y recuperación. El agente no cargó
firmware ni realizó las pruebas físicas. La [guía de funcionamiento](funcionamiento-actual.md)
explica cómo observar el comportamiento actual sin confundir modos de ensayo.
