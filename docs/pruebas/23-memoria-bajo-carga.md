# Validación funcional en placa y medición de memoria bajo carga

19/10/2026. El usuario confirmó que la aplicación en placa mide, responde
al botón y periódicamente, responde a los comandos, se recupera de errores
del sensor y detecta comandos inválidos. Esta confirmación es evidencia
funcional del usuario; no se inventan duración, precisión, contadores ni
una matriz exhaustiva a partir de ella.

**Primera captura de memoria en placa recibida:** el usuario informó unos
5 minutos de funcionamiento, pulsaciones repetidas, numerosas mediciones
periódicas, comandos erróneos y GET_STATUS. Los resultados están más abajo.
Se aprovechan los diagnósticos existentes; no se agregan tareas, colas,
comandos UART ni modificaciones al firmware para este procedimiento.

Actualización posterior: el usuario pospuso la medición y autorizó probar
directamente q_eventos de longitud1. Ver [etapa24](24-eventos-cola-uno.md).
No se obtuvo una captura de memoria con longitud4 antes de ese ensayo.
El ensayo ya cerró: el usuario informó que no hubo problemas con1 y pidió
restaurar4 por conservadurismo. El código volvió a4; posteriormente se retomó
memoria y se recibió la captura R1 descrita en este documento.

## Empezar por acá: lectura sencilla en CubeIDE

La idea es simple: **usar el sistema normalmente y después leer cuánto
espacio quedó libre**. Por ahora no hace falta usar GDB, instalar nada ni
modificar el código para leerlos. Si se retoma ahora, la cola está configurada
en4 tras cerrar el ensayo posterior; anotar siempre la variante medida.

1. Con tu sesión de depuración habitual y la placa ejecutando, dejala unos
   minutos midiendo. Usá el botón, comandos válidos e inválidos y el error/
   recuperación del sensor que ya probaste. No hace falta provocar otro
   tipo de falla ni saturar deliberadamente el enlace para esta primera foto.
2. Al terminar, dejá pasar varias mediciones periódicas, enviá GET_STATUS
   y esperá su respuesta. Esto ayuda a refrescar las fotos de las tareas.
3. En CubeIDE, pausá la CPU con **Suspend/Pause**. No hagas Reset ni Terminate:
   queremos conservar la historia desde el arranque. No envíes comandos UART
   mientras esté pausada.
4. Abrí la vista **Expressions**. Si no aparece, usá **Window → Show View →
   Other…** y buscá Expressions. Agregá estas cuatro expresiones, cada una
   por separado, mediante Add new expression:

   ```text
   app_integracion_diag
   uart_diag
   app_heap_libre_tras_init_bytes
   app_rtos_error
   ```

5. Expandí las dos primeras estructuras con su flecha. Los campos que
   interesan para esta primera captura son:

   | Dentro de | Campos a copiar |
   | --- | --- |
   | app_integracion_diag | pila_periodica, pila_boton, pila_control, pila_led, pila_uart_rx, heap_minimo_bytes |
   | uart_diag | pila_tx_libre_min_palabras |
   | Las otras dos expresiones | Valor de app_heap_libre_tras_init_bytes y app_rtos_error |

6. Compartí esos valores o una captura legible de Expressions, indicando
   aproximadamente cuánto tiempo funcionó y qué ejercitaste. Con eso podemos
   interpretar los márgenes sin que tengas que calcularlos manualmente.

**Cómo leer los nombres:** `pila_*` dice cuánto espacio libre mínimo quedó
en la pila de esa tarea, medido en palabras; una palabra son 4 bytes.
`heap_minimo_bytes` dice el mínimo libre del heap que copió Control.
`app_heap_libre_tras_init_bytes` es sólo la foto de arranque.
`app_rtos_error=0` indica que no se registró un hook de memoria/pila.

Si aparece “Failed to evaluate” o una variable no existe, anotar el mensaje:
hay que revisar los símbolos/ELF de la sesión. No hace falta cambiar el
firmware ni llamar funciones desde Expressions para obtener esta foto.

El resto del documento es referencia adicional. El script GDB es una
alternativa para reunir todos los datos en texto, no un requisito para empezar.

## Ensayo posterior de cola de eventos de longitud 1

