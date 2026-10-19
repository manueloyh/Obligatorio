# Arquitectura acordada y estado de implementación

Obligatorio 1 — Sistemas Embebidos — STM32F103 / FreeRTOS.

Actualizado: 19/10/2026. Proyecto inspeccionado: `C:\Dev\Obligatorio`.

## 1. Alcance y criterio de certeza

Este documento sustituye el registro parcial anterior. Se contrastaron el código local, la consigna y la planificación revisada. **El firmware actual es un conjunto de ensayos; la aplicación final todavía requiere integración.** No se modificó firmware, configuración, AGENTS.md ni hardware durante esta revisión.

Se distinguen cuatro categorías:

- **Requisito:** exigencia verificada en `docs/referencias/consigna.docx`.
- **Decisión documentada:** instrucción vigente en AGENTS.md, CONTINUAR.md o la revisión v2. Cuando recoge palabras del usuario/docente, se trata de evidencia documental indirecta; no se recuperó el intercambio original completo.
- **Código existente:** comportamiento constatado en los fuentes actuales. No demuestra por sí solo el comportamiento del ejecutable cargado en placa.
- **Propuesta pendiente:** decisión aún no aprobada. Una decisión aprobada que falta implementar se registra como acuerdo confirmado, pendiente de implementación.

La conversación «Diseñar arquitectura embebida», id `6ad142fb-b444-83e9-bc89-637783b6de10`, solo devolvió cinco intercambios recientes y respuestas del asistente sin texto recuperable. El 19/10/2026 el usuario confirmó en este chat todos los acuerdos y propuestas enumerados en la aclaración anterior, salvo el cambio de prioridades de interrupción. Esta confirmación directa resuelve su estado de aprobación aunque no se haya recuperado el intercambio original completo. No implica que ya estén implementados o medidos. `sources/` del espejo ChatGPT sigue vacío, pero el proyecto externo sí contiene documentación y código. No fue necesario un ZIP adicional para esta inspección.

## 2. Fuentes y precedencia

Las rutas siguientes son relativas a `C:\Dev\Obligatorio`, salvo indicación contraria:

| Fuente | Uso y vigencia |
| --- | --- |
| Confirmación del usuario en este chat, 19/10/2026 | Valida los acuerdos y propuestas enumerados, excepto las prioridades de interrupción. Prevalece sobre las etiquetas históricas de propuesta pendiente. |
| `docs/referencias/consigna.docx` | Texto académico inspeccionado mediante extracción del contenido OOXML. Fija requisitos; no fija los nombres ni cantidades de tareas. |
| `AGENTS.md`, `CONTINUAR.md`, `SINCRONIZAR.md` | Contexto operativo. Leer los bloques vigentes; contienen historial que fue sustituido. |
| `docs/referencias/arquitectura-revisada-v2.md` | Fuente editable del plan del 17/10. Distingue estado actual y propuestas. Se leyó el Markdown; no se cotejó visualmente el PDF. |
| `docs/referencias/README.md` | Declara vigente la revisión v2 y obsoleta `arquitectura-base.pdf`; conserva el original en `historico/`. |
| `docs/pruebas/15-sensor-simple.md` | Sustituye las ampliaciones de sensor de las etapas 12–14; incluye confirmación del usuario del 18/10. |
| `Proyecto/App`, `Proyecto/Drivers`, `Core`, `.cproject` | Evidencia primaria del estado implementado. |
| `tests/`, `tools/openocd`, `tools/esp8266` | Pruebas disponibles y herramientas auxiliares; su presencia no implica ejecución nueva. |

Ante discrepancias, distinguir requisito académico, propuesta de planificación, implementación y resultado de ensayo. El sensor simplificado de la etapa 15 sustituye las instrucciones antiguas sobre resets RCC y mensajes DIAG. Los comentarios antiguos sobre heap de 8192 bytes o UART retirada no describen los fuentes actuales.

## 3. Requisitos confirmados en la consigna

