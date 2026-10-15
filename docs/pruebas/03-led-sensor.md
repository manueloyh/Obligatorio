# Prueba 3: LED y sensor concurrentes

## Qué se ejecuta

app_pruebas_config.h selecciona APP_PRUEBA_LED_SENSOR. app_init inicializa
ambos drivers una vez y crea dos tareas independientes de prioridad 1:

- prueba_led: pila de 256 palabras, secuencia de 2 s encendido, 2 s apagado,
  seis alternancias cada 500 ms y 2 s apagado. Un ciclo dura unos 9 s.
- prueba_us015: pila de 512 palabras, lectura cada 3 s con presupuesto total
  de 200 ms. La espera de captura bloquea solo esta tarea.

uart_tx continúa como tarea de prioridad 2, con pila de 256 palabras; espera
una cola y el fin de transmisión por interrupciones. Las esperas FreeRTOS
ceden CPU, por lo que el LED puede avanzar mientras el sensor espera un eco.
No se asigna una frecuencia del LED según distancia: eso corresponde a Control.
Los ensayos individuales APP_PRUEBA_LED y APP_PRUEBA_SENSOR siguen disponibles.

## Cómo probar en placa

1. Terminar la sesión de debug anterior. Guardar/refrescar y compilar Debug
   en CubeIDE, usando los fuentes integrados, sin Generate Code.
2. Con OpenOCD abierto, cargar el ELF y símbolos nuevos, hacer reset y continuar
   con F8. Si la configuración no reinicia al cargar, usar en Debugger Console
   `monitor reset halt` y luego F8.
3. Con slider cerrado y una superficie plana delante, dejar correr al menos
   30 s sin pausas. Observar la secuencia del LED durante las mediciones.
4. Pausar y observar:

   | Expresión | Resultado esperado |
   | --- | --- |
   | app_led_prueba.comprobaciones_ok | 9 |
   | app_led_prueba.fallos | 0 |
   | app_led_prueba.ciclos | Avanza cada ciclo visual |
   | app_sensor_prueba.comprobaciones_ok | 6 |
   | app_sensor_prueba.fallos_contrato | 0 |
   | app_sensor_prueba.intentos | Avanza cada 3 s |
   | app_sensor_prueba.ultimo_estado | US015_OK cuando hay eco válido |
   | app_sensor_prueba.ultima_medicion_valida.distancia_mm | Última distancia válida |
   | app_rtos_error | APP_ERROR_NINGUNO |

5. Reanudar. Abrir slider y dejar correr 12 s: el LED debe continuar su patrón.
   Pausar: sin_eco debe aumentar; ultima_valida=false y el último dato válido
   se conserva. Reanudar, cerrar slider y esperar 12 s. Al obtener eco válido,
   recuperaciones debe aumentar y el LED debe haber seguido funcionando.
6. Revisar pila_libre_min_palabras de ambos ensayos y de uart_tx_diag: son
   palabras de 4 bytes y deben conservar margen. app_heap_libre_tras_init_bytes
   muestra bytes libres al finalizar app_init, no un valor actualizado en vivo.

Expressions comunes se consultan con CPU pausada. Target not available mientras
corre no demuestra un fallo del firmware. Pausar la CPU durante un eco puede
perder un flanco o dejar un desborde pendiente; reanudar y permitir nuevos
intentos antes de juzgar. Para estudiar fallos intermitentes, registrar intentos,
validas, sin_eco y otros_errores antes y después de un tramo sin pausas.

## Evidencia y límites

El usuario confirmó previamente el patrón LED individual. El 15/10/2026 mostró
US015_OK, distancia 135 mm, pulso 792 us y recuperaciones=1 tras un intento con
US015_ERR_RANGO / PORT_DIAG_DESBORDE. Eso confirma lectura y recuperación, pero
no estabilidad continua ni exactitud contra una regla. DESBORDE significa que
el timer terminó su ventana sin completar una captura aceptable; la causa
física o una posible interferencia de la pausa aún no están determinadas.
La prueba simultánea queda pendiente de cargar y observar en hardware.
El agente no programó ni reanudó la placa para esta modificación.

## Verificación de esta modificación

Build Debug del agente: 0 errores y 0 warnings; text=33420, data=96,
bss=11592 bytes. El ELF contiene app_prueba_led_task, app_prueba_sensor_task
y ambos diagnósticos. Los modos LED, SENSOR y LED_SENSOR pasan compilación
sintáctica ARM con -Wall -Wextra -Werror. Git diff --check no reportó errores.
No se repitieron los ensayos de los drivers, cuyo código no cambió en esta
modificación. El heap restante y los márgenes de pila deben comprobarse en placa.
Actualización de diagnóstico de arranque: ver [04-inicio-sensor.md](04-inicio-sensor.md). El init estaba correcto; un rechazo temprano por ECHO alto dejaba INACTIVO sin actualizar. Se corrigió y se agregaron indicadores de inicio y contadores específicos. Carga de esta corrección pendiente.

Confirmación posterior del usuario, 15/10: informó que LED y sensor funcionaban juntos. No se registraron en el chat valores de margen de pila ni un tramo prolongado sin fallos. El modo actual también incorpora el ensayo del pulsador; ver 05-boton.md.
