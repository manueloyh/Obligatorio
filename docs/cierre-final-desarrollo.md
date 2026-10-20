# Cierre del desarrollo: producto final, trabajo y validación

19/10/2026. Este documento reúne el estado final implementado, el recorrido
del desarrollo y la evidencia disponible. La aplicación funcional y la
captura de memoria fueron verificadas en placa por el usuario. El cierre
de comentarios y documentación del agente se comprobó en software; no se
cargó firmware ni se controló la placa durante esa revisión.

## 1. Producto final

El producto es una aplicación para STM32F103C8T6 con FreeRTOS que mide
distancia con un HC-SR04, indica la banda mediante un LED, agrega una lectura
por pulsación y permite consultar/configurar el estado por UART. Ejecuta
una única versión final de seis tareas, sin selector de ensayos.

| Función | Comportamiento implementado |
| --- | --- |
| Medición periódica | Primera solicitud al ejecutar la tarea y calendario de 3 s con vTaskDelayUntil. |
| Lectura por botón | Pulsación estable con antirrebote de 30 ms; agrega lectura sin reiniciar calendario ni autorrepetirse al mantener presionado. |
| LED por distancia | Umbrales iniciales 200/600 mm; ciclos de 5/2/0,5 Hz. Apagado hasta primera válida. |
| Error de sensor | Conserva última válida y frecuencia; informa código y origen, sin distancia ficticia. |
| Consulta | GET_STATUS devuelve cache, antigüedad, último intento, umbrales y semiperíodo; no dispara una lectura. |
| Configuración | SET_THRESH,U1,U2 valida 20 <= U1 < U2 <= 4000, aplica ambos en RAM y recalcula con la válida disponible. |
| Comunicación | USART2 a 9600/8N1 por puente NodeMCU D5/D6; USB/Monitor Serial a 115200. |
| Diagnóstico | Contadores de fallos/descartes y mínimos de pila/heap observables por debugger. |

Los nombres us015 de API y port se conservaron después del reemplazo físico
por HC-SR04. El software convierte tiempo a distancia con aritmética entera;
no se atribuye a esa conversión una calibración física no realizada.

## 2. Cómo trabajamos

El desarrollo se hizo por etapas, combinando decisiones del usuario/equipo,
material académico, implementación asistida y comprobaciones de software y
hardware. El objetivo fue construir código que el equipo pudiera comprender
y defender, con responsabilidades visibles y esperas justificadas.

| Participación | Trabajo realizado |
| --- | --- |
| Usuario/equipo | Definió objetivos, montaje y criterios; aportó documentos de arquitectura; decidió los cambios y realizó compilación/carga, pruebas físicas y capturas del debugger. |
| Chat de arquitectura utilizado por el usuario | Ayudó a elaborar los Markdown de diseño que el usuario incorporó al repositorio para contrastarlos con la implementación. |
| Codex | Leyó fuentes y documentos, ayudó a razonar la arquitectura, implementó/refactorizó código autorizado, preparó bancos, compiló, analizó datos aportados y documentó decisiones y resultados. |
| CubeIDE y herramientas locales | Compilación, símbolos y depuración; las pruebas físicas reportadas provienen del usuario, no de la emulación. |
| Git y GitHub | Conservación de versiones, ramas de respaldo y publicación cuando el usuario lo solicitó. |

VS Code y CubeIDE abren la misma carpeta. Guardar/refrescar evita compilar
una vista desactualizada. Debug/Release, binarios y preferencias personales
no forman parte del producto compartido. Los ensayos se registraron sin
confundir una compilación correcta con confirmación de funcionamiento físico.

El uso de IA fue real y se explicita: asistió al razonamiento, código, bancos
y redacción. La evidencia en placa y las decisiones aceptadas corresponden
al usuario/equipo; la IA no reemplaza esos resultados ni la defensa del código.

## 3. Evolución y decisiones que quedaron

1. **Base y mapeo:** se fijaron reloj, periféricos y conexiones; se separó
   código generado de App, drivers propios y ports. Se conservaron SWD y
   límites de linker de 64 KiB Flash/20 KiB RAM.
2. **Pruebas por dispositivo:** LED, sensor y botón se incorporaron por
   etapas para aislar responsabilidades. Se ajustó la configuración efectiva
   de NVIC a 3 bits y el límite FromISR a prioridad 5.
3. **Medición de eco:** se pasó de captura dual a CH3 secuencial tras los
   diagnósticos reportados. Se conservaron mutex, cola de fin, timeout,
   limpieza y rechazo de wrap. Se retiraron recuperaciones especulativas y
   diagnóstico excesivo para mantener un driver comprensible.
