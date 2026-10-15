# Obligatorio de Sistemas Embebidos

Proyecto STM32CubeIDE para Blue Pill: drivers de LED, sensor US-015 y pulsador,
con FreeRTOS. La aplicación final de control por rangos,
lectura adicional por botón y comandos UART todavía no está integrada.

## Estado actual

El modo predeterminado APP_PRUEBA_LED_SENSOR_BOTON ejecuta tres ensayos:

- LED PB12: 2 s encendido, 2 s apagado, seis alternancias cada 500 ms y 2 s apagado.
- US-015: medición cada 3 s, con mutex y presupuesto total de 200 ms.
  Ausencia de eco y errores no publican una distancia cero ni borran el último
  dato válido; las lecturas siguientes pueden recuperar sin reiniciar init.
- Pulsador PB13: contador de pulsaciones con antirrebote de 30 ms en presión
  y liberación, sin repetición por mantenerlo apretado. No pide mediciones aún.

El usuario confirmó en placa los ensayos de LED, sensor y pulsador. Mostró una
lectura de 135 mm / 792 us y recuperación del sensor; también hubo episodios
de captura inválida y ECHO alto. Tras desconectar/reconectar y cargar, informó
que el sensor funcionaba y no pudo reproducir el último error. Su causa física
no quedó identificada; no se afirma estabilidad prolongada ni exactitud contra
regla. El pulsador fue confirmado como funcionando, sin valores numéricos de
contadores ni márgenes de pila registrados. Ver las guías por etapa.

UART se retiró de main por pedido del usuario para revisarla y comprenderla
antes de integrarla. La implementación anterior quedó conservada en
[experimental/uart-tx](https://github.com/manueloyh/Obligatorio/tree/experimental/uart-tx).
main no contiene driver propio UART, tarea TX ni mensajes TEST. Se conserva
únicamente el mapeo y la inicialización HAL de USART2 que ya tenía la base;
no se inicia transmisión ni se habilita su interrupción. Ver
[retirada de UART](docs/pruebas/06-uart-aplazada.md).

## Hardware

| Función | Pin |
| --- | --- |
| US-015 TRIG | PA6 / TIM3_CH1 |
| US-015 ECHO, mediante slider y divisor | PA10 / TIM1_CH3 |
| LED externo, activo alto | PB12 |
| Pulsador a GND, pull-up, EXTI ambos flancos | PB13 / EXTI13 |
| USART2 TX / RX, reserva del mapeo base | PA2 / PA3 |
| SWDIO / SWCLK | PA13 / PA14 |

ECHO -> slider -> 10 kOhm -> PA10; PA10 -> 18 kOhm -> GND. El contacto libre
del slider simula ausencia de eco. LED: PB12 -> 330 Ohm -> ánodo; cátodo a GND.
STM32 a 3,3 V, sensor a 5 V y GND común. PA15/PB3/PB4 siguen reservados para
depuración; se conserva JTAG de 5 pines y SWD, sin introducir NOJTAG.

## Abrir, compilar y depurar

Base: CubeIDE 1.19.0, STM32CubeF1 V1.8.7, STM32F103C8Tx, HSI 8 MHz sin PLL.
Linker conservador: 64 KB Flash / 20 KB RAM. FreeRTOS CMSIS_V1, tick de 1 ms,
heap de 8192 bytes; SysTick para kernel y TIM4 para HAL.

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
   localhost:3333, Load image y Load symbols desde el binario del proyecto.
6. Terminar la sesión anterior y cargar ELF y símbolos nuevos juntos. Reiniciar
   antes de F8; si la configuración no lo hace, usar `monitor reset halt` en
   Debugger Console y luego F8.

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

El selector está en Proyecto/App/Inc/app_pruebas_config.h. Mantiene los modos
LED, SENSOR, LED_SENSOR, BOTON y LED_SENSOR_BOTON. Las pruebas son tareas de
aplicación separadas de los drivers; se podrán sustituir por la aplicación final.

- [LED y prioridades NVIC](docs/pruebas/01-led.md).
- [US-015 y timeouts](docs/pruebas/02-us015.md).
- [LED y sensor concurrentes](docs/pruebas/03-led-sensor.md).
- [Inicialización y diagnóstico ECHO alto](docs/pruebas/04-inicio-sensor.md).
- [Pulsador y prueba conjunta](docs/pruebas/05-boton.md).

Observar app_led_prueba, app_sensor_prueba, app_boton_prueba, port_us015_diag,
y app_rtos_error. BOTON_TIMEOUT es una espera normal sin nueva
pulsación. Para el sensor, ultima_valida indica si la distancia guardada
corresponde al último intento o es un dato anterior conservado.

Usar Expressions con CPU pausada; Live Expressions indicó Feature not available
con esta configuración genérica. Pausar durante un eco puede invalidar ese
intento; evaluar recuperación tras reanudar. En las expresiones escribir solo
el nombre, sin comentarios ni saltos de línea pegados.

Último build limpio Debug: 0 errores y 0 warnings; text=28184, data=112, bss=11216 bytes.
Pruebas ARM del C real con dependencias simuladas: sensor 38 y port sensor
57, verificadas tras retirar UART. Las 50 del botón y 15 del port botón
pasaron en su implementación; su código no cambió en esta retirada. Los cinco
modos pasaron compilación sintáctica al integrarlos. Estas pruebas no sustituyen la validación eléctrica,
la planificación real, la exactitud del sensor o la recepción de una PC.
Ver [tests/us015](tests/us015/README.md) y [tests/boton](tests/boton/README.md).
Los márgenes de memoria y la prueba prolongada siguen pendientes de registrar.

## Equipo y referencias

Guardar actualiza archivos locales; commit registra una versión; push comparte
commits y pull incorpora cambios del equipo. Coordinar ediciones del .ioc.
Se versionan fuentes, bibliotecas, configuración de proyecto, .ioc y guías;
Debug/, Release/, sesiones y cachés personales quedan locales.

- docs/referencias/consigna.docx: letra original.
- docs/referencias/arquitectura-base.pdf: plan; el pinout vigente es el de arriba.
- docs/referencias/guia-openocd.pdf: procedimiento docente.
- AGENTS.md: contexto y reglas de trabajo para Codex.

Pendientes: unir eventos de botón a adquisiciones, Control/LED por rangos,
retomar UART y definir su protocolo/comandos junto con el equipo antes de integrarlos.
Codex asistió en implementación, integración, documentación y pruebas de software;
las confirmaciones físicas indicadas corresponden al usuario.
