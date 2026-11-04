# Reparto de trabajo del obligatorio 2

Acuerdo inicial del 04/11/2026. Contratos: [interfaces v1](obligatorio2-contratos.md).
Son objetivos de implementación; el firmware actual conserva el protocolo del
obligatorio 1. Los nombres de los compañeros se completan al asignar las tareas.

| Responsable | Área y archivos | Primera entrega | Revisor |
| --- | --- | --- | --- |
| Usuario de este chat | UART, almacenamiento y consultas en raspberry/servicio/ y raspberry/sql/; prueba inicial raspberry/guardar_tramas.py | Prueba Python-MariaDB, luego recepción UART real | Compañero 1 |
| Compañero 1 | Firmware en Proyecto/ y tests/app/ | Comandos correlacionados, medición remota y restauración tras arranque | Compañero 2 |
| Compañero 2 | Servidor y pantalla en raspberry/web/ | Estado, medir ahora, historial, descarga y umbrales con un cliente simulado del gestor | Usuario de este chat |

El servicio es único dueño del puerto UART y de las consultas/escrituras de datos.
La web no abre UART ni accede directamente a MariaDB: usa las operaciones del
contrato local. El responsable de servicio mantiene también el simulador de esa
interfaz; mientras no exista, web usa un doble con los ejemplos del contrato.
Cada cambio de contrato se coordina con sus consumidores y actualiza su documento.
No desarrollar dos implementaciones distintas del mismo gestor o parser.

Ramas sugeridas: codex/raspi-guardar-tramas (actual), codex/stm32-comandos-obl2,
codex/web-obl2. Crear cada rama desde main actualizado después de publicar esta
base; no comenzar desde copias antiguas del ZIP. Cada tarea conserva su contexto
propio en docs/tareas/. Coordinar un responsable si hay cambios de IOC o .cproject.

Elegimos como extra el arranque automático de servicios. Servicio y web preparan
sus unidades de inicio después de funcionar manualmente; el responsable Raspberry
coordina la prueba conjunta de apagado/encendido. No añadir un segundo sensor en
esta etapa. Cada integrante debe entender y defender el recorrido completo.

## Secuencia y aceptación

1. Base compartida: acordar estas interfaces; web puede comenzar con datos ficticios.
2. Raspberry: insertar una MEAS y un ERR,SENSOR reales de prueba, comprobar UTC,
   NULL ante error y rechazo de datos inválidos. Registrar IDs para limpiar pruebas.
3. STM32: demostrar adquisición W sin alterar calendario P, IDs de solicitud en
   respuestas y recuperación de umbrales con confirmación después de reiniciar.
4. Integración: web pide nueva medida, muestra error de sensor y desconexión;
   historial filtra por fecha, pagina y exporta sin cargar todo en memoria.
5. Todos: probar reinicio STM32, reinicio Raspberry y corte eléctrico; comprobar
   configuración aplicada, servicios automáticos y ausencia de receptores duplicados.

Cada PR explica cambios, contratos afectados, pruebas y pasos manuales de despliegue.
Un pull no aplica SQL ni carga firmware. Los ensayos físicos se registran como
resultados del equipo; los tests con dobles no sustituyen esas pruebas.
