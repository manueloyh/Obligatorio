# Obligatorio de Sistemas Embebidos

Proyecto Blue Pill STM32F103C8T6 con US-015: medición periódica y por botón, LED por rangos, FreeRTOS y UART con segunda placa.

## Estado

Base CubeIDE 1.19.0 y STM32CubeF1 V1.8.7. El equipo confirmó build sin errores ni warnings y depuración de la base con OpenOCD externo. El mapeo de periféricos está aplicado en Obligatorio.ioc y fue cargado y exportado por CubeMX. Los fuentes C del mapeo ya fueron regenerados en CubeIDE y el ejecutable se actualizó el 14/10/2026 a las 11:55, según los archivos locales y el build informado por el usuario. Este mapeo todavía no se verificó en hardware. Driver de LED y tarea de prueba implementados. FreeRTOS CMSIS_V1 está incorporado con tick de 1 ms, heap de 8192 bytes y HAL timebase en TIM4. La prueba compila y el usuario confirmó en su placa el patrón visual del LED tras corregir las prioridades NVIC.

HSI 8 MHz sin PLL; linker 64 KB Flash y 20 KB RAM. OpenOCD reportó 256 KiB; se conserva el linker hasta verificar el dispositivo físico.

## Hardware acordado

| Función | Pin |
| --- | --- |
| TRIG | PA6 / TIM3_CH1 |
| ECHO mediante slider y divisor | PA10 / TIM1_CH3 |
| LED externo activo en alto | PB12 |
| Pulsador a GND con pull-up | PB13 / EXTI13 |
| USART2 TX / RX | PA2 / PA3 |
| SWDIO / SWCLK | PA13 / PA14 |

ECHO -> slider -> 10 kOhm -> PA10, con 18 kOhm de PA10 a GND. Abrir slider corta ECHO y mantiene entrada baja. LED: PB12 -> 330 Ohm -> ánodo; cátodo a GND. STM32 a 3,3 V y sensor a 5 V, GND común.

## Abrir y compilar

1. Clonar a una carpeta local.
2. CubeIDE: File -> Import -> General -> Existing Projects into Workspace. Seleccionar carpeta clonada y desmarcar Copy projects into workspace para conservar la misma copia local.
3. VS Code: File -> Open Folder y abrir esa misma carpeta.
4. CubeIDE: Obligatorio -> Project -> Build Project. Confirmar 0 errors y Debug/Obligatorio.elf.
5. Guardar cambios de VS Code y refrescar CubeIDE (F5 sobre el proyecto) antes de compilar.

Al agregar Proyecto/, configurar include paths y comprobar que los .c se compilen. Debug/, Release/ y .launch son locales. Se versionan .project, .cproject, .mxproject, .settings/, fuentes, bibliotecas y .ioc.

## Aplicar el mapeo en CubeIDE

Refrescar el proyecto (F5), cerrar y reabrir Obligatorio.ioc si estaba abierto antes de la edición externa. Verificar etiquetas LED en PB12, BOTON en PB13, US015_TRIG en PA6 y US015_ECHO en PA10. Luego usar Project -> Generate Code para generar la inicialización y compilar.

Configuración inicial: LED en bajo; botón con pull-up y EXTI por flanco descendente; UART2 asíncrona 9600 bit/s, 8N1; captura directa TIM1_CH3 y salida PWM TIM3_CH1. Los contadores de ambos timers tienen base de 1 microsegundo con el reloj actual de 8 MHz (PSC=7). TIM3 todavía tiene pulso cero: su duración, modo de un pulso y arranque se definirán con el driver del sensor. No iniciar PWM continuo como implementación de TRIG.

Las interrupciones NVIC de botón, captura y UART aún no están habilitadas: se integrarán junto con sus handlers y objetos de sincronización. FreeRTOS ya está habilitado. Sus interrupciones SVC, PendSV y SysTick y la base HAL en TIM4 están configuradas; las IRQ de los otros dispositivos se activarán al integrarlos.

SYS conserva JTAG de 5 pines y SWD habilitados, como tras reset, para no introducir NOJTAG. Reservar PA15/PB3/PB4; el ST-Link continúa conectado por SWD a PA13/PA14. La selección JTAG en CubeMX no cambia el transporte SWD de OpenOCD.

## OpenOCD

El servidor ST-LINK devolvía Could not verify ST device; el equipo confirmó conexión usando OpenOCD externo. La guía docente está en docs/referencias/guia-openocd.pdf.

1. tools/openocd/find_cubeide_tools.bat busca herramientas en C:/ST y genera tool_paths.txt local.
2. tools/openocd/start_openocd.bat utiliza esas rutas. Mantener consola abierta; el arranque hace reset halt. No iniciar mientras otro servidor usa el programador.
3. CubeIDE: Debug Configurations -> GDB Hardware Debugging. Main: Obligatorio y Debug/Obligatorio.elf. Debugger: ruta de arm-none-eabi-gdb.exe encontrada, Use remote target, Generic TCP/IP, localhost:3333. Startup: Load image y Load symbols desde el ejecutable del proyecto.
4. Apply -> Debug; comprobar pausa en main() y continuar con F8.

Los helpers del repositorio evitan rutas personales en el launcher, pero todavía no se probaron contra hardware. La prueba confirmada corresponde al procedimiento original. Si CubeIDE no está en C:/ST, adaptar su búsqueda en find_cubeide_tools.bat. Revisar alimentación/cableado y velocidad SWD si se pierde conexión.

## Equipo y referencias

Guardar actualiza archivos locales; commit registra versión local; push comparte commits; pull incorpora cambios del equipo. Usar ramas por cambio y coordinar ediciones del .ioc.

- docs/referencias/consigna.docx: letra original.
- docs/referencias/arquitectura-base.pdf: plan, cuyos pines antiguos se sustituyen por este mapeo.
- docs/referencias/guia-openocd.pdf: procedimiento docente.
- AGENTS.md: contexto, arquitectura y etapas para Codex.

Segunda placa, campos completos de STATUS y parámetros finales siguen pendientes. Registrar uso de IA y verificaciones reales en la entrega.

## Prueba del LED

Ver docs/pruebas/01-led.md. El firmware actual repite 2 s encendido, 2 s apagado, seis alternancias cada 500 ms y 2 s apagado. app_led_prueba permite observar nueve comprobaciones de API, fallos y ciclos sin UART. Build Debug verificado por el agente: 0 errores y 0 warnings. El usuario confirmó el patrón visual en la placa el 14/10/2026; informó brillo tenue. Los contadores y el margen de pila no se inspeccionaron todavía.

La placa usada reporto 3 bits NVIC (0xE0) al iniciar FreeRTOS. Se adapto CMSIS/HAL y FreeRTOS con OBLIGATORIO_NVIC_PRIO_BITS=3U en Debug/Release, prioridad minima y tick 7, limite FromISR 5. Mantener configASSERT. Revisar la adaptacion de stm32f103xb.h tras regenerar bibliotecas. Ver docs/pruebas/01-led.md; patrón visual confirmado por el usuario después de compilar y cargar la corrección.
