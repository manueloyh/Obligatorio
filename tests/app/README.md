# Pruebas de la aplicación final

Hay una sola aplicación de seis tareas. Los bancos se ejecutan fuera del
firmware y no se seleccionan desde un header de modos.

Estado actual: q_eventos restaurada a longitud4, espera20ms. Tras comentar
los fuentes se repitieron las cinco suites App (1067checks) y el banco init
(20checks). También pasaron385checks de drivers/ports y el banco de capas.
La referencia lexical de31fuentes/headers y el binario aislado coincidieron
antes/después de comentar. Ver [cierre](../../docs/cierre-final-desarrollo.md)
y [resultado del ensayo de cola](../../docs/pruebas/24-eventos-cola-uno.md).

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
