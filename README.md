# Obligatorio de Sistemas Embebidos

Proyecto STM32CubeIDE para Blue Pill: drivers de LED, sensor US-015, pulsador y UART RX/TX,
con FreeRTOS. La aplicación final de control por rangos,
lectura adicional por botón y protocolo UART final todavía no está integrada.
Hay comandos temporales de diagnóstico, acordados con el usuario.

## Integración de arquitectura - 19/10/2026

El diseño de aplicación más reciente está en
[Arquitectura_FreeRTOS_Obligatorio1.md](docs/referencias/Arquitectura_FreeRTOS_Obligatorio1.md).
Se implementó una primera etapa seleccionable con Periódica, Botón, Control y
LED por rangos, sin UART final ni cambios de drivers/ports. El default sigue
siendo el ensayo TODO_UART. Ver [cómo seleccionar y probar el modo8](docs/pruebas/16-integracion-local.md).
La integración local compila y pasa pruebas simuladas; todavía no se probó en
placa. Las confirmaciones físicas del sensor, botón y LED previos se conservan.
Las prioridades de tareas de este diseño sustituyen la propuesta del plan17/10;
las prioridades de interrupción permanecen en5.

## Plan vigente

Ver [plan revisado v2](docs/referencias/arquitectura-revisada-v2.pdf), 17/10/2026: propiedad de pines según aclaración de Nacho y propuesta de prioridades para favorecer adquisición. El plan v1 está DEPRECATED. Las prioridades nuevas son propuestas, todavía no aplicadas al firmware.

## Revision vigente del sensor - 17/10/2026

Se simplifico el driver retirando resets RCC y diagnostico serial ampliado.
Se conservan mutex, cola de captura, timeout y cierre tras errores.
Ver [explicacion para la defensa y ensayo pendiente](docs/pruebas/15-sensor-simple.md).
Las etapas 12-14 de diagnostico quedan como historial; ya no se emiten lineas DIAG.
Esta revision compila y pasa pruebas de software. El usuario confirmo en placa
que el problema observado era la superficie apuntada y que el sensor siguio
funcionando correctamente (confirmacion registrada el 18/10/2026).

## Estado actual

El 15/10/2026 el usuario confirmó funcionamiento en placa después de corregir
el perfil de depuración. La recepción UART externa sigue pendiente. El 16/10/2026 se eligió un
NodeMCU ESP8266 Amica como puente desde la PC y se preparó su sketch, compilado
para NodeMCU 1.0. Ver [puente y prueba UART](tools/esp8266/README.md) y el
[cierre anterior](docs/pruebas/11-cierre-15-oct.md).

El modo predeterminado APP_PRUEBA_TODO_UART ejecuta cuatro ensayos:

- LED PB12: 2 s encendido, 2 s apagado, seis alternancias cada 500 ms y 2 s apagado.
- US-015: medición cada 3 s, con mutex y presupuesto total de 200 ms.
  Ausencia de eco y errores no publican una distancia cero ni borran el último
  dato válido; las lecturas siguientes pueden recuperar sin reiniciar init.
- Pulsador PB13: contador de pulsaciones con antirrebote de 30 ms en presión
  y liberación, sin repetición por mantenerlo apretado. No pide mediciones aún.
- UART USART2 9600/8N1: cola TX y tarea por interrupciones; RX por interrupciones
  y cola de bytes. Comandos temporales PING, ECO texto, ESTADO y CONFIG 0..100.
  CONFIG guarda solo un valor de prueba. Mediciones y pulsaciones se publican por
  colas y salen por serial; no se usan diagnósticos globales como comunicación.

El usuario confirmó en placa los ensayos de LED, sensor y pulsador. Mostró una
lectura de 135 mm / 792 us y recuperación del sensor; también hubo episodios
de captura inválida y ECHO alto. Tras desconectar/reconectar y cargar, informó
que el sensor funcionaba y no pudo reproducir el último error. Su causa física
no quedó identificada; no se afirma estabilidad prolongada ni exactitud contra
regla. El pulsador fue confirmado como funcionando, sin valores numéricos de
contadores ni márgenes de pila registrados. Ver las guías por etapa.

