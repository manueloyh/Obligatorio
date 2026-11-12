# Pruebas de la aplicación final

Hay una sola aplicación de seis tareas. Los bancos se ejecutan fuera del
firmware y no se seleccionan desde un header de modos.

Estado actual: q_eventos restaurada a longitud4, espera20ms. Tras comentar
los fuentes se repitieron las cinco suites App (1067checks) y el banco init
(20checks). También pasaron385checks de drivers/ports y el banco de capas.
La referencia lexical de31fuentes/headers y el binario aislado coincidieron
antes/después de comentar. Ver [cierre](../../docs/cierre-final-desarrollo.md)
y [resultado del ensayo de cola](../../docs/pruebas/24-eventos-cola-uno.md).

## Etapa local REQ/RSP

GET_STATUS y SET_THRESH admiten REQ y responden RSP; formatos antiguos conservados.
MEASURE/W y BOOT pendientes. TX admite 128 bytes. Validacion 05/11/2026 aportada
por el usuario desde PowerShell: App 114/46/112/275/838 (1385), UART driver 146
 y port 45, banco init 20, todos correctos. Eventos 36 bytes, TX 130 bytes;
heap libre/minimo de init 848/848 bytes. Sin scheduler ni placa.
Las cifras de octubre siguientes describen la base historica.
## Build reproducible

Desde la raíz, con Python y GCC ARM de CubeIDE instalado en C:/ST:

```powershell
python tests/app/build.py
```

Acepta --compiler ruta/al/gcc.exe. Usa includes de .cproject, fuentes Core/App,
drivers, HAL, FreeRTOS/heap4 y startup. Comprueba sintaxis de App con
Wall/Wextra/Werror y ausencia de HAL/main.h transitivos; construye un solo ELF:
**build/verificacion-final/Obligatorio.elf**, con map y .su.
No depende de objetos Debug ni regenera IOC. Los .su son marcos por función,
no margen real de pila. No accede a placas.

## Bancos C sobre ARM emulado

```powershell
python -m pip install --target build/test-deps -r tests/us015/requirements.txt
python tests/app/run.py --deps build/test-deps --suite control
python tests/app/run.py --deps build/test-deps --suite adquisicion
python tests/app/run.py --deps build/test-deps --suite tareas
python tests/app/run.py --deps build/test-deps --suite protocolo
python tests/app/run.py --deps build/test-deps --suite final
```

run.py acepta --compiler. Compila C real para Cortex-M3 y ejecuta con Unicorn,
usando dobles de RTOS/drivers. Exige retorno completo y cero CHECK fallidos.

| Suite | Checks19/10 | Cobertura |
| --- | ---: | --- |
| control | 114 | Estado, bandas, errores, orígenes, antigüedad, orden/wrap y configuración. |
| adquisicion | 46 | ID, evento, error/espera20ms, fin previo a publicación y wrap. |
| tareas | 112 | Seis tareas; calendario3000ticks, botón, LED/esperas y error de LED. |
| protocolo | 238 | Comandos finales, formato P/B sin tick extra, máximos/truncamiento, encuadre63/200ms, CRLF, descarte y recuperación. |
| final | 557 | Control/RX/TX, colas llenas, errores, configuración, ACK perdido y rearme. |

Total1067checks App. No prueban preempción, tiempos eléctricos ni hardware.
El banco tareas sigue probando los cuatro bucles funcionales iniciales dentro
del arranque único de seis tareas; final cubre además RX/TX.

## Init con kernel real

```powershell
python tests/app/check_init.py --deps build/test-deps --elf build/verificacion-final/Obligatorio.elf
```

Requiere el ELF final con símbolos Debug. Ejecuta app_init con kernel/heap
reales y ports simulados, sin iniciar scheduler. Crea defaultTask por wrapper
CMSIS real y comprueba prioridad3, seis tareas App y sus prioridades, colas y
layouts leídos desde DWARF. Cola4 restaurada:20checks, heap libre/mínimo992/992bytes.
Elementos: eventos32, LED4, TX98 y RX8bytes. No ejecuta Idle ni la eliminación
de defaultTask; tampoco mide pilas o mínimos bajo carga en placa.

[Registro vigente del ensayo y sus límites](../../docs/pruebas/24-eventos-cola-uno.md).

## Etapas W y BOOT

MEASURE correlacionado y origen W implementados en esta rama. Se mantienen seis
tareas; Periodica comparte P/W y hay mailbox dedicado. Control espera hasta 20 ms.
W fue validada en PowerShell externo: control 114, adquisicion 50, tareas 167,
protocolo 279, final 904, sin fallos; init 22, heap libre/minimo 728/728 bytes.
Estos resultados son anteriores a BOOT y no representan carga en placa.

BOOT agrega casos en final y una suite boot_legacy para la restauracion antigua
desde el arranque. Incluyen espera de RX activa, reintento de disponibilidad,
TX llena, periodo de 2 s y wrap, configuracion invalida, restauracion 400/800,
GET_STATUS, ACK perdido y disponibilidad duplicada. Ejecutar adicionalmente:

```powershell
python tests/app/run.py --deps build/test-deps --suite boot_legacy
```

BOOT validado segun salida de PowerShell externo aportada por el usuario,
registrada el 09/11/2026: build y sintaxis/capas correctos; ELF text 41404,
data 96, bss 16096. Suites control 114, adquisicion 50, tareas 167, protocolo 279,
final 979, boot_legacy 979: 2568 comprobaciones sin fallos (incluye la regresion
repetida con restauracion antigua). Init 22, heap libre/minimo 728/728 bytes;
seis tareas App mas defaultTask CMSIS(3), eventos 36 bytes, estructura RTOS 72.
Kernel/heap reales y ports simulados, sin scheduler ni placa: siguen pendientes
integracion Raspberry, reinicios fisicos y memoria/pilas bajo carga.
Detalle y limites en docs/tareas/stm32-comandos-obl2.md.

Revision posterior: final y boot_legacy agregan intercalados de resultado W y
aviso de fallo (IDs iguales/antiguos), BUSY, cierre INTERNAL y duplicado durante
reintento TX. Comprueban no reprocesar mediciones ni liberar otra solicitud.
Ampliacion validada segun salida de PowerShell externo aportada por el usuario,
registrada el 09/11/2026: control 114, adquisicion 50, tareas 167, protocolo 279,
final 1071 y boot_legacy 1071; total 2752 comprobaciones sin fallos. Build y
sintaxis/capas correctos; ELF text 41436, data 96, bss 16096 bytes. Init 22,
heap libre/minimo 728/728 bytes, mismas tareas y tamanos de colas. Los 2568 checks
anteriores son previos a la correccion. Se mantienen los limites de simulacion
y pendientes fisicos indicados arriba; estas corridas no las ejecuto el agente.
