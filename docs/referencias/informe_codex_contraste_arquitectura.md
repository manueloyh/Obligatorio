# Informe de implementación para el chat de arquitectura

El [cierre final](../cierre-final-desarrollo.md) reúne la evolución y el
producto. La revisión final agregó comentarios a31fuentes/headers de App,
drivers y ports;1452checks C y20de init pasaron, además de capas/ports.
Se verificaron tokens e imagen binaria iguales: no se alteró la lógica.

Confirmación posterior19/10 del usuario: en placa mide, responde al botón y
periódicamente, responde comandos, se recupera de errores del sensor y detecta
comandos inválidos. Esto actualiza las menciones de validación funcional
pendiente de este registro. Primera captura física de memoria recibida:
usuario informó unos5minutos con botón repetido, Periódica, comandos erróneos
y GET_STATUS. Las seis pilas conservaron más de la mitad libre según sus
fotos; heap init/mínimo copiado1000bytes, sin hook RTOS ni descartes/fallos
mostrados. Ver [tabla y alcance de R1](../pruebas/23-memoria-bajo-carga.md).
Las cifras de bancos anteriores se conservan como historia; no son esta captura.

Limpieza posterior19/10: se conserva sólo la aplicación final de seis tareas.
Se retiraron selector, app_prueba_*, comandos temporales y ensayo de sensor ESP.
serial_linea reemplaza serial_prueba conservando el encuadre63/200ms. Los
resultados de integración originales se mantienen como historia; la evidencia
de limpieza está en [etapa21](../pruebas/21-limpieza-version-final.md) y la
verificación vigente en [etapa22](../pruebas/22-retiro-ticks-periodica.md).

19/10/2026. Referencia: [arquitectura_freertos_completa.md](arquitectura_freertos_completa.md),
apartados1–23 y decisiones D01–D40. Este informe sustituye el contraste previo:
las brechas de código allí identificadas se implementaron por pedido del usuario.
El usuario autorizó además concretar el protocolo simple de consulta/configuración.

Actualización posterior al cierre62094f2: por pedido del usuario, publicar
resultados/comandos ahora espera hasta20ms con cola llena. La tabla de §6
describe la política vigente; las mediciones de §10 pertenecen a la integración
anterior. Ver [etapa19](../pruebas/19-eventos-espera-acotada.md) para la revisión.

Actualización vigente: se retiró inicio_tick tras la comprobación del período
informada por el usuario. MEAS y ERR,SENSOR terminan con el origen P/B.
El evento vuelve a32bytes y el banco init deja992bytes. Ver
[etapa22](../pruebas/22-retiro-ticks-periodica.md); la etapa20 y §10 son históricos.

## 1. Versión y alcance

Repositorio local `C:/Dev/Obligatorio`, rama `feature/arquitectura-freertos`.
La base es `096c90c4371f5445848fac8863bc873fb71bdc50`, enviada anteriormente a
GitHub a pedido del usuario. Este informe integra el cierre19/10, cuya publicación
con commit/push fue autorizada: reúne la integración ya realizada y la
documentación del reemplazo por HC-SR04. El hash se consulta en git log de
esta rama. Al preparar el cierre, origin todavía apuntaba a la base096c90c.
Las preferencias `.settings/stm32cubeide.project.prefs` ya estaban modificadas;
no se tocaron ni se incluyen. La especificación conserva su cuerpo original
y recibe una nota de cierre que enlaza el estado implementado.

Quedó implementada una única aplicación de seis tareas, sin selector de modos.
Las variantes8/9 y los ensayos1..7 pertenecen a las etapas históricas.
No se cargó firmware, operó hardware ni modificó la depuración del usuario.
Los builds aislados no sobrescribieron `Debug/Obligatorio.elf`.

El equipo sustituyó físicamente US-015 por **HC-SR04** y reportó mejora notable.
Tras auditoría el usuario decidió no cambiar el driver, nombres, tiempos,
clasificación de errores ni arquitectura. Ver [auditoría](../pruebas/18-hc-sr04-compatibilidad.md),
[arquitectura actual](../arquitectura-actual.md) y
[funcionamiento actual](../funcionamiento-actual.md).

Se revisó la documentación propia del repositorio y las referencias académicas,
incluidos históricos: ver [registro de lectura](lectura-documentacion-19-oct.md).
Las etapas antiguas no son órdenes para restaurar código sustituido.

## 2. Brechas resueltas