El pedido inicial era medir primero con longitud4. El usuario luego decidió
posponer memoria y hacer directamente el ensayo de longitud1. Ese cambio
se probó y cerró en la [etapa24](24-eventos-cola-uno.md): el usuario no observó
problemas y decidió conservar longitud4 por margen conservador.
Se conservan seis tareas, prioridades y espera de publicación de20ms.
La primera medición posterior se registra como R1 más abajo;
no hay una captura real previa con4 para atribuirle una comparación medida.

Pasar de cuatro eventos de 32 bytes a uno reduce **96 bytes de almacenamiento
de elementos**. No cambia las reservas de pila de las tareas. Una cola más
corta tolera menos eventos pendientes; la espera de 20 ms puede permitir
que Control libere lugar, pero también puede vencer y perderse un evento.
Que el ensayo no muestre pérdidas no garantiza todas las ráfagas posibles.

## Qué vamos a medir

| Dato | Símbolo o fuente | Unidad e interpretación |
| --- | --- | --- |
| Heap libre al terminar init | app_heap_libre_tras_init_bytes | Bytes; foto anterior al scheduler. |
| Heap libre actual | heap_4.c: xFreeBytesRemaining | Bytes disponibles ahora en el asignador RTOS. |
| Heap mínimo histórico | heap_4.c: xMinimumEverFreeBytesRemaining | Menor cantidad disponible desde que se inicializó ese heap. |
| Foto del mínimo en Control | app_integracion_diag.heap_minimo_bytes | Bytes; copia tomada al terminar una iteración de Control. |
| Pila Periódica | app_integracion_diag.pila_periodica | Palabras libres mínimas observadas; reserva 384. |
| Pila Botón | app_integracion_diag.pila_boton | Palabras libres mínimas observadas; reserva 384. |
| Pila Control | app_integracion_diag.pila_control | Palabras libres mínimas observadas; reserva 384. |
| Pila LED | app_integracion_diag.pila_led | Palabras libres mínimas observadas; reserva 256. |
| Pila UART RX | app_integracion_diag.pila_uart_rx | Palabras libres mínimas observadas; reserva 384. |
| Pila UART TX | uart_diag.pila_tx_libre_min_palabras | Palabras libres mínimas observadas; reserva 256. |
| Fallos críticos | app_rtos_error | 0 ninguno; 1 memoria; 2 pila. |

Las pilas se miden con uxTaskGetStackHighWaterMark: el mínimo libre desde
la creación, no el libre instantáneo. En este Cortex-M3 cada palabra ocupa
4 bytes. Para una reserva R y mínimo observado H:

```text
Margen observado en bytes = 4 * H
Uso máximo estimado en bytes = 4 * (R - H)
Porcentaje libre observado = 100 * H / R
```

Una foto en cero puede estar sin actualizar; hay que comprobar que la tarea
haya recorrido su punto de muestreo antes de interpretarla como pila agotada.
Un valor mayor que la reserva indica una inconsistencia de símbolos/datos,
no memoria adicional disponible.

## Alternativa opcional: informe mediante GDB

1. Usar la sesión de depuración ya existente en CubeIDE, con el ELF Debug
   que corresponda exactamente al firmware cargado. Abrir otro ELF compilado
   después no demuestra que sus símbolos coincidan con la placa. Este paso
   no exige cargar una imagen ni iniciar otro OpenOCD.
2. Dejar ejecutar la aplicación durante el ensayo. Al terminar una etapa,
   esperar a que las tareas vuelvan a ejecutar sus puntos de muestreo.
3. Pausar la CPU desde CubeIDE y seleccionar su consola de comandos GDB
   (no el Monitor Serial ni la consola de OpenOCD). Ejecutar:

   ```gdb
   source C:/Dev/Obligatorio/tools/openocd/memoria.gdb
   memoria
   ```

4. Copiar la salida junto con la etapa realizada y el tiempo aproximado de
   ejecución. Si se continúa, reanudar desde el IDE y no enviar comandos
   seriales mientras la CPU esté pausada.

El [script](../../tools/openocd/memoria.gdb) sólo define un comando y hace
lecturas/printf; si el diagnóstico no está inicializado, avisa y no imprime
la tabla como si fuera un resultado válido. No conecta al target, no carga, no resetea, no cambia su
ejecución ni llama funciones del firmware. Usa símbolos privados de heap_4
para evitar evaluar funciones dentro de un kernel detenido. Las reservas
impresas son las de esta versión y deben ajustarse si se cambia su tamaño.