1. Adquirir el sensor cada 3 segundos desde una tarea que se bloquee entre activaciones.
2. Agregar una adquisición inmediata por pulsación: ISR breve que despierte/notifique una tarea mediante FreeRTOS; esa tarea solicita la lectura.
3. Proteger el sensor con mutex porque tendrá más de un contexto de tarea consumidor.
4. Actualizar la frecuencia del LED según la última medición válida, con al menos tres rangos y sin espera activa.
5. Informar cada nueva medición por UART a una segunda placa y recibir al menos solicitud de estado y comando de configuración.
6. Centralizar TX mediante cola y tarea responsable; RX debe pasar por cola antes de interpretarse fuera de ISR.
7. Detectar al menos un timeout/ausencia de información y un mensaje inválido, incompleto o desconocido.
8. Separar aplicación, APIs públicas de drivers, implementación privada y adaptación de plataforma. La aplicación no opera dispositivos mediante HAL ni usa globales compartidas como comunicación principal.
9. Entregar firmware, diagrama de módulos/capas, protocolo UART y documento breve de decisiones; registrar herramienta y contexto de uso de IA y revisar sus resultados.

La letra indica entrega el 20/10/2026 hasta las 21:00 y defensa el 21/10/2026. También contiene una contradicción administrativa: hasta 3 integrantes en las condiciones iniciales y hasta 2 en el recordatorio. Queda por aclarar con el curso. Estas fechas se transcriben del archivo local; no se verificó un calendario externo.

## 4. Decisiones documentadas y configuración existente

### Capas y propiedad del hardware

Estructura adoptada: aplicación → API del driver → port → HAL/periférico. Nuestro código reside en `Proyecto/App/{Inc,Src}` y `Proyecto/Drivers/{led,us015,boton,uart}/{Inc,Src}`. El directorio `Drivers/` del fabricante se mantiene separado. Los tipos de sensor, botón y UART encapsulan estado privado; los handles concretos se usan en los ports.

La aclaración docente registrada el 17/10 permite que IOC/CubeMX administre los pines UART mediante `main.h` y MSP, y permite macros privados en `port.c` para LED y otros dispositivos. No establece una prohibición universal de `main.h` en todos los ports. El port UART actual no necesita ese header: usa HAL y `extern huart2`; MSP consume las macros generadas.

Mantener cambios manuales del Core generado en zonas USER CODE y revisar tras regenerar. No introducir NOJTAG como arreglo preventivo. No regenerar ni cargar firmware como parte de una revisión documental.

### Plataforma

| Recurso | Configuración inspeccionada |
| --- | --- |
| Objetivo de proyecto | STM32F103C8Tx; la documentación identifica Blue Pill / C8T6. No se verificó físicamente el encapsulado. |
| Memoria de enlace | 64 KiB Flash / 20 KiB RAM según linker del proyecto. No ampliar por una identificación de OpenOCD. |
| Reloj | HSI 8 MHz, sin PLL; helper de arranque asegura HSION con espera acotada antes del scheduler. |
| FreeRTOS | Integración CMSIS v1 y API nativa en aplicación/drivers; tick 1000 Hz, heap 12288 bytes, 7 prioridades configuradas. |
| Base temporal | SysTick para kernel; TIM4 para HAL. TIM4 no queda disponible para sensor. |
| NVIC | `.cproject` define `OBLIGATORIO_NVIC_PRIO_BITS=3U` en Debug y Release; header CMSIS adapta `__NVIC_PRIO_BITS`. Límite FromISR 5 y prioridad mínima 7. |
| Protección y diagnóstico | `configASSERT`, comprobación de overflow de stack y hooks que registran `app_rtos_error`. |

### Pines y conexión documentada

| Función | Mapeo vigente |
| --- | --- |
| US-015 TRIG | PA6 / TIM3_CH1, pulso por hardware |
| US-015 ECHO | PA10 / TIM1_CH3, captura secuencial |
| LED | PB12, activo alto |
| Botón | PB13 a GND, pull-up, EXTI ambos flancos configurados en port |
| UART | USART2, PA2 TX / PA3 RX, 9600/8N1 |
| SWD | PA13 SWDIO / PA14 SWCLK |

