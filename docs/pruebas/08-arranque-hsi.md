# Diagnóstico provisional de arranque HSI

**Revisión posterior:** se confirmó que CubeIDE y OpenOCD local usaban
conexiones distintas. El OpenOCD local lee HSI encendido/listo; las lecturas
de esta sesión localhost no establecen una falla física del oscilador.
Consultar [10-revision-depuracion.md](10-revision-depuracion.md) antes de
interpretar este diagnóstico o añadir cambios al reloj.

El usuario mostró Error_Handler llamado desde SystemClock_Config, main.c:184
de la versión anterior al ajuste. Esa línea comprueba HAL_RCC_ClockConfig.
Sensor en STATE, cero intentos y LED apagado son coherentes con no haber
llegado a MX_Init de periféricos ni a app_init: todavía no arrancó FreeRTOS.
Una UART sin adaptador/terminal no explica este fallo temprano.

Valores leídos por el usuario en su sesión CubeIDE, CPU pausada:

| Dirección | Registro STM32F1 | Valor |
| --- | --- | --- |
| 0x40021000 | RCC_CR | 0x00020000 |
| 0x40021004 | RCC_CFGR | 0x00003F00 |
| 0x40022000 | FLASH_ACR | 0x00000000 |

HSION (bit0) y HSIRDY (bit1) aparecen ambos en cero. El estado SWS indica HSI;
los divisores APB están en DIV16, que HAL_RCC_ClockConfig establece antes de
comprobar la fuente. Flash tiene latencia cero. La HAL rechaza seleccionar HSI
si no lee HSIRDY. La implementación local de HAL_RCC_OscConfig, cuando SWS ya
indica HSI, solo ajusta calibración y no fuerza su habilitación.

Ese valor RCC_CR es anómalo para el arranque esperado: también aparece
HSERDY con HSEON en cero. Estas lecturas no identifican el modelo del silicio
ni explican quién dejó ese estado. No atribuir su origen a UART ni afirmar
que el problema físico está resuelto solo por compilar este cambio.

## Cambio

En main.c, bloques USER CODE PV/0/Init: arranque_asegurar_hsi se llama después
de HAL_Init y antes de SystemClock_Config. Habilita HSION por acceso al registro,
preserva otros bits y espera HSIRDY con máximo 100000 comprobaciones.
Es sondeo acotado de arranque, previo al scheduler; no es una espera usada por
tareas, ni un timeout en milisegundos. No depende del tick HAL que se está
preparando. Si no aparece listo, termina en Error_Handler con diagnóstico
ARRANQUE_RELOJ_HSI_NO_RESPONDE. Se conserva la validación de HAL posterior.

No cambia HSI 8 MHz, PLL apagada, baudios, NVIC, drivers ni tareas. No se
modificó la biblioteca HAL. El ajuste queda dentro de USER CODE para regeneración.

## Comprobación

15 checks ARM del helper real pasaron con registros/HSIRDY simulados; ver
tests/arranque. Incluyen el estado CR=0x20000, arranque ya listo y falta de
respuesta con salida finita. No sustituyen la prueba física.

El agente no cargó firmware, reinició ni reanudó la placa. Para probar:

1. Terminar la sesión vieja en CubeIDE; guardar/refrescar y compilar el proyecto.
2. Cargar el ELF y sus símbolos juntos, reset y F8. Las líneas cambiaron al
   agregar el helper; no reutilizar direcciones de RAM de versiones anteriores.
3. Sin depender de PuTTY: LED debe ejecutar su secuencia, intentos del sensor
   debe crecer cada 3s y el botón debe contar pulsaciones.
4. Si vuelve a detenerse, consultar arranque_reloj_diag.estado, cr_inicial,
   cr_final y comprobaciones, además del caller que muestra Debug.

Resultado esperado del helper: ARRANQUE_RELOJ_HSI_LISTO y cr_final con bits0/1
en uno (cr_final & 3 == 3). Si pasa el helper pero falla ClockConfig, registrar
nuevamente CR/CFGR/ACR: no continuar cambiando otras partes por suposición.

## Precaución sobre la evidencia de depuración

La consulta directa del agente a 127.0.0.1:6666 correspondía a OpenOCD IPv4;
la sesión GDB del usuario estaba conectada a ::1:3333 atendido por un proceso
de VS Code. Sus lecturas no coincidían. Se descartó la inferencia de firmware
distinto; los datos de diagnóstico de este documento son los que aportó el
usuario desde su propia sesión. No usar el endpoint IPv4 para operar o sacar
conclusiones sobre esa sesión sin verificar primero que corresponden.

Build Debug tras el ajuste: 0 errores, 0 warnings; text=38872, data=192,
bss=15776 bytes (incluye heap RTOS). Prueba desde tests/arranque:15checks
pasaron. No se programó la placa durante esta corrección.
