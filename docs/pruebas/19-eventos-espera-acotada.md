# Publicación de eventos con espera máxima de20ms

19/10/2026, posterior al cierre62094f2. El usuario pidió agregar espera al
publicar y dejó elegir el plazo. Se cambia la política de q_eventos de
descarte inmediato a **bloqueo máximo de20ms**, manteniendo capacidad4.

## Elección del plazo

20ms es un valor inicial de ingeniería para absorber una congestión breve;
no proviene de una medición del peor tiempo de servicio de Control. El tick
es1ms, por lo que se solicitan20ticks de espera. El productor sólo bloquea
si la cola está llena. Si Control libera lugar antes, publica y continúa.
No se inserta un vTaskDelay fijo, sondeo ni reintento manual.

Control tiene prioridad1 y no espera a completar UART: envía a TX con espera0.
Al bloquearse por cola, Periódica/Botón liberan CPU para tareas listas de menor
prioridad, incluida Control. RX también permite que Control avance al bloquear.
Esto no eleva la prioridad de Control ni garantiza que obtenga CPU inmediatamente.

El plazo es corto respecto de3000ms del calendario periódico y100ms entre
disparos. Para UART a9600/8N1,20ms representan aproximadamente19bytes recibidos;
RX tiene64 posiciones. Es una referencia de escala, no prueba de ausencia de
desborde: la cola puede empezar parcialmente ocupada y la congestión repetirse.
Debe validarse con carga real antes de ampliar el plazo.

## Cambios concretos

- app_eventos.h define **APP_EVENTOS_ESPERA_PUBLICAR_MS=20U** para ambos canales
  productores hacia Control.
- app_adquisicion.c usa ese plazo al publicar resultados de Periódica/Botón.
- app_integracion.c lo usa al publicar comandos de RX.
- app_adquisicion.h documenta la espera adicional.

La espera ocurre **después de que us015_leer liberó el mutex del sensor**.
No retiene hardware mientras Control consume. Se conserva presupuesto de
adquisición200ms; publicar puede sumar otros20ms. Son hasta220ms presupuestados
entre lectura y publicación, sin garantizar un plazo absoluto de retorno
cuando la tarea esté retrasada por el scheduler.

Si vence la espera con la cola llena, continúa la política anterior:

| Productor | Consecuencia |
| --- | --- |
| Periódica | Publicación falsa, incremento de fallos_periodica; Control no conoce el resultado. |
| Botón | Incremento de fallos_boton; Control no conoce el resultado. |
| RX | eventos_descartados_rx e intento de ERR,EVENT_QUEUE; el comando no llega a Control ni se aplica. |

No se repite la adquisición ni se cambia el ID/timestamp por esperar espacio.
Se conservan FIFO, eventos por copia, seis tareas/prioridades y todas las pilas.
TX mantiene espera0; LED mantiene overwrite. Las ISR mantienen APIs FromISR
sin bloqueo. Driver/port del sensor, IRQ, IOC y pines no se modificaron.

## Verificación realizada

ARM emulado con C real, APIs RTOS/driver simuladas:

| Banco | Resultado | Alcance |
| --- | ---: | --- |
| Adquisición | 40checks, sin fallos | Envío inmediato; cola que sigue llena hasta20ms; espacio disponible a7ms; sin repetir lectura ni cambiar timestamp de fin. |
| Aplicación final | 557checks, sin fallos | Comandos publicados con plazo20ms, recuperación antes de vencer y rechazo al vencer; conserva diagnósticos/protocolo y tareas. |

Los escenarios de espera se guionan en dobles; no constituyen medición de
preempción ni reproducción de congestión física con scheduler real.

Builds Debug aislados GCC13.3 sin errores/warnings. Nueve modos superaron
sintaxis Wall/Wextra/Werror y control de capas:

| Modo | text | data | bss |
| --- | ---: | ---: | ---: |
| 8 | 31836 | 16 | 15592 |
| 9 | 38980 | 96 | 15936 |

Banco init del ELF9 actualizado, kernel/heap reales y ports simulados:
20checks; seis tareas App más defaultTask CMSIS; cola de eventos4x32bytes;
heap libre/mínimo992/992bytes antes del scheduler. La espera no crea recursos
nuevos ni valida márgenes de pila en placa. No se repitieron las suites de
drivers/protocolo sin cambios; sus resultados anteriores conservan su fecha/alcance.

```powershell
python tests/app/run.py --deps build/test-deps --suite adquisicion
python tests/app/run.py --deps build/test-deps --suite final
python tests/app/build.py --modes 8 9
python tests/app/check_init.py --deps build/test-deps --elf build/verificacion-integracion/9/Obligatorio.elf
```

## Estado y prueba física pendiente

Cambios locales posteriores a62094f2, sin commit/push nuevo en esta etapa.
No se cargó firmware ni se operó hardware. Preferencias personales de CubeIDE
conservadas. Validar bajo carga mixta la ocupación de eventos/RX y los descartes,
sin provocar congestión en placa desde el agente ni asumir entrega garantizada.
Los resultados permitirán mantener20ms o justificar otro plazo; no usar espera
indefinida para ocultar una tasa de producción sostenida superior al consumo.
