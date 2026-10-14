# Obligatorio de Sistemas Embebidos

Proyecto Blue Pill STM32F103C8T6 con US-015: medición periódica y por botón, LED por rangos, FreeRTOS y UART con segunda placa.

## Estado

Base CubeIDE 1.19.0 y STM32CubeF1 V1.8.7. El equipo confirmó build sin errores ni warnings y depuración de la base con OpenOCD externo. Drivers propios, periféricos y FreeRTOS aún no implementados.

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
