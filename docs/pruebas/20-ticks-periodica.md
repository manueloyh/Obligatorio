# Ticks de inicio para observar el período de3s

Registro histórico: el usuario informó que la comprobación ya estaba hecha
y pidió retirar este diagnóstico. Ver [etapa22](22-retiro-ticks-periodica.md)
para el formato y resultados vigentes; no reintroducir el campo por esta guía.

19/10/2026. El usuario pidió que las mediciones de Periódica publiquen ticks
para observar si se cumplen los3s. Se añade una marca de tiempo a la telemetría,
sin cambiar el calendario, tareas, prioridades o el driver del sensor.

## Qué instante se publica

`app_evento_medicion_t.inicio_tick` se toma mediante xTaskGetTickCount dentro
de la sección crítica que asigna el ID de solicitud en app_adquisicion.c,
**antes de llamar a us015_leer**. Se conserva también fin_tick con su significado
previo. La lectura y la publicación con espera20ms ocurren después.

Esto observa el comienzo de la solicitud de adquisición de la tarea. No es:

- El instante físico de TRIG: el driver puede esperar mutex o separación.
- El tick final de captura/retorno del driver.
- El tick de procesamiento de Control o de transmisión/recepción UART.

La marca viaja copiada con el evento; Control no la reemplaza por su hora actual.
Se toma también ante error, para observar el calendario sin depender de éxito
acústico. El tick0 es válido. La primera solicitud se hace al arrancar la tarea;
las siguientes mantienen vTaskDelayUntil con período3000ticks.

## Formato UART actualizado

Sólo el origen P agrega el campo final. Botón conserva formato anterior:

```text
MEAS,<id>,<mm>,P,<inicio_tick>
ERR,SENSOR,<id>,<codigo>,P,<inicio_tick>
MEAS,<id>,<mm>,B
ERR,SENSOR,<id>,<codigo>,B
```

Ejemplo ilustrativo, no registro de hardware:

```text
MEAS,1,350,P,100
MEAS,2,355,P,3100
ERR,SENSOR,4,4,P,6100
MEAS,5,352,P,9100
```

Las diferencias de inicio son3000ticks, incluso en el intento fallido. Puede
haber IDs intermedios por Botón; éstos no reinician el calendario. El contrato
completo está en [protocolo-uart.md](../protocolo-uart.md). Un receptor que
interprete CSV debe aceptar el nuevo campo de P; el puente ESP es transparente.
Se mantienen máximo96bytes, final LF y campos de STATUS/ACK sin cambios.

## Cómo interpretar la comprobación

Con configTICK_RATE_HZ=1000,3000ticks equivalen nominalmente a3s. Restar
marcas consecutivas de P dentro de la misma ejecución, usando uint32 para wrap:

```c
uint32_t intervalo_ticks = actual - anterior;
```

No confundir reinicio de placa con wrap del contador. El tick vuelve a0 tras
2^32ticks. El registro comprueba tiempos del kernel; no calibra el HSI ni mide
de forma independiente la duración física del segundo.

Un atraso de ejecución puede introducir jitter y vTaskDelayUntil conserva
su calendario. Una pérdida en q_eventos/TX/puente puede ocultar una activación:
un salto de6000ticks por sí solo no demuestra que la tarea omitió un período.
Combinar con contadores de fallo y evitar pausar la CPU al observar el flujo.

## Memoria y cambios

- app_control.h: agrega inicio_tick a la carga de medición.
- app_adquisicion.c: toma la marca antes del driver, incluso si falla.
- app_protocolo.c/h: publica el campo para MEAS/ERR de Periódica.
- Bancos: verifican propagación, tick0, wrap, máximo uint32 y truncamiento.

En el ELF, evento sensor28→32bytes y sobre tipado32→36bytes. q_eventos conserva
4 lugares y suma16bytes de almacenamiento. No se agregan colas, tareas ni
reservas de pila; el crecimiento de variables locales no sustituye medir sus
high-water marks bajo carga. Driver/port del sensor e interrupciones sin cambios.

## Verificación realizada

Todos los bancos App pasaron con C real en ARM emulado y dobles RTOS/driver:

| Suite | Checks aprobados |
| --- | ---: |
| Control | 114 |
| Adquisición | 51 |
| Tareas locales | 101 |
| Protocolo | 175 |
| Aplicación final | 557 |

Total998checks. Incluyen marca previa a lectura/espera, recuperación de cola,
error y tick0/wrap, formato P con tick y B sin cambios, uint32 máximo y rechazo
de truncamiento. Los bucles de Control reciben una marca distinta de su tiempo
actual y publican la del evento. No prueban jitter real ni una señal de TRIG.

Builds Debug aislados GCC13.3, sin errores/warnings; nueve modos App con
Wall/Wextra/Werror y control de capas superados:

| Modo | text | data | bss | Init kernel real/ports simulados |
| --- | ---: | ---: | ---: | --- |
| 8 | 31836 | 16 | 15592 | 14checks; heap libre/mínimo4976/4976bytes |
| 9 | 39132 | 96 | 15936 | 20checks; heap libre/mínimo976/976bytes |

El banco init no inicia scheduler ni accede a la placa. Confirma elemento de
eventos36bytes y prioridades/capacidades conservadas. No se repitieron suites
de drivers sin cambios. La [etapa19](19-eventos-espera-acotada.md) conserva el
registro de su versión anterior con espera20ms y elemento32bytes.

## Estado

Implementación local posterior a62094f2, junto con la espera20ms aún sin
commit/push nuevo. Sin cargar firmware ni operar hardware. Para observar
ticks en el monitor es necesario que el usuario compile y cargue este firmware
modo9; cambiar fuentes no actualiza la placa ya programada.