| Contraste anterior | Implementación actual |
| --- | --- |
| Sólo cuatro tareas finales | App crea siempre Periódica, Botón, Control, LED, UART RX y UART TX. |
| Driver UART creaba TX privada | Sin xTaskCreate en driver; App crea TX. |
| Estado inicializado tras arrancar Control | Inicialización privada antes del scheduler. |
| Origen de válida confundible con último intento | origen_ultima_valida independiente. |
| Sólo eventos de sensor | Sobre tipado con sensor, consulta y umbrales. |
| Consulta/configuración ausentes | GET_STATUS y SET_THRESH procesados por Control. |
| Umbrales sin recalculo LED | Validación de ambos y recalculo inmediato con válida almacenada. |
| RX final indefinida | Límite63, CR/LF/CRLF, plazo200ms y descarte hasta terminador. |
| Respuestas sin contrato | MEAS/STATUS/ACK/ERR documentados y limitados a96bytes. |
| Seis pilas no dimensionadas | Reserva App8192bytes y medición de heap de init en ELF. |
| Banco imitaba defaultTask con prioridad1 | Wrapper CMSIS real y comprobación de prioridad nativa3. |
| Tamaño de evento supuesto | Layout medido desde DWARF y colas del ELF. |

Esto completa la integración de software solicitada; no representa aprobación
física de fases ni validación del scheduler concurrente en placa.

## 3. Organización y propiedad

Aplicación → API pública del driver → port → HAL. App no incluye HAL/main.h,
no maneja registros ni usa fotos diagnósticas para comunicar tareas.

| Módulo | Responsabilidad |
| --- | --- |
| app.c | Arranque de la única aplicación final. |
| app_integracion.c | Objetos, seis tareas, despacho de eventos y diagnóstico. |
| app_adquisicion.c | Rutina común, ID de solicitud, llamada US-015 y copia de resultado. |
| app_eventos.h | Sobre tipado para q_eventos. |
| app_control.c/h | Lógica pura de estado, configuración y cálculo LED. |
| app_protocolo.c/h | Parser estricto y formato de respuestas finales. |
| app_uart_tx.c/h | Bucle App del consumidor único TX. |
| serial_linea.c/h | Encuadre final con plazo200ms; sin comandos temporales. |
| uart_driver.c/h | Colas, copias, sincronización IT y procesamiento de una trama. |
| tests/app | Bancos C, build reproducible e inspección de init del ELF. |

Botón y Periódica llaman directamente la misma adquisición. El mutex del
driver protege la transacción completa. No se añadió otro mutex de sensor,
tarea intermediaria ni cola de solicitudes de medición.

```mermaid
flowchart LR
  P[Periódica] --> A[Adquisición común]
  B[Botón] --> A
  A --> S[API US-015]
  A --> Q[q_eventos: copias]
  R[UART RX: encuadre y parser] --> Q
  Q --> C[Control: estado y configuración]
  C --> L[q_led: última orden]
  L --> T[Tarea LED]
  C --> X[Cola TX del driver]
  R --> X
  X --> U[Tarea UART TX de App]
```

## 4. Tareas, prioridades y arranque

| Tarea | Prioridad nativa | Pila, palabras | Espera habitual |
| --- | ---: | ---: | --- |
| Botón | 3 | 384 | Pulsación hasta1000ms, antirrebote y adquisición bloqueante. |
| Periódica | 2 | 384 | Adquisición y vTaskDelayUntil cada3000ms. |
| LED | 2 | 256 | Orden o vencimiento del semiperíodo. |
| Control | 1 | 384 | q_eventos con portMAX_DELAY. |
| UART RX | 1 | 384 | Cola RX hasta20ms; pausa20ms ante fallo de API/rearme. |
| UART TX | 1 | 256 | Cola hasta1000ms y fin IT hasta250ms adicionales. |

Total2048palabras=8192bytes App. Las lectoras bajaron de512 a384palabras para
sumar UART sin cambiar heap12288 ni linker64KiB/20KiB. Son reservas iniciales,
no márgenes medidos en ejecución. IRQ sensor/UART/botón5, tick7, NVIC3bits y
límite FromISR5 se conservan. Los cuatro ports, timers, reloj e IOC no cambiaron.

Arranque previo conservado: hardware → defaultTask CMSIS → app_init → scheduler.
Control tiene estado preparado antes de crear tareas. DefaultTask existe
transitoriamente con128palabras y prioridad nativa3 (traducción CMSIS de
osPriorityNormal); su cuerpo existente llama vTaskDelete(NULL). Idle recupera
su memoria al ejecutarse. Idle tiene TCB/pila estáticos. No se agregó una
séptima tarea funcional ni se modificó Core para retirar esa creación.