El montaje documenta ECHO a través de slider y divisor de 10 kΩ hacia PA10 y 18 kΩ de PA10 a GND; LED con 330 Ω; sensor a 5 V, STM32 a 3,3 V y masa común. Es una descripción del montaje registrado, no una medición eléctrica nueva.

La segunda placa de ensayo es NodeMCU ESP8266: D5 RX recibe PA2 TX y D6 TX va a PA3 RX. El puente `tools/esp8266/puente_uart/puente_uart.ino` conecta el monitor USB a 115200 con el enlace STM32 a 9600. No interpretar SWD como transporte UART. El puerto COM depende de la PC. El usuario confirma el papel acordado de NodeMCU/monitor de PC. El puente reenvía bytes y no interpreta el protocolo de producto; la demostración debe verificar el recorrido completo de mediciones y comandos.

## 5. Código existente

### Arranque y tareas

`Core/Src/main.c` inicializa plataforma y llama `app_init()` antes de `osKernelStart()`. La tarea generada `defaultTask` se elimina a sí misma. `Proyecto/App/Inc/app_pruebas_config.h` selecciona por defecto `APP_PRUEBA_TODO_UART=7`, salvo redefinición de compilación. Conserva siete modos de ensayo.

| Tarea | Prioridad actual sobre idle=0 | Stack solicitado, palabras | Función |
| --- | --- | --- | --- |
| `prueba_led` | 1 | 256 | Secuencia visual fija |
| `prueba_us015` | 1 | 512 | Lectura periódica |
| `prueba_boton` | 1 | 256 | Contar y publicar pulsaciones |
| `prueba_uart` | 1 | 512 | Parser y telemetría de ensayo |
| `uart_tx` | 2 | 256 | Única transmisora del driver |

Valores constatados en `Proyecto/App/Src/app.c` y `Proyecto/Drivers/uart/Src/uart_driver.c`. Son cinco tareas de trabajo en el modo combinado, más las tareas del sistema; no las seis tareas acordadas para la aplicación final.

### Sensor

Fuentes: `Proyecto/Drivers/us015/Src/{us015,port_us015}.c` y `Proyecto/App/Src/app_prueba_sensor.c`.

- `us015_leer` posee mutex durante la transacción completa y espera el resultado en una cola privada de un elemento. Presupuesto público de 1 a 1000 ms; el ensayo usa 200 ms.
- Respeta al menos 100 ms entre disparos reales; espera eco hasta 100 ms, acotado también por el presupuesto restante. Las esperas ceden CPU.
- El ensayo arranca tras una espera de 100 ms y mantiene período de 3000 ms con `vTaskDelayUntil`.
- TIM3 PWM2/OPM genera 2 µs bajos y 50 µs altos; TIM1 cuenta a 1 MHz, ARR=65535 y usa CH3 primero en subida y luego en bajada. CH4 está deshabilitado.
- La ISR captura, cambia polaridad y entrega ancho/error; la tarea convierte con `(pulso_us * 17 + 50) / 100` y acepta 20–4000 mm. Estos límites del driver no son los umbrales acordados para el LED.
- El wrap se rechaza: sin subida produce SIN_ECO; con subida, RANGO. RANGO también puede indicar un pulso completo fuera de límites. ECHO_ALTO impide emitir TRIG. Un timeout tras subida produce ECO_INCOMPLETO.
- Siempre cierra captura, limpia cola y libera mutex; el resultado de salida solo cambia en éxito. El ensayo conserva por separado la última lectura válida.
- La versión vigente no hace reset RCC por errores ni conmuta PA6 GPIO/AF por disparo. No expone la API ampliada de fotografías DIAG. Los contadores de debugger siguen disponibles.

`app_sensor_prueba.recuperaciones` cuenta un éxito posterior a error; no cuenta resets del sensor ni prueba una recuperación eléctrica.