4. **UART:** se pospuso y retomó según la comprensión y decisiones del equipo.
   La versión final tiene RX/TX por interrupciones, colas copiadas y parser
   fuera de ISR; se eliminaron los comandos temporales de ensayo.
5. **Arquitectura final:** los documentos aportados se contrastaron con el
   código. Se concretaron seis tareas, Control como dueño de estado y el
   protocolo GET_STATUS/SET_THRESH autorizado por el usuario.
6. **HC-SR04:** el usuario reemplazó el US-015 e informó mejora notable. La
   auditoría justificó conservar driver, tiempos, captura y errores existentes.
7. **Publicación y periodicidad:** se fijó espera máxima de 20 ms al publicar
   eventos; el tick temporal agregado para comprobar el calendario se retiró
   después de que el usuario informó completada esa comprobación.
8. **Limpieza:** se retiraron modos, app_prueba_*, selector y sketch externo
   de sensor obsoleto. Se conservaron pruebas automatizadas y evidencia histórica.
9. **Cola de eventos:** se ensayó longitud 1 sin problemas observados por el
   usuario. Se restauró longitud 4 por margen conservador ante ráfagas.
10. **Memoria y cierre:** se analizaron las capturas R1 y se mantuvieron
    reservas de pila/heap. Se comentaron las tareas, funciones, drivers,
    contratos y ports, verificando que no cambiara la lógica ejecutable.

Los registros de etapas anteriores siguen en [pruebas](pruebas/README.md).
Sus modos, comandos y cifras describen aquella etapa, no instrucciones para
restaurar código retirado. El contexto previo a la limpieza quedó en
[histórico](historico/contexto-antes-limpieza-19-oct.md).

## 4. Flujo breve del sistema

```mermaid
flowchart LR
  P[Periódica] --> A[Adquisición común]
  B[Botón] --> A
  A --> S[Sensor: mutex y captura por timers]
  S --> A
  A --> Q[q_eventos: 4 copias]
  RX[UART RX: encuadre y comandos] --> Q
  Q --> C[Control: estado y umbrales]
  C --> L[q_led: última orden]
  L --> LED[Tarea LED]
  C --> TXQ[Cola de tramas TX]
  RX --> TXQ
  TXQ --> TX[Tarea UART TX]
```

**Una medida:** Periódica o Botón asignan ID y llaman al driver. El driver
toma su mutex, respeta la separación, arma TIM1 y dispara con TIM3. La ISR
entrega fin de captura; el lector convierte/valida, limpia y libera el mutex.
App copia el resultado a q_eventos. Control conserva el estado que corresponde,
actualiza el buzón LED si cambia la frecuencia y encola telemetría.

**Un comando:** USART2 recibe bytes por ISR y el driver los copia con
secuencia. RX encuadra y valida sintaxis; Control recibe el comando completo,
consulta/aplica estado y encola la respuesta. UART TX transmite una trama
por vez y duerme esperando fin por interrupción.

**Un fallo:** el driver devuelve un código; Control conserva la última
válida y su frecuencia. Una línea serial dañada se descarta hasta terminador.
Una cola llena puede ocasionar descarte contado; no hay garantía de entrega
ni reintento automático. ACK confirma configuración aplicada, no recepción remota.

## 5. Organización que se entrega

```text
Core/                       Arranque, handles, IRQ y hooks generados
Proyecto/App/Inc y Src/      Aplicación final y contratos internos
Proyecto/Drivers/            Drivers propios led/us015/boton/uart
Drivers/ y Middlewares/     Bibliotecas ST/CMSIS y FreeRTOS
tools/esp8266/               Puente UART
tools/openocd/               Ayudas de depuración y lectura de memoria
tests/                      Bancos de software fuera del firmware
docs/                       Arquitectura, protocolo, evidencia y LaTeX
```

La dependencia es App → API pública → port → HAL/registros. Los tipos
públicos no exponen handles HAL. Core configura la plataforma; los ports
la adaptan al contrato del driver. Las variables diagnósticas no se utilizan
para comunicar órdenes ni resultados entre tareas.

### Recorrido recomendado del código comentado