UART se retomó por pedido del usuario tras explicar su funcionamiento.
La versión TX anterior permanece en experimental/uart-tx; ahora se añade RX,
recuperación y comandos temporales separados de los drivers. Ver
[ensayo serial y comandos temporales](docs/pruebas/07-uart-rx-tx.md).
Se usará el monitor serial de la PC mediante un NodeMCU ESP8266 Amica,
elegido el 16/10 en lugar del Arduino Uno. El sketch externo está en
tools/esp8266/puente_uart: USB115200 y SoftwareSerial9600/8N1, D5RX<-PA2TX,
D6TX->PA3RX, GND común. El soporte ESP8266 3.1.2 quedó instalado en esta PC
y el sketch compiló sin errores ni warnings. Al preparar la prueba Windows
no mostraba aún el dispositivo USB ni COM: no se confirmó el controlador ni
se cargó el ESP. La prueba física UART sigue pendiente. El ST-Link/V2 común
no transporta UART por SWD.
La confirmación del funcionamiento en placa no valida el intercambio serial.

## Hardware

| Función | Pin |
| --- | --- |
| US-015 TRIG | PA6 / TIM3_CH1 |
| US-015 ECHO, mediante slider y divisor | PA10 / TIM1_CH3 |
| LED externo, activo alto | PB12 |
| Pulsador a GND, pull-up, EXTI ambos flancos | PB13 / EXTI13 |
| USART2 TX / RX | PA2 / PA3 |
| SWDIO / SWCLK | PA13 / PA14 |

ECHO -> slider -> 10 kOhm -> PA10; PA10 -> 18 kOhm -> GND. El contacto libre
del slider simula ausencia de eco. LED: PB12 -> 330 Ohm -> ánodo; cátodo a GND.
STM32 a 3,3 V, sensor a 5 V y GND común. PA15/PB3/PB4 siguen reservados para
depuración; se conserva JTAG de 5 pines y SWD, sin introducir NOJTAG.

## Abrir, compilar y depurar

Base: CubeIDE 1.19.0, STM32CubeF1 V1.8.7, STM32F103C8Tx, HSI 8 MHz sin PLL.
Linker conservador: 64 KB Flash / 20 KB RAM. FreeRTOS CMSIS_V1, tick de 1 ms,
heap de 12288 bytes; SysTick para kernel y TIM4 para HAL.

1. Clonar y usar File -> Import -> General -> Existing Projects into Workspace.
   Desmarcar Copy projects into workspace. Abrir esa misma carpeta en VS Code.
2. Guardar, refrescar el proyecto con F5 y compilar Debug. Si no reconoce los
   include paths nuevos, cerrar y reabrir el proyecto en CubeIDE.
3. Compilar los fuentes ya integrados, sin Generate Code para esta prueba.
   Los ports completan la configuración fina de timers y EXTI después de
   MX_Init. Si se regenera en el futuro, revisar handlers propios y el ajuste
   CMSIS/NVIC explicado abajo antes de cargar el firmware.
4. Ejecutar tools/openocd/find_cubeide_tools.bat y luego start_openocd.bat.
   El launcher usa SWD a 1000 kHz y hace reset halt. No iniciar dos servidores
   sobre el mismo programador. tool_paths.txt contiene rutas locales y se ignora.
5. CubeIDE -> Debug Configurations -> GDB Hardware Debugging: proyecto Obligatorio,
   Debug/Obligatorio.elf, arm-none-eabi-gdb.exe de CubeIDE, Generic TCP/IP,
   127.0.0.1:3333 (evitar localhost), Load image y Load symbols desde el binario del proyecto.
6. Terminar la sesión anterior y cargar ELF y símbolos nuevos juntos. Reiniciar
   antes de F8; si la configuración no lo hace, usar `monitor reset halt` en
   Debugger Console y luego F8.

Para la sesión actual quedó preparado el perfil local **Obligatorio OpenOCD local**:
usa IPv4 explícito, reset antes/después de cargar y compara vectores/código.
Para el equipo se comparte tools/openocd/Obligatorio_OpenOCD.launch.example;
copiarlo como .launch y configurar la ruta GDB de cada PC. Ver tools/openocd/README.md
y docs/pruebas/10-revision-depuracion.md. Se detectó que localhost elegía
un servicio IPv6 de VS Code con un estado distinto al OpenOCD del BAT.

El servidor ST-LINK original rechazaba la verificación del dispositivo;
OpenOCD permitió depurarlo. Reportó device id 0x10010414 y 256 KiB de Flash;
eso no basta para identificar el silicio ni ampliar el linker.

## Adaptación NVIC de esta placa

FreeRTOS se detenía en configASSERT al iniciar el scheduler: el STM32F103
configurado esperaba 4 bits de prioridad, pero la prueba del registro NVIC
devolvió 0xE0, equivalente a 3 bits implementados.

Se mantiene OBLIGATORIO_NVIC_PRIO_BITS=3U en Debug/Release, CMSIS/HAL y
configPRIO_BITS coherentes, tick/PendSV en 7 y límite FromISR en 5.
No se deshabilitó configASSERT ni se alteró el port de FreeRTOS. Revisar el
override de stm32f103xb.h al regenerar bibliotecas. Detalles en
[prueba del LED](docs/pruebas/01-led.md).

