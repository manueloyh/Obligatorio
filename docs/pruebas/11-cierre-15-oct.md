# Cierre y estado compartido — 15/10/2026

El usuario confirmó «anda todo perfe» después de probar el perfil OpenOCD
corregido. Se registra como confirmación del usuario del arranque y del
funcionamiento conjunto en placa. No se inventan valores de contadores,
tiempos de ejecución, exactitud del sensor ni márgenes de memoria físicos.

## Qué se comparte en main

- UART USART2 9600/8N1 por interrupciones. TX con cola de tramas completas
  copiadas y tarea única; RX con cola de bytes y detección de discontinuidad.
- Ensayo APP_PRUEBA_TODO_UART que conserva LED, sensor cada3s y pulsador,
  y publica eventos por colas hacia la tarea de diagnóstico serial.
- Comandos TEMPORALES acordados: PING, ECO texto, ESTADO, CONFIG0..100.
  CONFIG solo guarda un valor de prueba en RAM. No configura rangos ni
  períodos del sistema y se pierde al reiniciar. No es el protocolo final.
- Ports con HAL directo y pines privados, sin incluir main.h ni App.
  CubeMX conserva la inicialización de periféricos/handles; este cambio no
  añade una OSAL ni convierte los drivers en independientes de FreeRTOS.
- Heap RTOS12288bytes, NVIC de3bits y configASSERT conservados. No se cambió
  el linker64KBFlash/20KBRAM ni se amplió según la Flash reportada por OpenOCD.
- Diagnóstico acotado de HSI previo a SystemClock_Config, todavía en el código.
  No atribuir el éxito exclusivamente a ese ajuste: el diagnóstico de falla
  física HSI fue provisional y el problema de conexión quedó documentado.
- Perfil OpenOCD local corregido y plantilla compartible .launch.example.

## Qué pasó con la depuración

GDB usaba localhost:3333 y conectaba al servicio IPv6 de VS Code, mientras
el OpenOCD del BAT escuchaba en IPv4. Ambos mostraban estados distintos.
Además, el perfil anterior no ejecutaba reset antes/después de la carga.
Los contadores en cero y pausas en Reset_Handler no bastaban para concluir
una falla del sensor o del oscilador físico.

Se preparó Obligatorio OpenOCD local: IP explícita127.0.0.1:3333, reset halt
antes/después de cargar, mismo ELF para imagen/símbolos y compare-sections
de vectores/código. El usuario probó y confirmó funcionamiento. El agente
no programó, reinició ni reanudó la placa. Evidencias en doc10.

La plantilla permite recrear el perfil en otras PCs, eligiendo su ruta GDB.
No se suben archivos .launch personales, Debug/, Release/, tool_paths.txt
ni cachés del editor. El cambio previo de env-hash de language.settings.xml
es una caché local y no forma parte del commit de firmware.

## Pruebas de software

- Build Debug:0errores/0warnings; text38872,data192,bss15776bytes. El heap
  RTOS está incluido dentro de bss; no sumarlo otra vez.
- ARM con dependencias simuladas: UART126driver +45port +214parser; sensor
  38driver +57port; botón50driver +15port; helper HSI15checks.
- Cuatro ports compilan con Werror y main.h prohibido, sin dependencias
  transitivas de App; pines privados de LED/botón/ECHO coinciden con IOC.
- Siete modos pasaron compilación sintáctica con Werror al integrar UART.
- Banco adicional con kernel/heap FreeRTOS reales y hardware simulado:
  app_init pasó8checks, creó6tareas y dejó2224bytes libres. No es una medición
  en placa ni una prueba de preempción o tiempos eléctricos reales.

## Próxima prueba — 16/10/2026

Recibir comandos UART en la STM32 desde un Arduino Uno, usando el monitor
serial de la PC. El esquema acordado es:

PC/monitor serial <-> Arduino Uno <-> USART2 de STM32 (PA2TX/PA3RX).

No se implementó todavía el código de puente del Arduino dentro de este
repositorio. No se afirma validación física de RX, intercambio de comandos
ni entrega de mensajes al monitor solo por haber confirmado el arranque.
El driver STM32 no depende de quién envía: deben coincidir9600/8N1 y formato.
Resolver los niveles lógicos de TX del Uno hacia RX de STM32 (3,3V).

Comprobar PING/PONG, ECO, ESTADO y CONFIG válida/inválida; líneas cortadas,
descarte/recuperación, comandos simultáneos con sensor/LED/pulsador y contadores
de saturación/error. No definir el protocolo de producto sin el equipo.

Otros pendientes: botón que solicite lectura adicional, Control/LED por rangos,
OSAL si se adopta ese aislamiento, estabilidad prolongada y memoria medida.
La recomendación de dar mayor prioridad al sensor está registrada pero aún no
aplicada: tarea sensor1, TX UART2, demás ensayos1. No se cambió planificación
aprovechando este commit de publicación.

Codex asistió en implementación, revisión, documentación y pruebas simuladas;
la confirmación de funcionamiento físico corresponde al usuario.