| Orden | Fuente | Qué conviene explicar al leerlo |
| ---: | --- | --- |
| 1 | [app.c](../Proyecto/App/Src/app.c) | Entrada desde main y foto de heap previa al scheduler. |
| 2 | [app_integracion.c](../Proyecto/App/Src/app_integracion.c) | Recursos, seis bucles, prioridades, bloqueos, despacho de eventos y errores. |
| 3 | [app_adquisicion.c](../Proyecto/App/Src/app_adquisicion.c) | Rutina común, ID, resultado vs publicación y copia del evento. |
| 4 | [app_control.c](../Proyecto/App/Src/app_control.c) | Orden modular, válida/intento separados y cálculo del LED. |
| 5 | [serial_linea.c](../Proyecto/App/Src/serial_linea.c) y [app_protocolo.c](../Proyecto/App/Src/app_protocolo.c) | Encuadre frente a gramática; sintaxis frente a rangos; formatos completos. |
| 6 | [app_uart_tx.c](../Proyecto/App/Src/app_uart_tx.c) | La App posee el bucle y el driver una operación de transmisión. |
| 7 | [us015.c](../Proyecto/Drivers/us015/Src/us015.c) y [port_us015.c](../Proyecto/Drivers/us015/Src/port_us015.c) | Presupuesto único, mutex/cola, captura secuencial, wrap y cierre. |
| 8 | [boton.c](../Proyecto/Drivers/boton/Src/boton.c) y [port_boton.c](../Proyecto/Drivers/boton/Src/port_boton.c) | Aviso de flanco frente a pulsación estable; presión/liberación sin historial. |
| 9 | [uart_driver.c](../Proyecto/Drivers/uart/Src/uart_driver.c) y [port_uart_driver.c](../Proyecto/Drivers/uart/Src/port_uart_driver.c) | Copias, vida de buffers IT, continuidad RX y cancelación sólo TX. |
| 10 | [led.c](../Proyecto/Drivers/led/Src/led.c) y [port_led.c](../Proyecto/Drivers/led/Src/port_led.c) | Operación lógica inmediata frente a polaridad/pin privado. |

Los headers comentan contexto de uso, unidades, propiedad y significado
de retorno. Los .c explican los pasos que coordinan estado, esperas e ISR;
no se agregaron instrucciones ni nuevas funciones para documentarlos.

## 6. Parámetros finales y sus motivos

| Tarea | Prioridad nativa | Pila, palabras | Espera principal |
| --- | ---: | ---: | --- |
| Botón | 3 | 384 | Pulsación, hasta 1000 ms por llamada. |
| Periódica | 2 | 384 | Calendario de 3000 ms y adquisición. |
| LED | 2 | 256 | Orden o vencimiento del semiperíodo. |
| Control | 1 | 384 | Evento, portMAX_DELAY. |
| UART RX | 1 | 384 | Byte, presupuesto total 20 ms. |
| UART TX | 1 | 256 | Trama, hasta 1000 ms; fin IT hasta 250 ms adicionales. |

Las tareas de mayor prioridad se bloquean en sus esperas y permiten ejecutar
a las demás. Prioridad no reemplaza exclusión del sensor ni garantiza tiempos
absolutos. NVIC usa otra escala: sensor/UART/botón en 5, kernel en 7.

| Recurso | Configuración final | Motivo |
| --- | --- | --- |
| q_eventos | 4 elementos de 32 bytes, FIFO, espera de publicación 20 ms. | Margen conservador para eventos pendientes; sin reserva por productor. |
| q_led | 1 orden de 4 bytes, overwrite. | Sólo interesa la orden vigente. |
| TX | 4 tramas, hasta 96 bytes útiles, elemento 98 bytes; productores con espera 0. | Copia completa y desacople del enlace lento. |
| RX | 64 elementos de 8 bytes, byte/secuencia, ISR sin espera. | Desacople y detección de pérdidas. |
| Sensor | Mutex y cola de fin 1; lectura App 200 ms, intervalo mínimo 100 ms. | Una transacción completa, con cierre antes de liberar. |
| Botón | Mutex y binario de cambio; antirrebote 30 ms. | Agrupar flancos sin convertir rebotes en pulsaciones. |
| UART | Mutex lector RX y binario de fin TX. | Un consumidor lógico por sentido y espera de hardware sin sondeo. |

Son tres mutex y dos semáforos binarios. La cola de fin de sensor contiene
datos, por lo que no se describe como otro semáforo de fin.

### Funciones FreeRTOS que aparecen en el código

