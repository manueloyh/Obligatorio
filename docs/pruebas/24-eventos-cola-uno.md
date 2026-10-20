# Ensayo cerrado: cola de eventos de un lugar y retorno a cuatro

Resultado informado por el usuario: **no observó problemas con longitud1**.
Decidió conservar longitud4 por conservadurismo. Se restauró
EVENTOS_CAPACIDAD=4U, manteniendo espera20ms y la arquitectura completa.
No se aportaron duración, carga detallada ni contadores: no se infieren.
La medición de memoria en placa continúa pospuesta.
Actualización posterior: se retomó y recibió la primera captura R1 en
[etapa23](23-memoria-bajo-carga.md); esa captura es posterior al ensayo de cola.

19/10/2026. El usuario decidió probar directamente la cola de eventos de
longitud1 y posponer la medición de memoria. Este pedido sustituye el orden
de trabajo anterior: no se requiere una captura de memoria para comenzar.

## Cambio aplicado

En [app_integracion.c](../../Proyecto/App/Src/app_integracion.c),
EVENTOS_CAPACIDAD pasó de4U a1U. El único cambio de comportamiento de
firmware es esa capacidad. Se conservan:

- Seis tareas, prioridades y pilas.
- Publicación con espera máxima20ms y el mismo tratamiento de descarte.
- Colas de LED, TX, RX y fin de captura del sensor.
- Mutex, semáforos, drivers, protocolo, pines y periféricos.

La cola sigue siendo FIFO de resultados/comandos copiados. Longitud1 no
implica overwrite: un evento nuevo espera espacio hasta20ms. Si no entra,
se descarta y cuenta; un comando rechazado intenta responder ERR,EVENT_QUEUE.
No se repite la medida ni se aplica un comando que no llegó a Control.

## Cómo probar en placa

1. Guardar/refrescar F5 y compilar Debug en CubeIDE. El agente no cargó esta
   variante: el usuario debe programarla para que cambie lo que ejecuta la placa.
2. Repetir funcionamiento habitual: Periódica, botón, GET_STATUS y
   SET_THRESH. Intercalar pulsaciones y consultas para producir coincidencias.
3. Observar continuidad de medidas, respuesta de comandos y LED; si aparece
   EVENT_QUEUE, significa que ese comando no entró tras la espera.
4. Si se revisa con debugger, comparar estos contadores antes/después:

   | Campo de app_integracion_diag | Lectura |
   | --- | --- |
   | fallos_periodica | Fallos de publicación/adquisición de App; con init/origen válidos, puede reflejar cola llena. |
   | fallos_boton | Incluye fallo de publicación y errores de la API de botón; no atribuir todo incremento exclusivamente a cola llena. |
   | eventos_descartados_rx | Comandos que no entraron en la cola de eventos. |
   | fallos_envio_control / fallos_envio_rx | Fallos de envío a UART, distintos de la cola de eventos. |

No es obligatorio medir memoria para este ensayo. Si no se observan pérdidas
con el uso habitual, registrar ese alcance: no garantiza aceptar cualquier
ráfaga. TX puede perder una respuesta por su propia cola llena, incluso
cuando el evento sí fue procesado.

## Verificación de software realizada

- Build final aislado: sin errores ni warnings; App con Wall/Wextra/Werror
  y sin HAL/main.h transitivos. text38976/data96/bss15936bytes.
- Adquisición46, tareas112 e integración final557: **715 comprobaciones
  correctas** con dependencias simuladas. Se adaptaron las comprobaciones
  existentes que esperaban capacidad4. Se mantienen caminos de cola llena,
  espera20ms, descarte y tratamiento de respuesta perdida.
- Banco init con kernel real/ports simulados:20 comprobaciones correctas;
  q_eventos de longitud1 y elemento32bytes, seis tareas y prioridades conservadas.

El banco de init dejó1088bytes libres frente a992 de la base con4; son96bytes
de diferencia por tres elementos menos. Es un resultado del banco, no una
medición de memoria bajo carga ni validación del scheduler en placa.

## Cierre y verificación con cuatro lugares

El usuario confirmó que la variante1 funcionó sin problemas observados.
Se elige4 para tolerar más eventos pendientes ante ráfagas o retrasos de
Control, aunque el ensayo no haya mostrado necesidad de esa capacidad.
No es una garantía de entrega bajo cualquier carga ni una medición de
ausencia de descartes mediante contadores no aportados.

Restauración aplicada en fuentes y comprobaciones existentes de capacidad.
Nuevo build sin errores/warnings; adquisición46, tareas112 e integración557
(715 correctas). Banco init20checks: cola de longitud4, elemento32bytes,
heap libre/mínimo992/992bytes, seis tareas y prioridades conservadas.
Los1088bytes de arriba corresponden sólo al banco de la variante1.

El agente no cargó firmware ni controló la placa. Para ejecutar nuevamente4
se debe recompilar y cargar esa versión desde CubeIDE. El LaTeX de decisiones
conserva el dimensionamiento de4 que vuelve a ser el vigente.
