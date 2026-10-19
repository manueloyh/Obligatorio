# Integración local de Periódica, Botón, Control y LED

**Registro histórico del commit096c90c.** La [etapa17](17-integracion-uart-final.md)
sustituye su estado vigente: default9, UART final, estado antes del scheduler
y nuevas reservas de pila. El modo8 sigue disponible con esas actualizaciones.
Corrección de tamaño: el evento de sensor de esta etapa ocupaba28bytes en el
ELF, no32 como se supuso; el sobre tipado de etapa17 sí ocupa32. La ubicación
local del estado y las pilas512 descritas aquí pertenecen a esta versión previa.

19/10/2026. Primer paso de implementación solicitado por el usuario; sigue
`docs/referencias/Arquitectura_FreeRTOS_Obligatorio1.md`, aportado después de
`arquitectura-acordada.md`. Esas referencias son especificaciones, no resultados
de esta prueba. La revisión nueva cambia las prioridades y prohíbe otro mutex
de sensor en App. Etapas A/B locales implementadas; C/D aún pendientes.

## Selección y compilación

En `Proyecto/App/Inc/app_pruebas_config.h` se agrega `APP_INTEGRACION_LOCAL=8`.
El default continúa `APP_PRUEBA_TODO_UART=7`. Para ejecutar la integración:

```c
#ifndef APP_PRUEBA_ACTIVA
#define APP_PRUEBA_ACTIVA APP_INTEGRACION_LOCAL
#endif
```

También puede definirse `APP_PRUEBA_ACTIVA=8` en la configuración de compilación.
Elegir un solo método. Guardar, F5 y Build Project Debug en CubeIDE. Los nuevos
`.c` de `Proyecto/App/Src` pertenecen al source entry `Proyecto` ya configurado
en Debug/Release. Si el makefile generado aún no los enumera, refrescar y hacer
Clean Project/Build Project desde CubeIDE. No editar makefiles generados ni
regenerar IOC. Comprobar que el build incluye `app_adquisicion.c`,
`app_control.c` y `app_integracion.c`.

El modo8 no crea los ensayos ni UART. Su salida observable es LED y debugger;
no emite TEST ni responde los comandos del ensayo. Compilar no carga la placa.
Volver a7 permite recuperar los ensayos anteriores, recompilando y cargando el
ELF correspondiente. Carga y hardware a cargo del usuario salvo pedido explícito.

## Quién ejecuta, qué espera y qué entrega

| Tarea | Prioridad | Pila solicitada, palabras | Espera y salida |
| --- | ---: | ---: | --- |
| Periódica | 2 | 512 | Primera lectura al arrancar; después `vTaskDelayUntil` cada3000ms. Publica medición/error. |
| Botón | 3 | 512 | API del botón bloqueante, antirrebote del driver. Una adquisición por pulsación aceptada; publica medición/error. |
| Control | 1 | 384 | Espera eventos copiados, conserva estado y sobreescribe buzón LED si cambia el rango. |
| LED | 2 | 256 | Espera orden o vencimiento del semiperíodo; usa API LED sin HAL. |

Las pilas son reservas iniciales, no máximos reales medidos. Se conservan las
IRQ5, heap12288, pines, HAL, timers y drivers simplificados. No hay cola extra
de pulsaciones: una pulsación breve mientras Botón está midiendo puede perderse,
según el contrato acordado.

`app_adquisicion.c` es la rutina común: asigna identificador, llama
`us015_leer(...,200ms)` y copia un evento a `q_eventos`. Sólo el driver posee
mutex de sensor. El botón no modifica el calendario local de Periódica.
Si una activación excede3s, `vTaskDelayUntil` puede volver sin espera para
recuperar el calendario original; no se reinicia el calendario por ese atraso.

`app_control.c` es lógica de estado sin RTOS/HAL. Su única instancia funcional
vive en la pila de Control; los demás módulos no la consultan directamente.
`app_integracion.c` crea objetos/tareas y ejecuta los cuatro bucles. Un fallo
de inicialización devuelve false a `app_init` y main entra en Error_Handler;
no se intenta reiniciar parcialmente los drivers ni continuar el scheduler.

## Orden y errores

“Más reciente” significa **orden de solicitud admitida en App**, antes de
entrar al driver. Una sección crítica breve asigna un `uint32_t intento`;
no abarca lectura, esperas ni publicación. Incluye errores sin TRIG y no depende
del `numero` del driver, que sólo se recibe en éxito. Puede haber publicaciones
fuera de orden por preempción: se transporta el identificador y Control compara
con aritmética modular, tolerando wrap (menos de2^31 intentos de separación).

Control conserva por separado el identificador del último intento y el de la
última válida. Si válida#10 llega antes que válida#9, #9 no la reemplaza. Si
error#10 llega antes que válida#9 y no hay válida posterior, se puede conservar
válida#9 y mantener error#10 como último resultado. Así no se pierde una válida
disponible ni se presenta un error como éxito. Los contadores de Control cuentan
eventos recibidos, no todas las solicitudes emitidas.

Ante error, la carga de medición del evento no se usa. LED y última distancia
válida se conservan. Si nunca hubo válida, LED apagado. El estado conserva tick
de la válida y resultado del intento para informar antigüedad; la función
`app_control_antiguedad_ms` exige `tiene_valida` y tick1ms. Su uso UART vendrá
en C. No se informa un valor de distancia ficticio ante RANGO o ausencia.