## Pruebas y diagnóstico

[Revisión de ECHO alto y reposo de TRIG](docs/pruebas/14-echo-alto-y-trig.md), 17/10: diagnóstico por intento limpio, reset selectivo y TRIG GPIO bajo en reposo. El fallo físico sigue pendiente de verificar.


[Recuperación reforzada y prueba de reproducción](docs/pruebas/13-recuperacion-sensor.md),17/10: reinicialización de timers tras error; DIAG agrega ms y rear. Pendiente validación física.


Diagnóstico serial del sensor agregado el17/10: [guía y significado de DIAG](docs/pruebas/12-diagnostico-serial-sensor.md). Cada intento añade foto del motivo, ECHO y contadores para observar sin pausar. Pendiente validación del usuario en placa.


El selector está en Proyecto/App/Inc/app_pruebas_config.h. Mantiene los modos
LED, SENSOR, LED_SENSOR, BOTON, LED_SENSOR_BOTON, UART y TODO_UART. Las pruebas son tareas de
aplicación separadas de los drivers; se podrán sustituir por la aplicación final.

- [LED y prioridades NVIC](docs/pruebas/01-led.md).
- [US-015 y timeouts](docs/pruebas/02-us015.md).
- [LED y sensor concurrentes](docs/pruebas/03-led-sensor.md).
- [Inicialización y diagnóstico ECHO alto](docs/pruebas/04-inicio-sensor.md).
- [Pulsador y prueba conjunta](docs/pruebas/05-boton.md).
- [UART RX/TX, PuTTY y protocolo temporal](docs/pruebas/07-uart-rx-tx.md).
- [Arranque HSI y Error_Handler antes de las tareas](docs/pruebas/08-arranque-hsi.md).
- [Definiciones privadas y límites de los ports](docs/pruebas/09-capas-ports.md).
- [Revisión de conexión y perfil OpenOCD local](docs/pruebas/10-revision-depuracion.md).
- [Cierre confirmado y prueba UART pendiente](docs/pruebas/11-cierre-15-oct.md).

Observar app_led_prueba, app_sensor_prueba, app_boton_prueba, port_us015_diag,
uart_diag, app_uart_prueba y app_rtos_error. BOTON_TIMEOUT es una espera normal sin nueva
pulsación. Para el sensor, ultima_valida indica si la distancia guardada
corresponde al último intento o es un dato anterior conservado.

Usar Expressions con CPU pausada; Live Expressions indicó Feature not available
con esta configuración genérica. Pausar durante un eco puede invalidar ese
intento; evaluar recuperación tras reanudar. En las expresiones escribir solo
el nombre, sin comentarios ni saltos de línea pegados.

Build Debug con UART: 0 errores y 0 warnings; text=38872, data=192,
bss=15776 bytes (incluye el heap RTOS). Ver el detalle de memoria y la
matriz física en docs/pruebas/07-uart-rx-tx.md. Pruebas ARM del C real con
dependencias simuladas: UART385, sensor38+57 y botón50+15, todas pasaron.
Los siete modos pasaron compilación sintáctica con -Wall -Wextra -Werror.
Estas pruebas no sustituyen validación eléctrica, planificación real ni
recepción de una PC. Ver tests/uart, tests/us015 y tests/boton.
Los mínimos reales de heap/pilas y la prueba prolongada siguen pendientes.

## Equipo y referencias

Guardar actualiza archivos locales; commit registra una versión; push comparte
commits y pull incorpora cambios del equipo. Coordinar ediciones del .ioc.
Se versionan fuentes, bibliotecas, configuración de proyecto, .ioc y guías;
Debug/, Release/, sesiones y cachés personales quedan locales.

- docs/referencias/consigna.docx: letra original.
- docs/referencias/arquitectura-revisada-v2.pdf: plan vigente; arquitectura-base.pdf es histórico DEPRECATED.
- docs/referencias/guia-openocd.pdf: procedimiento docente.
- AGENTS.md: contexto y reglas de trabajo para Codex.

Pendientes: unir eventos de botón a adquisiciones, Control/LED por rangos,
definir el protocolo final junto con el equipo y validar RX/TX UART con el
NodeMCU ESP8266 y el monitor serial de la PC. La recomendación de priorizar sensor todavía no se aplicó:
sensor1, UART TX2 y demás ensayos1.
Codex asistió en implementación, integración, documentación y pruebas de software;
las confirmaciones físicas indicadas corresponden al usuario.