| Función o familia | Para qué se usa aquí |
| --- | --- |
| xTaskCreate | Crear las seis tareas antes del scheduler; recibe función, pila en palabras, argumento y prioridad. No ejecuta el bucle sincrónicamente en init. |
| vTaskDelayUntil | Bloquear Periódica hasta su siguiente referencia absoluta; actualiza su calendario. |
| vTaskDelay | Ceder CPU durante un intervalo relativo: separación mínima del sensor o reintento después de ciertos fallos. |
| xQueueCreate / xQueueSend / xQueueReceive | Crear almacenamiento de elementos copiados, publicar y esperar/retirar una copia. El timeout limita cuánto se permite bloquear por esa operación. |
| xQueueOverwrite | Reemplazar la orden del buzón LED de longitud 1; no se usa para q_eventos. |
| xSemaphoreCreateMutex | Crear exclusión entre llamadas de tarea, con herencia de prioridad; no se entrega desde ISR. |
| xSemaphoreCreateBinary | Crear aviso de cambio del botón o de fin TX; no transporta datos ni cuenta un historial ilimitado. |
| xSemaphoreTake / xSemaphoreGive | Obtener/esperar y devolver/señalar; los drivers calculan remanente cuando varias esperas comparten un presupuesto. |
| xQueueSendFromISR / xSemaphoreGiveFromISR | Avisar desde interrupción sin espera, respetando prioridad NVIC; portYIELD_FROM_ISR solicita cambio de contexto si corresponde. |
| taskENTER_CRITICAL / taskEXIT_CRITICAL | Proteger fotos o cambios breves frente a las ISR que pueden llamar al kernel; nunca cubrir la espera completa ECHO/TX. |
| xTaskGetTickCount / variante FromISR | Leer tiempo del kernel; se usa para plazos de ms, no para medir microsegundos de ECHO. |
| uxTaskGetStackHighWaterMark | Obtener mínimo libre histórico de pila en palabras, publicado como foto para debugger. |
| xPortGetFreeHeapSize / xPortGetMinimumEverFreeHeapSize | Foto de heap actual en init y mínimo histórico observado; no representan toda la RAM libre. |
| vTaskSuspend | Detener la tarea LED o Botón ante errores internos de API; no implementa recuperación automática. |

Una tarea bloqueada no mantiene la CPU ocupada. El scheduler puede ejecutar
otra que esté lista; eso es distinto de esperar activamente un flag HAL.
El tick de 1 ms permite interpretar los plazos del código en milisegundos.

## 7. Hardware y protocolo

| Función | Conexión/periférico |
| --- | --- |
| TRIG | PA6/TIM3_CH1, PWM2/OPM, pulso nominal de 50 µs. |
| ECHO | PA10/TIM1_CH3, 1 MHz, subida/bajada secuencial, filtro 4. |
| Adaptación ECHO | 10 kΩ en serie y 18 kΩ a GND en el nodo PA10. |
| LED | PB12 activo alto, resistencia de 330 Ω. |
| Botón | PB13 a GND, pull-up, EXTI13 ambos flancos. |
| UART | USART2 PA2/PA3 ↔ D5 RX/D6 TX del NodeMCU, GND común. |
| Depuración | PA13/PA14 por SWD; no es transporte UART. |

HSI de 8 MHz sin PLL. TIM4 mantiene el tiempo HAL y SysTick el kernel a
1000 Hz. TIM1 de 16 bits tiene ventana absoluta de 65,536 ms: desborde
sin subida se clasifica SIN_ECO, con subida RANGO. Timeout software con
subida es ECO_INCOMPLETO. No se reintrodujeron resets RCC ni captura dual.

El protocolo recibe ASCII imprimible, hasta 63 caracteres, CR/LF/CRLF y
plazo parcial de 200 ms observado por tarea. Las respuestas terminan en LF.

```text
MEAS,<id>,<mm>,<origen>
ERR,SENSOR,<id>,<codigo>,<origen>
STATUS,<valida>,<id_valida>,<mm>,<origen_valida>,<edad_ms>,<id_ultimo>,<resultado_ultimo>,<origen_ultimo>,<u1>,<u2>,<semiperiodo_ms>
ACK,SET_THRESH,<u1>,<u2>
```

Los códigos, campos, ejemplos y descartes están en el
[contrato completo](protocolo-uart.md). Los umbrales viven en RAM y reiniciar
restablece 200/600. Los IDs son de solicitud y no una marca de tiempo.

## 8. Evidencia de software del cierre

Después de comentar los 31 fuentes/headers propios se comprobó que sus
tokens, excluyendo comentarios y espacios, coinciden con la referencia
previa. La imagen binaria extraída del build aislado también resultó
idéntica antes/después: el cierre no cambia el comportamiento compilado.
El ELF con información de depuración puede cambiar por las nuevas líneas.

| Banco ejecutado | Comprobaciones correctas |
| --- | ---: |
| App: Control / adquisición / tareas / protocolo / integración | 114 / 46 / 112 / 238 / 557 |
| Sensor: driver / port | 72 / 62 |
| Botón: driver / port | 50 / 15 |
| UART: driver / port | 141 / 45 |
| Total C con dobles en ARM emulado | 1452 |
| Init con kernel real y ports simulados | 20 |

