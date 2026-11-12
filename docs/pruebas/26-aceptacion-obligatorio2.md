# Pruebas de aceptación del Obligatorio 2

12/11/2026. Banco con Raspberry Pi 3 B+, STM32 y enlace aislado por dos
4N25 a 4800 baudios, 8N1. Se utilizó la versión integrada de firmware,
gestor y web. La evidencia combina exportaciones CSV revisadas y
observaciones informadas por quien operó el banco.

## Resultados en placa

| Caso | Resultado y evidencia |
| --- | --- |
| UART → MariaDB → historial web | El historial mostró las adquisiciones periódicas y por pulsador. El ID STM32 482 figura como pulsador, con 257 mm. Los IDs 486–490 se mostraron como sin eco y sin distancia. Las periódicas se recuperaron a partir del ID 491. |
| Medición solicitada desde la web | La primera exportación con W tenía 797 filas y cuatro medidas web correctas. La exportación final contiene dos medidas web correctas y una medida web sin eco, identificadas abajo. |
| Orden y exportación | El operador confirmó que el historial presenta las más recientes arriba. La consulta ordena antes de paginar. La exportación conserva el orden cronológico y la hora UTC. |
| Umbrales y reinicio de la STM32 | La web confirmó el guardado y aplicación de 300/600 mm. El operador confirmó que los recuperó al reiniciar solo la STM32 y al apagar y encender las dos placas. |
| Arranque automático | El operador informó el funcionamiento tras seguir la instalación y la prueba de arranque. La configuración usa los servicios de MariaDB, gestor UART y web de la [guía de arranque](../tareas/arranque-automatico.md). |
| Pérdida y recuperación del enlace | El operador confirmó la recuperación en la corrida final. La exportación muestra el reinicio de la secuencia STM32 y una medida web correcta posterior. El CSV no registra lo que mostró la pantalla mientras el enlace estuvo caído. |
| LED | Las frecuencias esperadas con 300/600 mm son 5 Hz por debajo de 300 mm, 2 Hz desde 300 mm hasta menos de 600 mm y 0,5 Hz desde 600 mm. No se registró una medición instrumental de esas frecuencias en la corrida final. |

## Exportación final

Se revisó `mediciones(2).csv`, exportado desde la web. Contiene 66 filas
entre 14:26:22.781 y 14:29:48.396 UTC del 12/11/2026. Hay 31 periódicas
correctas, 30 periódicas sin eco, dos pulsaciones correctas, dos mediciones
web correctas y una medición web sin eco. No hay IDs de MariaDB duplicados
en ese archivo. La distancia queda vacía cuando el resultado es un error.

| ID MariaDB | ID STM32 | Recepción UTC | Origen | Resultado |
| ---: | ---: | --- | --- | --- |
| 2623 | 1184 | 14:27:38.047 | Web | Sin eco, sin distancia |
| 2626 | 1187 | 14:27:45.618 | Web | Correcta, 79 mm |
| 2660 | 4 | 14:29:43.024 | Web | Correcta, 78 mm, después de que la secuencia volvió a empezar |

La Pi se probó en una red local. Se ajustó su reloj antes de la
exportación final. Las exportaciones anteriores conservan las fechas que
tenía la Pi al recibir esas tramas. La fecha de MariaDB corresponde a la
recepción de la línea por el gestor.

Los resultados automatizados y el procedimiento de instalación están en
la [integración web](../tareas/integrar-medicion-web.md) y la
[guía de arranque automático](../tareas/arranque-automatico.md).
