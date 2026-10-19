# Integración de las seis tareas y protocolo UART

Actualización posterior del mismo19/10: el equipo reemplazó físicamente
US-015 por HC-SR04, informó mejora y decidió conservar driver/arquitectura.
La [etapa18](18-hc-sr04-compatibilidad.md) documenta auditoría y alcance;
no agrega resultados físicos a los bancos software de esta etapa.

19/10/2026. Implementación solicitada por el usuario después del contraste con
`arquitectura_freertos_completa.md`. El usuario autorizó concretar GET_STATUS,
SET_THRESH y respuestas MEAS/STATUS/ACK/ERR. Sustituye el estado vigente de la
[etapa16](16-integracion-local.md); conserva sus resultados como historia.

## Selección y compilación

`Proyecto/App/Inc/app_pruebas_config.h` selecciona por defecto
**APP_APLICACION_COMPLETA=9**. El modo8 conserva integración sin UART y los
modos1..7 conservan ensayos. La selección es excluyente: no se suman tareas de
ensayo a las finales. Cambiar el selector sólo tiene efecto tras recompilar
y cargar el ejecutable correspondiente.

En CubeIDE1.19: guardar, refrescar F5, Build Project Debug; si no aparecen
los nuevos fuentes App en el build, Clean Project y reconstruir. El source
entry `Proyecto` ya incluye esos directorios en Debug/Release. No editar
makefiles generados, regenerar IOC ni aumentar linker. Compilar no programa.

Build aislado reproducible desde la raíz:

```powershell
python tests/app/build.py
```

Encuentra GCC de CubeIDE en C:/ST o admite `--compiler ruta/al/gcc.exe`.
Comprueba sintaxis de los nueve modos y capas; construye7/8/9 en
`build/verificacion-integracion`, sin depender de objetos existentes de Debug.

## Quién ejecuta, espera y entrega

| Tarea | Prioridad nativa | Pila, palabras | Trabajo y espera |
| --- | ---: | ---: | --- |
| Botón | 3 | 384 | Espera pulsación con antirrebote; llama adquisición común; copia resultado a eventos. |
| Periódica | 2 | 384 | Primera lectura inmediata; luego calendario de3000ms con vTaskDelayUntil. |
| LED | 2 | 256 | Espera orden o vencimiento del semiperíodo; único escritor mediante API LED. |
| Control | 1 | 384 | Consume eventos; dueño de medida/configuración; entrega orden LED y tramas TX. |
| UART RX | 1 | 384 | Activa RX desde tarea, recibe bytes, encuadra y entrega comandos tipados. |
| UART TX | 1 | 256 | Consume una trama con uart_procesar_tx; espera fin por interrupción. |

Pilas totales de App:2048palabras,8192bytes. Son reservas, no márgenes reales
medidos. Las dos lectoras bajaron de512 a384 palabras para integrar UART en
el heap existente. Deben verificarse con la carga real antes de aceptarlas.
IRQ sensor/UART/botón siguen en5; NVIC3bits, límite FromISR5 y tick1000Hz.

El único mutex de adquisición sigue dentro del driver US-015. No hay segundo
mutex App. El botón no reinicia el calendario periódico y no guarda un
historial de pulsaciones mientras está midiendo. Se conserva presupuesto
total200ms, intervalo físico mínimo100ms y captura por timers.

## Cambios respecto de la etapa16

- Estado inicializado antes del scheduler, en instancia privada de App que
  sólo Control modifica durante operación. Diagnósticos son copias.
- Origen propio de última válida, separado del origen del último intento.
- Eventos tipados de sensor, consulta y configuración; FIFO4 sin espera.
- SET_THRESH validado/aplicado en Control; LED recalculado sin nueva lectura.
- GET_STATUS consulta el cache y no dispara TRIG.
- `uart_init` crea objetos/port, sin tarea. App crea TX tanto en los ensayos
  anteriores como en modo9. La API de procesamiento consume una sola trama.
- RX final con plazo200ms; límite63 conservado del encuadrador existente.
- Detección de truncamiento y límite96bytes en todas las respuestas formateadas.

La [especificación serial](../protocolo-uart.md) detalla campos, códigos,
wrap, descarte y saturación. El [informe para el chat](../referencias/informe_codex_contraste_arquitectura.md)
explica decisiones y diferencias con el documento completo.

## Verificación de software realizada