Init fallido devuelve false y main entra en Error_Handler; sin rollback completo
ni reintento parcial. Error no-timeout de botón suspende esa tarea. Error de
API LED intenta apagar y suspende LED. Error de sensor produce evento y deja
seguir leyendo. El bloqueo de tareas usa FreeRTOS, sin HAL_Delay.

## 5. Estado, orden y adquisición

Control es el único escritor operativo de su instancia privada. El arranque
la inicializa y el diagnóstico expone una copia para debugger. Se separan
última válida y sus origen/tick/ID del resultado/origen/ID del último intento
conocido. Error conserva distancia y frecuencia válidas. Sin válida, LED OFF;
STATUS informa ausencia con flag, sin inventar una medida0mm.

Se mantiene D31: ID uint32 asignado en sección crítica breve al admitir la
solicitud en App, antes del driver. Incluye errores sin TRIG. No es el contador
de capturas del driver. La comparación modular admite wrap y exige separación
menor a2^31 solicitudes.

Consecuencia: si solicitud1 es preemptada antes del driver,2 puede medir primero
y1 físicamente después. Control considera2 más nueva. Es orden de solicitud,
no del pulso físico. Una válida atrasada puede completar el cache sin borrar
un error posterior como último intento. Eventos descartados no son conocidos
por Control. Los contadores de Control cuentan eventos recibidos.

Periódica lee inmediatamente y conserva calendario de3000ms. Botón no lo
reinicia. Si se atrasa más de un período, vTaskDelayUntil puede recuperar
calendario sin esperar; no se añadió omisión de activaciones vencidas. Driver
conserva mínimo100ms entre disparos y presupuesto total200ms. No hay backlog
de pulsaciones breves ocurridas mientras Botón está midiendo.

## 6. Colas, tamaños y saturación

| Canal | Layout comprobado en ELF | Política |
| --- | --- | --- |
| q_eventos | 4 ×32bytes | Copia, espera máxima20ms, pérdida contada al vencer, sin reintento manual. |
| q_led | 1 ×4bytes | Overwrite de orden vigente, sin historial. |
| TX driver | 4 ×98bytes | Hasta96bytes útiles más longitud; copia completa. |
| RX driver | 64 ×8bytes | Byte y secuencia; discontinuidad tras pérdida/error. |

QueueDefinition ocupa72bytes por cola en este ELF; además hay metadatos y
alineación del asignador. **Corrección del informe anterior:** el evento de
sensor solo del commit base ocupaba28bytes, no32, por enums compactos del
compilador. El sobre tipado de62094f2 ocupaba32; el diagnóstico temporal lo
llevó a36 y su retiro lo devuelve a32. No se cambió ABI para forzarlo.

Resultado perdido: fallo del productor; sin actualización de Control ni
telemetría. Comando no encolado: eventos_descartados_rx e intento de
ERR,EVENT_QUEUE; no se aplica. TX llena: fallos_envio_control/rx, sin bloquear
ni reintentar. Estas pérdidas incluyen STATUS/ACK/ERR.

Capacidad4 y espera máxima20ms son la política vigente, con descarte contado
si vence el plazo. En62094f2 el descarte era inmediato; se actualizó por pedido
posterior del usuario. No se afirma
entrega garantizada ni dimensionamiento bajo cualquier ráfaga. La carga real
puede justificar revisar capacidad posteriormente.

APP_EVENTOS_ESPERA_PUBLICAR_MS centraliza el plazo para ambos productores de
sensor y RX. El mutex del sensor está libre antes de bloquear por cola; la
publicación suma hasta20ms al presupuesto de lectura200ms. Control mantiene
prioridad1: bloquear al productor cede CPU, sin modificar prioridades. TX
mantiene envío0. La espera no garantiza espacio frente a sobrecarga sostenida.

## 7. Protocolo y configuración

Contrato completo: [protocolo-uart.md](../protocolo-uart.md). GET_STATUS consulta
cache. SET_THRESH,U1,U2 valida20<=U1<U2<=4000mm y aplica ambos en Control.
No mide para responder ni persiste en Flash. Los límites son una elección de
software, no rango físico certificado. Defaults200/600mm y semiperíodos
100/250/1000ms (5/2/0,5Hz). Frecuencias/período de adquisición no configurables.