Si GDB no encuentra heap_4.c o los diagnósticos, comprobar el ELF y sus
símbolos; no ejecutar llamadas a funciones para suplirlo. Como alternativa,
expandir los campos de la tabla en Expressions/Variables. El mínimo copiado
en Control puede quedar atrasado respecto al valor privado del heap.

### Cuándo se actualizan las fotos de pila

- Periódica: después de adquisición/publicación y antes de vTaskDelayUntil.
- Botón: al terminar una espera normal o una adquisición.
- Control: después de procesar un evento; también copia el mínimo de heap.
- LED: al aplicar una orden o alternar. Si nunca tuvo válida, puede seguir
  esperando su primera orden sin haber actualizado la foto.
- RX: al terminar una iteración de recepción/procesamiento.
- TX: dentro de uart_procesar_tx, después de retirar la siguiente trama.
  La foto puede no incluir todavía el camino más exigente de esa misma
  transmisión; una trama posterior permite refrescarla.

Después del último camino exigente, dejar pasar varias lecturas periódicas
y enviar GET_STATUS para ejercitar/actualizar RX, Control y TX. Esperar la
respuesta antes de pausar. El high-water histórico conserva la huella de
uso de pila aunque esa función ya haya retornado.

## Secuencia de carga propuesta

Estos son pasos por ejecutar, no resultados nuevos:

| Etapa | Actividad | Registro |
| --- | --- | --- |
| A: funcionamiento habitual | Dejar correr al menos un par de minutos con medidas correctas y LED en las distintas bandas. | Primera salida de memoria; duración real y estado del sensor. |
| B: concurrencia | Intercalar pulsaciones con Periódica y GET_STATUS; cambiar umbrales con SET_THRESH y confirmar por STATUS. | Nuevos mínimos, hooks y descartes. |
| C: caminos de error | Con el montaje de prueba ya previsto, provocar errores del sensor y restablecerlo. Enviar un comando desconocido, umbrales invertidos y una línea demasiado larga; terminar con LF y comprobar una orden válida posterior. | Nuevos mínimos y respuestas de recuperación. |
| D: continuidad | Repetir la mezcla durante unos minutos, a un ritmo compatible con el enlace; enviar varias consultas después del último error y esperar telemetría. | Salida final y comparación con A/B/C. |

Las duraciones sugeridas ayudan a repetir el ensayo, no prueban cobertura
completa. Si se estudia saturación deliberada, registrarla como una etapa
separada: perder tramas por exceder la capacidad no demuestra falta de pila.
No hace falta cambiar cableado ni introducir fallos de alimentación para
medir estos caminos de software.

## Resultados reales R1: captura aportada por el usuario

19/10/2026. Tiempo informado: **unos 5 minutos**. Carga informada: botón
presionado repetidamente, muchas mediciones periódicas, comandos erróneos
y GET_STATUS. Son cuatro capturas de Expressions de CubeIDE, no un registro
continuo ni mediciones independientes para las etapas A/B/C/D propuestas.
El ensayo ocurre después de pedir restaurar cola4; las imágenes no muestran
directamente el objeto cola ni un identificador del ELF cargado.

### Pilas

Reservas de la aplicación actual: 384 palabras para Periódica/Botón/Control/RX;
256 para LED/TX. Cada palabra ocupa 4 bytes. El uso máximo se estima restando
el mínimo libre a la reserva; no es el uso instantáneo al pausar.

| Tarea | Reserva, bytes | Mínimo libre, palabras | Mínimo libre, bytes | Uso máximo estimado, bytes | Reserva libre |
| --- | ---: | ---: | ---: | ---: | ---: |
| Periódica | 1536 | 287 | 1148 | 388 | 74,74 % |
| Botón | 1536 | 286 | 1144 | 392 | 74,48 % |
| Control | 1536 | 214 | 856 | 680 | 55,73 % |
| LED | 1024 | 204 | 816 | 208 | 79,69 % |
| UART RX | 1536 | 277 | 1108 | 428 | 72,14 % |
| UART TX | 1024 | 176 | 704 | 320 | 68,75 % |

Todas las fotos muestran más de la mitad de la reserva libre. Control es
la tarea de mayor uso relativo (44,27 %); TX tiene el menor margen absoluto
(704 bytes), porque su reserva es menor. No hay evidencia de aproximación
al agotamiento en los caminos observados. Con este resultado se conservan
las reservas; no se justifica aumentarlas ni reducirlas automáticamente.

### Heap y hooks

