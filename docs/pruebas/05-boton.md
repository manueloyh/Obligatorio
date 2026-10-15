# Prueba 5: pulsador PB13 con LED y sensor

## Alcance

Driver de pulsador PB13 a GND con pull-up, tipo opaco y API pública sin HAL.
app_pruebas_config.h selecciona APP_PRUEBA_LED_SENSOR_BOTON por defecto.
Se conservan LED, SENSOR, LED_SENSOR y el nuevo BOTON para aislar ensayos.
La tarea del botón solo cuenta pulsaciones: no modifica la distancia ni
solicita mediciones adicionales todavía. LED conserva su secuencia y sensor
su calendario de 3 s. El usuario estaba ejecutando el ensayo anterior mientras
se preparó esta etapa; el agente no accedió ni detuvo la placa.

## Capas y ejecución

App -> boton.h / boton.c -> port_boton.h / port_boton.c -> HAL.

- boton_instancia y boton_init se usan una vez antes del scheduler.
- boton_esperar_pulsacion espera desde una tarea, con presupuesto total de
  1..1000 ms que incluye mutex y antirrebote. La salida permanece intacta
  si devuelve timeout/error. El mutex serializa consumidores; usar un
  consumidor habitual porque no existe historial de eventos para cada lector.
- EXTI15_10_IRQHandler llama al port. Este limpia únicamente la línea 13 y
  avisa al driver. La ISR registra contador/tick del último flanco y entrega
  un semáforo binario con FromISR; no espera, no imprime y no hace antirrebote.
- En la tarea, una transición se confirma tras 30 ms sin flancos. El semáforo
  puede agrupar rebotes; el contador y tick conservan cuándo ocurrió el último.
  Los tiempos usan resta sin signo para soportar wrap del tick de 32 bits.
- Tras confirmar una presión, no se publica otra hasta una liberación también
  estable durante 30 ms. Encender con el botón apretado no cuenta esa presión.
  No se conserva una pulsación completa ocurrida mientras nadie consume.
- No se crea una tarea interna del driver. La tarea de ensayo prueba_boton,
  prioridad 1 y pila 256 palabras, ejecuta la espera. LED y sensor tienen su
  propia tarea; UART TX conserva prioridad 2. El heap sigue siendo 8192 bytes.

EXTI usa ambos flancos para validar también la liberación, con prioridad 5,
compatible con los 3 bits NVIC ya medidos y FreeRTOS. El port configura ambos
flancos después del MX_GPIO_Init base. La ISR ignora avisos previos al arranque
del scheduler, cuando todavía no terminó la validación NVIC de FreeRTOS;
continúa registrando flancos con el scheduler suspendido una vez iniciado.

Se aplicó el patrón de semáforo binario, marca de tick, contador y FromISR
de la Práctica 5, apartado 7, conservando la separación driver/port de la
Práctica 4. El antirrebote y esta API son propios de esta etapa.

## Integración CubeIDE

Fuentes en Proyecto/Drivers/boton/{Inc,Src} y app_prueba_boton.{h,c}.
.cproject tiene include path de botón en Debug y Release. El handler y su
prototipo están en USER CODE de stm32f1xx_it.{c,h}. El .ioc registra ambos
flancos y EXTI15_10 priority5 con handler propio (GenerateHandler=false).
No se regeneró Core ni se editaron bloques generados de main.c: la
configuración fina se aplica en el port, igual que para el sensor.
Si se regenera en el futuro, revisar handlers y la adaptación NVIC de 3 bits.
Para ejecutar ahora, compilar los fuentes integrados sin Generate Code.

## Prueba física, después de terminar el ensayo actual

1. Anotar primero los resultados del tramo LED+sensor que ya estaba corriendo.
   Terminar ese debug, refrescar el proyecto y compilar Debug en CubeIDE.
2. Cargar ELF y símbolos nuevos por el OpenOCD externo. Reiniciar y continuar
   con F8. No hace falta cambiar cableado: PB13 al pulsador que cierra a GND.
3. Dejar el botón libre unos segundos y consultar app_boton_prueba:

   | Campo | Esperado |
   | --- | --- |
   | comprobaciones_ok | 8 |
   | fallos | 0 |
   | inicializado / tarea_iniciada | true / true |
   | pulsaciones | 0 antes de pulsar |

4. Reanudar, pulsar y soltar 5 veces con una pausa visible entre pulsaciones.
   Después consultar pulsaciones: debe ser 5. ultimo_evento conserva número
   y tick de la última confirmación. Una pulsación normal mayor de 30 ms
   debe registrarse, y soltar también requiere más de 30 ms para rearmar.
5. Reanudar, mantener apretado 5 s y soltar: el contador debe subir solamente
   una unidad. Pulsar otra vez tras liberar: debe sumar otra unidad.
6. Durante las acciones, LED debe continuar su patrón y el contador intentos
   del sensor debe seguir avanzando cada 3 s. En esta etapa el pulsador no
   cambia esa cadencia ni dispara una lectura adicional.
7. Revisar app_rtos_error=APP_ERROR_NINGUNO, app_heap_libre_tras_init_bytes y
   pila_libre_min_palabras de las tareas. El margen real de heap y stacks
   queda pendiente de leer con esta versión cargada.

BOTON_TIMEOUT es un resultado normal de una espera sin nueva pulsación, no
un fallo de inicialización ni del cableado. ultimo_estado vuelve a TIMEOUT
tras 1 s sin otra pulsación; observar pulsaciones y ultimo_evento para ver
lo que ocurrió. Los rebotes eléctricos rápidos necesitan instrumentación
para cuantificar en hardware; no atribuir a una prueba manual esa medición.
Consultar Expressions con CPU pausada puede afectar un eco del sensor;
dejar correr y recuperar intentos después de reanudar.

## Verificación del agente, 15/10/2026

- 50 comprobaciones del driver C real para ARM, con semáforos, flancos y
  tiempo simulados: parámetros, init fallido, arranque apretado, rebotes de
  presión/liberación, mantenido 3 s, pulsos breves, timeout entre llamadas,
  mutex dentro del presupuesto total, semáforo agrupado y wrap del tick.
  Se probó también ignorar avisos antes del scheduler y aceptar flancos
  mientras el scheduler ya iniciado está suspendido.
- 15 comprobaciones del port C real con HAL simulado: PB13, pull-up, ambos
  flancos, prioridad5, nivel activo bajo y limpieza exclusiva de EXTI13.
- Todas pasaron. No simulan el scheduler real, la forma de onda del rebote,
  el funcionamiento eléctrico del pin ni su convivencia física con el eco.
- Build Debug completo: 0 errores y 0 warnings. text=35244, data=196,
  bss=11588 bytes; linker de 64 KB Flash / 20 KB RAM conservado.
- El ELF contiene las tres tareas y el vector EXTI15_10 fuerte. Los cinco
  modos y los nuevos fuentes pasan compilación sintáctica ARM con
  -Wall -Wextra -Werror. No se repitieron pruebas de drivers que no cambiaron.
- El agente no programó Flash, reinició, pausó ni reanudó la placa.

Asistencia IA: Codex preparó driver, port, integración, pruebas y documentación.
Al finalizar la implementación, la prueba física y los márgenes de memoria estaban pendientes; ver confirmación posterior abajo.

Confirmación posterior del usuario, 15/10: después de corregir un salto de línea pegado en la expresión del debugger, informó que la prueba del pulsador funcionó correctamente en placa. No se proporcionaron cifras de contadores, márgenes de pila ni registro completo de cada caso; esos detalles siguen pendientes.