Tramas: MEAS,id,mm,origen; ERR,SENSOR,id,codigo,origen; ACK,SET_THRESH,u1,u2;
ambos orígenes usan ese formato sin tick adicional. STATUS conserva
flag, válida/origen/edad, último intento/resultado/origen, umbrales
y semiperíodo. Final LF, máximo96bytes. N indica ausencia de intento, '-' origen
ausente. ID0 puede ser real tras wrap. Formateadores rechazan truncamiento;
los bancos cubren campos máximos, falta de válida y separación de orígenes.

RX acepta ASCII imprimible, CR/LF/CRLF y63caracteres. Se conservó el buffer64
probado en lugar de ampliar a64 caracteres propuestos. El plazo200ms se mide
al consumir bytes, sin timestamp físico. Tras error descarta hasta terminador;
evita notificar cada pérdida adicional de esa línea. Los comandos temporales
y el plazo1000ms fueron retirados durante la limpieza.

Cambiar umbrales recalcula LED con la válida previa. Si cambia semiperíodo,
LED inicia nueva fase encendida; si no, mantiene fase. No se garantiza ausencia
de jitter/deriva. ACK se intenta después de aplicar: si se pierde por TX llena,
el estado sigue cambiado y se consulta con GET_STATUS.

Puente ESP transparente y sin Wi-Fi; sólo se actualizó su banner a GET_STATUS.
PING/ECO/ESTADO/CONFIG fueron retirados; sólo se conserva el protocolo final.

## 8. UART sin tareas ocultas

uart_init crea recursos/port. uart_procesar_tx(dev,espera_cola_ms) consume una
trama: cola0..1000ms y hasta250ms adicionales por fin IT. UART_TIMEOUT indica
cola vacía; UART_ERR_TX indica trama consumida y fallida, sin reintento.
Guarda privada rechaza segundo consumidor concurrente con UART_ERR_OCUPADO.

Buffer vivo hasta completar/cancelar; limpieza de avisos tardíos, contadores
y cancelación sólo TX conservados, sin abortar RX ni borrar pending compartido.
UART_OK confirma el periférico, no un acuse remoto. App continúa tras éxito,
fallo TX o cola vacía; pausa20ms ante error contractual. App crea TX a1,
según la arquitectura final.

## 9. Correspondencia con D01–D40

| Decisiones | Estado actual y límites |
| --- | --- |
| D01–D06 | Capas, seis tareas/prioridades, rutina común y mutex único en código. |
| D07–D09 / D40 | Calendario, botón adicional y ausencia de backlog conservados. |
| D10–D16 | Estado previo al scheduler, metadatos, eventos y LED con recalculo. |
| D17–D20 | Puente/mapeo conservados; RX/TX de App, IT/colas en driver. |
| D21–D24 | Sensor simplificado, ports, timers, reloj y NVIC sin cambios. |
| D25–D27 | Consulta/configuración y respuestas concretadas por autorización. |
| D28 | Por pedido posterior se retiraron modos y ensayos: única aplicación final. |
| D29–D30 | Usuario pidió implementar lo identificado; software verificado, aceptación física por fases pendiente. |
| D31–D33 | Orden de solicitud, colas4/drop y valores iniciales documentados como elecciones concretas. |
| D34–D36 | Gramática, RX200ms/63chars y API TX pública implementados. |
| D37 | Reservas y heap init comprobados; high-water/carga física pendientes. |
| D38 | defaultTask transitoria conservada; banco CMSIS corregido, Core sin cambios. |
| D39 | Informe y documentación de continuación actualizados. |

No se marcan aprobadas físicamente las fases de §19.6. La autorización de
implementar no transforma simulación en aceptación de hardware.

## 10. Evidencia nueva

Todos estos bancos pasaron con C real compilado para ARM y ejecutado en Unicorn:

| Suite | Checks |
| --- | ---: |
| App Control / adquisición / tareas locales | 114 / 29 / 101 |
| Protocolo / tareas finales | 133 / 557 |
| UART driver / port / parser de ensayo | 141 / 45 / 214 |
| Sensor driver / port | 72 / 62 |
| Botón driver / port | 50 / 15 |
| Arranque HSI | 15 |

Total1548 comprobaciones C. Cuatro ports pasan control de compilación/mapeo.
Nueve modos App pasan Wall/Wextra/Werror y dependencias sin HAL/main.h.
Los bucles usan dobles, no scheduler real. UART prohíbe crear tareas en driver
y prueba reentrada, copias, cancelación, saturación, fallos IT y preservación RX.
RX final prueba pérdidas repetidas, recuperación, timeout y cola de eventos llena;
Control prueba configuración aplicada aun con ACK perdido por TX llena.