Además pasó tests/ports: cuatro ports sin main.h/headers App transitivos
y mapeos privados de LED/botón/ECHO concordantes con el IOC. El build aislado
pasó sin errores ni warnings, con Wall/Wextra/Werror en código propio y
App libre de dependencias HAL/main.h transitivas.

Tamaños del build: text 38976, data 96, bss 15936 bytes. El banco de init
aislado dejó 992 bytes libres; el banco ejecutado sobre el ELF local de
CubeIDE había dado 1000. Se mantienen ambos resultados separados de la
captura física. Los comandos reproducibles están en [tests/app](../tests/app/README.md),
[sensor](../tests/us015/README.md), [botón](../tests/boton/README.md),
[UART](../tests/uart/README.md) y [ports](../tests/ports/README.md).

Estos bancos no validan electricidad, señal acústica, scheduler concurrente
en placa ni recepción remota. No se convierten sus conteos en evidencia física.

## 9. Evidencia aportada en placa

El usuario confirmó medición, lectura por botón y periódica, comandos,
recuperación de errores del sensor y detección de comandos inválidos.
También informó que el ensayo de q_eventos con un lugar no mostró problemas;
la decisión final fue mantener cuatro.

En la captura R1 informó unos cinco minutos con pulsaciones repetidas,
Periódica, comandos erróneos y GET_STATUS. La siguiente tabla convierte los
mínimos libres registrados por las tareas, con palabras de 4 bytes:

| Tarea | Reserva, bytes | Mínimo libre, bytes | Porcentaje libre |
| --- | ---: | ---: | ---: |
| Periódica | 1536 | 1148 | 74,74 % |
| Botón | 1536 | 1144 | 74,48 % |
| Control | 1536 | 856 | 55,73 % |
| LED | 1024 | 816 | 79,69 % |
| UART RX | 1536 | 1108 | 72,14 % |
| UART TX | 1024 | 704 | 68,75 % |

Heap libre tras init y mínimo copiado por Control: 1000 bytes.
app_rtos_error: ninguno. Se observaron 69 pulsaciones, tres errores de
comando, un comando procesado y 114 tramas encoladas/enviadas. Los descartes
y fallos mostrados estaban en cero. Control tuvo mayor uso relativo de
pila; TX el menor margen absoluto. Se conservaron las reservas.

La [captura R1](pruebas/23-memoria-bajo-carga.md) detalla símbolos y alcance.
No incluye heap libre actual, MSP, fragmentación ni todos los caminos.
No identifica por sí sola el ELF cargado ni prueba todas las ráfagas.
Las 114 tramas incluyen respuestas y medidas por ambos orígenes; no se
interpretan como 114 mediciones periódicas ni una medida exacta del período.

## 10. Estado de entrega y continuidad

El resultado actual es la versión final funcional, con fuentes comentados,
documentación, protocolo y evidencia trazable. Los diagnósticos y las
comprobaciones quedan disponibles para repetir o ampliar pruebas, sin
agregar nuevas tareas ni comandos de ensayo al producto.

La rama de trabajo es docs/arquitectura-funcionamiento-protocolo; conserva la
versión limpia. Por pedido del usuario, feature/arquitectura-freertos quedó
como referencia previa a la limpieza en 62094f2. El último publicado de la
rama documental previo a este cierre es 6a05a74. El usuario solicitó commit
y push de los comentarios, memoria, LaTeX y cierre; el identificador de esa
publicación debe consultarse en git log y la rama remota.

Para continuar: leer README/CONTINUAR, confirmar rama y cambios locales,
refrescar CubeIDE y compilar. No regenerar IOC para sincronizar, no descartar
preferencias personales ni confundir un build nuevo con firmware ya cargado.

Documentos principales:

- [Arquitectura](arquitectura-actual.md): módulos, tareas, comunicaciones y propiedad.
- [Funcionamiento](funcionamiento-actual.md): uso, LED, errores y comprobación manual.
- [Protocolo](protocolo-uart.md): contrato de comunicación detallado.
- [Memoria](pruebas/23-memoria-bajo-carga.md): datos físicos R1 y cómo repetirlos.
- [Ensayo de cola](pruebas/24-eventos-cola-uno.md): resultado y decisión de conservar cuatro.
- [Decisiones en LaTeX](latex/decisiones-de-diseno.tex): documento independiente para Overleaf.

El cierre describe el producto y la evidencia lograda; no atribuye al equipo
pruebas físicas o precisión no informadas ni a la emulación resultados de placa.