| Dato visible | Valor |
| --- | ---: |
| app_heap_libre_tras_init_bytes | 1000 bytes |
| app_integracion_diag.heap_minimo_bytes | 1000 bytes |
| app_rtos_error | APP_ERROR_NINGUNO (0) |

El mínimo copiado por Control coincide con la foto de arranque: no se
observa un mínimo inferior en esa captura. No es una lectura del heap libre
actual ni prueba completa de ausencia de fugas. El heap RTOS es distinto
de toda la RAM libre; las pilas reservadas no se contabilizan de nuevo a
medida que crece su uso.

**Diferencia frente a la etapa22:** los992bytes pertenecen al ELF del build
aislado. Se ejecutó de nuevo check_init.py sobre el ELF local
Debug/Obligatorio.elf y pasó20checks, con cola4/elemento32bytes y
**1000/1000bytes libres/mínimos**, coincidiendo con la captura del usuario.
Ese banco sigue usando ports simulados y no ejecuta scheduler. Los dos
builds no deben confundirse; no se deduce la causa exacta de los8bytes de
diferencia ni se atribuyen a un fallo de la placa. Tampoco se verifica por
este banco la identidad binaria del firmware cargado.

### Contadores visibles en la misma entrega

| Grupo | Lectura |
| --- | --- |
| Estado | inicializada=true; rx_habilitada=true. |
| Interacción | pulsaciones=69. |
| App | fallos_periodica=0, fallos_boton=0, fallos_control=0, fallos_led=0. |
| Comandos | comandos_procesados=1; errores_comando=3; errores_config=0; errores_linea=0. |
| Eventos y envío App | eventos_descartados_rx=0; fallos_envio_control=0; fallos_envio_rx=0. |
| UART TX | encoladas=114; enviadas=114; cola_llena=0; fallos_tx=0. |
| UART RX | bytes_rx=35; descartados_rx=0; errores_rx=0; fallos_rearme_rx=0. |

Se reconocieron tres comandos de sintaxis inválida y no se observan descartes
ni fallos en los contadores mostrados. Las114tramas no equivalen a114medidas
periódicas: también contienen resultados por botón y respuestas. No se usa
ese total para validar la precisión del período ni para inferir throughput.

### Alcance y siguientes registros opcionales

Es evidencia física de margen de pila en la carga que describió el usuario.
No mide MSP/stack de interrupciones, fragmentación, ni cobertura de todas
las rutas. No se reportaron en esta corrida cambios SET_THRESH, errores de
encuadre o saturación forzada; no se les atribuye cobertura específica a
partir de contadores en cero. Las confirmaciones funcionales anteriores
del usuario conservan su alcance.

Si se repite, anotar ELF/versión, tiempo, carga y reinicios. Conservar el
mismo arranque para comparar mínimos acumulados. No se requieren cambios
de firmware para aprovechar estos datos y completar otros caminos.

## Cómo interpretar los valores

- El mínimo histórico de pila o heap no aumenta dentro del mismo arranque;
  las fotos publicadas pueden empezar en cero y recién después inicializarse.
- El heap actual sí puede aumentar: por ejemplo, Idle libera los recursos
  de defaultTask después de su autoeliminación. Su mínimo histórico puede
  seguir reflejando el arranque, con esa tarea todavía reservada.
- Las pilas se reservan al crear tareas. Que una tarea use más de su pila
  reservada no consume progresivamente el heap libre: ambos márgenes se
  observan por separado. Heap estable no demuestra pila suficiente.
- Estos valores no miden el stack de interrupciones/main (MSP), la
  fragmentación ni toda la RAM libre del microcontrolador. El array de heap
  ya forma parte de .bss: no sumarlo otra vez al calcular RAM estática.
- Un margen pequeño, decreciente al agregar caminos, un valor realmente
  agotado o un hook exigen revisión. Un porcentaje por sí solo no certifica
  seguridad. Evaluar bytes absolutos y cobertura antes de reducir reservas
  o aumentar heap/linker.

## Alcance de la intervención del agente

Se revisaron puntos de muestreo y símbolos del código real. La nueva ayuda
GDB se cargó y verificó con el ELF local, sin conectar a ningún servidor ni
placa. Esa comprobación valida su definición y símbolos, no aporta valores
de RAM en ejecución. El agente calculó los márgenes a partir de las capturas
del usuario y comparó el banco con el ELF local de CubeIDE. No conectó al
hardware, no ejecutó el ensayo físico ni modificó firmware por este análisis.