## Colas y parámetros iniciales

`q_eventos` era FIFO4 de eventos de28bytes:112bytes de datos más estructura RTOS
(el banco del ELF usa la estructura real). En A/B hay dos productores humanos/
periódicos y no hay parser; cuatro lugares permiten un par de eventos y una
ráfaga adicional pequeña con costo acotado. Es capacidad **inicial de esta
etapa**, no dimensión definitiva para seis tareas o garantía de ausencia de
pérdidas. Al integrar comandos se reevaluará con tamaño/ocupación y RAM reales.

El envío usa espera0: si está llena, retorna false y el productor incrementa
`fallos_periodica` o `fallos_boton`. No se toma otro mutex ni se bloquea
indefinidamente al productor. Control no finge haber procesado el evento perdido.
`q_led` tiene un lugar y usa `xQueueOverwrite`; sólo importa la última orden.

Valores iniciales200/600mm y semiperíodos100/250/1000ms: el primer documento
los registra confirmados y el posterior los deja como propuestas de valores de
producto. Se usan aquí para verificar A/B, sin presentarlos como una ratificación
nueva del protocolo definitivo. Los umbrales forman parte del estado de Control.
No se implementa SET_THRESH ni se acepta CONFIG de ensayo en este modo.

Si una nueva medición cae en la misma banda, Control no envía otra orden:
no reinicia innecesariamente el parpadeo. Al cambiar banda, LED enciende y empieza
el nuevo semiperíodo. OFF bloquea hasta una orden. Un error no reinicia fase.

## Verificación realizada por el agente

- Pruebas ARM nuevas con dependencias simuladas: Control93, adquisición26 y
  tareas101 comprobaciones, sin fallos. Incluyen límites199/200/599/600,
  errores antes/después de válida, eventos reordenados, wrap del identificador,
  cola llena sin espera, prioridades, primer intento inmediato, calendario3000ms,
  botón, espera LED/OFF, orden repetida y wrap del tick.
- Regresiones del sensor72+62 y botón50+15, sin fallos; cuatro ports y coherencia
  con IOC correctos. No se modificaron esos drivers/ports.
- Ocho modos de App pasan `-Wall -Wextra -Werror` y control transitivo sin HAL/main.h.
- Builds completos aislados con GCC ARM de CubeIDE, configuración Debug y
  linker del proyecto, sin errores/warnings: modo7 text38884/data192/bss15776;
  modo8 text31684/data16/bss15488. bss incluye el heap RTOS; no sumarlo dos veces.
  Artefactos en `build/verificacion-integracion/{7,8}`, no versionados; no se
  reemplazó `Debug/Obligatorio.elf` ni se hizo un build de GUI CubeIDE del usuario.
- `tests/app/check_init.py` ejecutó app_init del ELF8 con kernel/heap reales y
  cuatro funciones de port simuladas.10 comprobaciones: cuatro tareas App más
  defaultTask creada antes, prioridades2/3/1/2, colas4/1,3984bytes libres al
  terminar app_init. No se arrancó scheduler: no es validación de preempción,
  herencia de prioridad, temporización física ni margen real de pila.

Las dependencias de pruebas se instalaron en `build/test-deps`, sin modificar
el Python global. Ver `tests/app/README.md` para repetirlas. No se programó,
pausó ni reinició la STM32/ESP desde el agente en esta integración.

## Ensayo físico pendiente de este modo

1. Sin eco válido al iniciar: LED apagado, Control sin válida y último error
   explícito. Restaurar el sensor: primer éxito activa la banda correspondiente.
2. Entre adquisiciones de3s, pulsar una vez: un nuevo intento origen BOTON sin
   mover el calendario periódico. Mantener pulsado: sin autorrepetición.
3. Hacer coincidir pulsación y activación periódica: revisar orígenes/IDs y
   ausencia de transacciones superpuestas; no interpretar la prioridad del
   botón como permiso para interrumpir una captura.
4. Variar distancia por tres bandas; usar pruebas simuladas para los límites
   exactos. Abrir slider: error conserva última válida/frecuencia. Cerrar y
   comprobar lecturas posteriores, sin prometer una causa física de cada error.
5. Registrar `app_integracion_diag`, `app_heap_libre_tras_init_bytes`,
   `xPortGetMinimumEverFreeHeapSize` cuando corresponda y mínimos de pila.
   Las fotos de diagnóstico no son canales entre tareas. Pausar puede afectar
   una captura; reanudar y observar intentos posteriores.

El funcionamiento básico del sensor simplificado ya fue confirmado por el
usuario el18/10; esto es una prueba nueva de integración, aún no realizada.

## Próximo paso

Revisar A/B con el equipo y ensayar. Etapa C: API de una trama TX en driver,
tarea TX creada desde App, RX/parser y eventos tipados de comando hacia Control.
No conservar creación de tarea en driver en la solución final. Cerrar gramática
de STATUS/ACK/ERR y parámetros aún abiertos; redimensionar heap/colas/pilas
con seis tareas.3984bytes libres con cuatro tareas no garantizan margen para seis.

IA: Codex asistió en lectura, implementación, revisión y pruebas de software;
los ensayos físicos de este modo siguen pendientes del usuario/equipo.