### Botón y LED

`boton.c` usa mutex, semáforo binario, contador y tick de cambios desde ISR. Filtra 30 ms de estabilidad en contexto de tarea, sin autorrepetición por mantener pulsado ni evento ficticio al arrancar apretado. La API espera con presupuesto total y conserva salida ante fallo.

`app_prueba_boton.c` espera hasta 1000 ms, cuenta y publica `TEST BOTON`; **no llama al sensor**.

`app_prueba_led.c` enciende 2 s, apaga 2 s, alterna seis veces cada 500 ms y pausa apagado 2 s. Usa esperas FreeRTOS. **No recibe mediciones ni selecciona rangos**. El driver solo ofrece operaciones de encendido, apagado y alternancia.

### UART y protocolo temporal

`uart_driver.c` copia tramas a TX: cuatro entradas de hasta 96 bytes. La tarea `uart_tx` usa transmisión por interrupción y semáforo de fin con 250 ms; cancela solo TX para preservar RX. RX recibe un byte por interrupción y lo entrega a una cola de 64 entradas con secuencia; pérdidas/errores señalan discontinuidad. RX se activa desde tarea después de iniciar el scheduler.

`app_prueba_uart.c` posee una cola adicional de cuatro eventos copiados de sensor/botón. Mantiene su propio estado temporal; no lee globales de diagnóstico de esas tareas como canal de datos. El envío de aplicación no espera cuando TX está llena y registra el descarte. Aceptar una trama en cola no garantiza su entrega: deben distinguirse contadores de encolado, transmisión y pérdidas.

`serial_prueba.c` procesa ASCII imprimible, CR/LF/CRLF, líneas de hasta 63 caracteres y timeout entre bytes de 1000 ms. Descarta hasta terminador tras pérdida, línea larga, carácter inválido o incompleta.

| Comando actual | Respuesta o efecto |
| --- | --- |
| `PING` | `PONG` |
| `ECO texto` | Devuelve `ECO texto` |
| `ESTADO` | `ESTADO cfg=… sensor=… mm=… valida=… tiene=…` |
| `CONFIG 0..100` | Guarda variable temporal en RAM y responde `OK CONFIG …`; no cambia rangos del LED |
| No reconocido/inválido | `ERR COMANDO`, `ERR CONFIG` o errores de línea |

Telemetría actual: `TEST MEDICION n=… mm=… us=…`, `TEST SENSOR ERROR …` y `TEST BOTON …`. Este es un protocolo de ensayo autorizado según el contexto del proyecto, no el protocolo final acordado.

Las IRQ TIM1_CC, TIM1_UP, USART2 y EXTI15_10 siguen en prioridad 5. No se aplicaron las prioridades propuestas por la revisión v2.

## 6. Arquitectura final confirmada, pendiente de integración

```mermaid
flowchart TD
    P[Periódica cada 3 s] --> A[Adquisición común]
    B[Botón tras ISR y antirrebote] --> A
    A --> S[Driver sensor con mutex]
    A --> Q[Cola de eventos]
    R[UART RX: cola de bytes y parser] --> Q
    Q --> C[Control: estado y configuración]
    C --> L[Buzón de orden LED]
    L --> T[Tarea LED]
    C --> X[Cola TX de tramas]
    X --> U[Tarea UART TX]
```

El usuario confirmó seis tareas: Periódica, Botón, Control, LED, UART RX y UART TX. Control es dueño de la última medición válida, configuración, rango y error; un buzón LED de longitud 1 conserva la orden vigente mediante sobreescritura. Es arquitectura acordada pendiente de integrar; no describe el ensayo actual ni es un número obligatorio por consigna.

Las adquisiciones periódica y por botón usarán la misma rutina y el mismo driver con mutex; la pulsación no reiniciará el calendario periódico. Debe definirse el orden de publicación para impedir que un resultado viejo reemplace uno nuevo cuando haya lectores concurrentes.