GCC13.3, builds Debug aislados sin errores ni warnings:

| Modo | text | data | bss | Heap libre/mínimo del banco init |
| --- | ---: | ---: | ---: | ---: |
| 7 | 39140 | 192 | 15776 | No medido en esta integración |
| 8 | 31836 | 16 | 15592 | 4992 / 4992bytes |
| 9 | 38980 | 96 | 15936 | 992 / 992bytes |

Init ejecuta kernel/heap reales con ports simulados:14checks para8 y20 para9,
usando CMSIS real y sus prioridades. No inicia scheduler ni ejecuta Idle o
defaultTask. bss incluye heap12288 e Idle estático. Los .su son marcos por
función, no profundidad máxima ni margen de stacks/MSP bajo carga.
El puente también compiló: NodeMCU1.0, coreESP8266 3.1.2.

Sin cargas ni pruebas físicas realizadas por el agente. El usuario aportó
después la observación cualitativa de mejora con HC-SR04; no agregó una matriz
completa ni valores de memoria/temporización. Las confirmaciones previas del
sensor simplificado, botón y LED se conservan dentro de su alcance; no se
transfieren automáticamente a la aplicación completa de seis tareas.

## 11. Próximo paso y discusión

El código solicitado está implementado. Sigue la [matriz de la etapa17](../pruebas/17-integracion-uart-final.md):
seis tareas simultáneas, botón concurrente, calendario, errores/recuperación,
comandos, pérdidas/reconexión, saturación y márgenes.

**992bytes antes del scheduler es un margen ajustado del banco**
(el diagnóstico temporal había reducido ese margen a976bytes). Medir heap
mínimo y high-water de las seis tareas bajo todos los caminos; no aumentar
heap/linker sin evidencia ni afirmar validación física por el emulador.
Evaluar jitter, pérdida por saturación y falta de backlog del botón contra el
uso real. Cambiar actualidad o garantías de entrega requeriría explicitar un
nuevo contrato, no asumir silenciosamente otro orden.

Para el otro chat: discutir estas elecciones y resultados junto al protocolo,
distinguiendo correcciones implementadas de ensayos pendientes. No hace falta
rediseñar las seis tareas ni volver a pedir la gramática ya autorizada.

## 12. Cierre HC-SR04: decisión de no modificar

El módulo físico actual es HC-SR04. El driver `us015` usa un protocolo de
TRIG/ECHO compatible y conserva mínimo100ms, pulso50µs, TIM1 a1MHz/16bits,
presupuesto200ms, conversión340m/s y rango20–4000mm. El reemplazo no genera
un nuevo driver ni altera prioridades, colas, protocolo o tareas.

La auditoría identificó una ventana al cambiar polaridad y la ambigüedad
diagnóstica entre overflow con subida (RANGO) y timeout software con subida
(ECO_INCOMPLETO). Algunas variantes documentan ECHO largo sin obstáculo,
también rechazado como RANGO. Se registran como límites conocidos: el usuario
decidió no implementar las mejoras opcionales propuestas. No quedan como
backlog autorizado para otro agente.

La limpieza permite otro intento cuando el sensor vuelve a responder; no
fuerza una entrada permanentemente alta ni certifica reconexión física. No
se reintroducen resets RCC, captura dual o reinicialización automática.
La mejora reportada no permite inferir exactitud, estabilidad prolongada ni
causa definitiva del comportamiento anterior.

Esta edición agrega documentación y comprueba coherencia/enlaces, sin cambios
adicionales en firmware ni repetición de los bancos ya registrados. El cierre
versiona también los cambios C/tests de la integración que estaban pendientes
de commit antes de la auditoría; son etapas distintas dentro del mismo entregable.

## 13. Uso de IA y responsabilidad de las pruebas

Codex asistió en el contraste documental, implementación de App/protocolo y
refactor TX, generación de bancos y ejecución de verificaciones software
registradas. También auditó compatibilidad HC-SR04 por lectura de fuentes y
fichas técnicas, y redactó la documentación del cierre.

El equipo decidió la arquitectura, autorizó el protocolo concreto y los cambios,
realizó el reemplazo físico e informó las observaciones de hardware. Codex
no operó placas ni midió ondas o exactitud. Las explicaciones y resultados
deben revisarse/comprenderse por el equipo para la defensa; la intervención de
IA no se oculta ni se utiliza para atribuir validaciones físicas inexistentes.