GCC ARM13.3, Debug aislado, sin errores ni warnings:

| Modo | text | data | bss |
| --- | ---: | ---: | ---: |
| 7, ensayos anteriores | 39140 | 192 | 15776 |
| 8, integración local | 31836 | 16 | 15592 |
| 9, aplicación completa | 38980 | 96 | 15936 |

Se conserva linker64KiB Flash/20KiB RAM y heap RTOS12288bytes. bss incluye
el heap y la reserva estática de Idle; no sumar otra vez esas reservas al
interpretar RAM. El tamaño enlazado no demuestra margen de pila de tareas/MSP.

| Banco C ejecutado en ARM emulado | Comprobaciones aprobadas |
| --- | ---: |
| App Control / adquisición / tareas locales | 114 / 29 / 101 |
| Protocolo / seis tareas con dobles | 133 / 557 |
| UART driver / port / parser temporal | 141 / 45 / 214 |
| Sensor driver / port | 72 / 62 |
| Botón driver / port | 50 / 15 |
| Arranque HSI | 15 |

Total1548 comprobaciones C. Cuatro ports superaron su banco de compilación y
mapeo IOC; nueve modos App superaron Wall/Wextra/Werror y control de capas.
Los bucles finales prueban comandos intercalados con medidas, cambio inmediato
de LED, configuración inválida intacta, ACK perdido con configuración aplicada,
colas llenas, pérdidas repetidas en una línea, descarte y recuperación.

Banco de inicialización del ELF con kernel/heap reales y ports simulados:

| ELF | Checks | Heap libre / mínimo antes del scheduler |
| --- | ---: | ---: |
| 8 | 14 | 4992 / 4992 bytes |
| 9 | 20 | 992 / 992 bytes |

Usa el wrapper CMSIS real para crear defaultTask: prioridad nativa3 y128palabras.
Comprueba cuatro/seis tareas App más esa tarea transitoria. La default se
autoelimina en el código existente; el banco no ejecuta esa eliminación ni
Idle. Idle tiene reserva estática, no pide otra pila al heap. No se inicia el
scheduler, ni se valida concurrencia, preempción o mínimo posterior al arranque.

El ELF demuestra elemento de eventos32bytes, orden LED4bytes, trama TX98bytes
y elemento RX8bytes. La etapa16 había supuesto32bytes para el evento de sensor
solo: su layout real era28 por enums compactos. El sobre tipado actual sí
ocupa32. No se cambiaron opciones de ABI para forzar el tamaño.

El puente ESP8266 también compiló para NodeMCU1.0, core3.1.2. Único cambio de
sketch: banner que indica GET_STATUS para modo9. No se cargó ningún firmware.

## Prueba física pendiente a cargo del usuario

1. Guardar/refrescar y compilar modo9 en CubeIDE. Cargar sólo cuando el usuario
   decida iniciar la prueba. No se hizo desde el agente en esta etapa.
2. Con STM32 Running y puente a115200/Nueva línea, enviar GET_STATUS. Comprobar
   campos según protocolo y llegada de MEAS periódica.
3. Pulsar: verificar lectura adicional y que el calendario periódico continúa.
   Mantener pulsado: sin autorrepetición; probar coincidencia con Periódica.
4. Enviar SET_THRESH,400,800; comprobar ACK, STATUS y recalculo LED con la
   válida previa. Probar SET_THRESH,800,400: ERR,THRESH, valores intactos.
5. Abrir/cerrar slider: error/recuperación sin reinicializar; última válida,
   origen y frecuencia conservados durante el error. No identificar causa
   física únicamente por el código serial.
6. Comprobar línea inválida/larga/incompleta y recuperación tras terminador;
   comprobar desconexión/reconexión del extremo serial y carga combinada.
7. Leer `app_rtos_error`, `app_heap_libre_tras_init_bytes`, mínimos/descartes
   de `app_integracion_diag` y margen TX del diagnóstico UART. Los high-water
   marks se expresan en palabras. Registrar mínimos tras ejecutar todos los
   caminos, no sólo init. Observar jitter y disponibilidad de Idle.

Los992bytes del banco son un margen ajustado que debe verificarse; no se
presenta como validación de memoria en placa. No se operó hardware. Se
mantienen las confirmaciones físicas anteriores del sensor simplificado,
botón y LED, sin transferirlas a la aplicación de seis tareas recién integrada.