| Parámetro | Acuerdo confirmado, pendiente de implementar salvo indicación |
| --- | --- |
| Prioridades de ensayo | Sensor 3, UART TX 2, prueba UART 2, LED y botón 1 |
| Prioridades finales | Periódica/Botón que adquiere 3; Control/RX/TX 2; LED 1 |
| IRQ — única propuesta sin validar | Conservar configuración actual en 5; evaluar sensor 5 y UART/EXTI 6 en una etapa separada y medida, sin aplicar todavía |
| Rangos LED | <200 mm: 5 Hz; 200 a <600 mm: 2 Hz; ≥600 mm: 0,5 Hz |
| Semiperíodos | 100 / 250 / 1000 ms respectivamente |
| Inicio/error LED | Apagado hasta primera válida; ante error conservar última frecuencia válida e informar error/antigüedad |

Los valores de tareas, rangos y comportamiento del LED quedan confirmados por el usuario el 19/10/2026. Su implementación y medición siguen pendientes. La única propuesta de esta tabla sin validar es cambiar las prioridades de interrupción; no se atribuye aprobación docente a esos números. Las IRQ que usan FromISR deben respetar el límite configurado; no llevarlas a 0–4. La aclaración docente sobre headers no requiere modificar el port UART actual.

## 7. Cambios requeridos frente al firmware actual

| Requisito y brecha verificada | Cambio necesario | Criterio de aceptación |
| --- | --- | --- |
| Botón solo cuenta; falta lectura inmediata | Integrar adquisición desde tarea de botón con la misma rutina y mutex del sensor | Una lectura por pulsación estable, sin autorrepetición, sin superponer transacciones ni desplazar el calendario de 3 s |
| LED solo ejecuta patrón fijo | Integrar control por última medición válida y al menos tres rangos | Probar límites de rango, actualización y espera sin busy waiting |
| Estado repartido en ensayos | Integrar Control como propietario del estado y el flujo acordado de eventos | Resultados ordenados; errores no presentan cero como nueva medición válida |
| CONFIG solo altera RAM de ensayo | Implementar la configuración de producto validada; recuperar su especificación exacta antes de codificar, pues no aparece en las fuentes inspeccionadas | Solicitud de estado y configuración con efecto definido y respuesta verificable |
| UART comunica pero hay pérdidas documentadas | Caracterizar RX, TX, parser y puente; corregir según evidencia | Registrar incrementos de descartes/errores bajo condiciones repetibles; definir política de saturación |
| Segunda placa actúa como puente | Completar y demostrar el papel de NodeMCU/monitor de PC confirmado por el usuario | Demostrar mediciones, estado y configuración entre ambas placas |
| Faltan márgenes actuales de ejecución | Medir heap mínimo y stacks en ensayo concurrente | Registrar valores y justificar margen para integración final |
| Entregables todavía orientados a ensayo | Actualizar protocolo, diagrama y decisiones tras implementar | Documentación consistente con firmware entregado y uso real de IA |

Las colas `q_eventos`, `q_led` y la tarea Control pertenecen a la solución acordada; la consigna exige las conductas, no esos nombres. Las prioridades de tareas están confirmadas. Cambiar prioridades de interrupción sigue siendo una propuesta a evaluar y no una corrección demostrada de la pérdida UART.

## 8. Validación: evidencia disponible y límites

La revisión actual fue de lectura y contraste. **No se compiló, no se ejecutaron tests ni se operó hardware en esta revisión.** El acceso Git al directorio externo devolvió Permission denied; no se pudo registrar commit HEAD ni estado del árbol. Los hechos de código corresponden a los archivos leídos, sin afirmar una identidad con una rama remota o el binario cargado.

El proyecto contiene pruebas para `tests/us015`, `tests/boton`, `tests/uart`, `tests/arranque` y `tests/ports`. Las pruebas con dobles/HAL o registros simulados no validan ondas, conexión física ni planificación concurrente real. La etapa 15 registra 72 comprobaciones de driver, 62 de port y build Debug sin errores ni warnings; son resultados históricos documentados, no ejecuciones de esta revisión.

Según `docs/pruebas/15-sensor-simple.md`, el 18/10 el usuario confirmó que el sensor simplificado siguió funcionando y atribuyó el incidente a la superficie apuntada. No corresponde seguir marcando su funcionamiento básico como no probado. Faltan duración exacta, caracterización contra distancia conocida y matriz exhaustiva. No atribuir la mejora a resets RCC retirados.

AGENTS.md/CONTINUAR.md registran confirmaciones anteriores de LED y botón en placa, depuración OpenOCD y respuestas PONG/ESTADO. También registran pérdidas UART y errores de comando pendientes de diagnóstico. No se infiere estabilidad integral a partir de esas confirmaciones. Contadores antiguos de errores o heap no constituyen valores actuales medidos.

Para cerrar la integración, verificar coincidencia de lectores, botón mantenido, timeout y eco tardío, apertura/cierre del slider, rangos y fronteras, configuración inválida, líneas incompletas, colas llenas, recuperación y ensayo prolongado. Registrar build, versión realmente cargada, condiciones, resultados y márgenes. El usuario controla carga y hardware salvo pedido explícito.

## 9. Confirmación del usuario y pendientes reales

El 19/10/2026 el usuario aclaró: «Todo eso ya quedó validado menos lo de las prioridades de interrupcion». Quedan confirmados el reparto de tareas y responsabilidades, adquisición común y calendario, buzón LED de longitud 1, rangos/frecuencias, comportamiento de inicio/error y prioridades de tareas indicados en la sección 6. También confirma que la configuración de producto, protocolo final, papel de la segunda placa y demás acuerdos enumerados ya fueron validados.

No volver a solicitar aprobación de esos acuerdos por falta del historial anterior. La aprobación no convierte decisiones de diseño en código existente ni en pruebas físicas realizadas.

Pendientes:

- **Decisión sin validar:** cambiar prioridades de interrupción. Mantener las actuales hasta resolver la propuesta sensor 5 / UART y EXTI 6.
- **Detalles por recuperar:** especificación exacta de configuración y protocolo final, y valores finales de tamaños de colas, presupuestos y política de saturación que no aparecen en los archivos inspeccionados. Su estado es validado por el usuario, pero su contenido no se puede inventar. CONFIG 0..100 sigue descrito como ensayo en el código actual; no asumir que es la configuración final.
- **Implementación y verificación:** completar las brechas de la sección 7 y medir el sistema integrado. La confirmación de acuerdos no acredita que esas etapas estén terminadas.
- **Administrativo:** resolver la contradicción de integrantes en la letra si afecta al equipo; es independiente de las decisiones de arquitectura confirmadas.
## 10. Referencia mínima desde AGENTS.md

No se sobrescribió ni modificó ningún AGENTS.md. Agregar el siguiente bloque al final del archivo correspondiente, preservando todas sus instrucciones y evitando duplicar referencias equivalentes:

```markdown
## Contexto de arquitectura

Consultar `docs/arquitectura-acordada.md` antes de modificar el firmware.
Distinguir requisitos y decisiones documentadas de propuestas pendientes,
código existente y cambios requeridos. No aplicar propuestas solo por leerlas.
Contrastar el estado vigente de AGENTS.md/CONTINUAR.md y la etapa 15 del sensor;
los documentos históricos pueden describir firmware sustituido.
Mantener las restricciones existentes sobre las referencias de `sources/`.
```

La referencia supone que el documento está en `docs/` junto al AGENTS.md de ese proyecto. Esta entrega se actualiza en el espejo ChatGPT; para usar ese bloque en `C:\Dev\Obligatorio\AGENTS.md`, copiar también este documento a su carpeta `docs/`, conservando instrucciones y referencias existentes. No se hizo esa copia ni se modificó el proyecto externo.

Uso de IA en este documento: Codex apoyó la lectura de fuentes y consigna, el contraste entre implementación y planificación y la redacción. El equipo debe revisar el contenido y verificar la implementación y los ensayos para su defensa.
