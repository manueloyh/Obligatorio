# Pruebas de la aplicación FreeRTOS

Desde la raíz, `build.py` compila firmware ARM aislado sin hardware, sin CubeIDE
abierto y sin depender de objetos/makefiles de Debug. Lee includes de .cproject
y usa los fuentes presentes, kernel/heap4, HAL y startup reales:

```powershell
python tests/app/build.py
```

Encuentra GCC de CubeIDE en C:/ST o admite `--compiler ruta/al/gcc.exe`.
Siempre comprueba sintaxis de los nueve modos con Wall/Wextra/Werror y ausencia
de dependencias HAL/main.h en App. Construye7/8/9 por defecto; admite
`--modes 9` para seleccionar builds. Genera ELF/map/.su bajo
build/verificacion-integracion, sin tocar Debug ni regenerar IOC. Los .su son
marcos por función, no márgenes reales de pila bajo ejecución.

## Bancos de C real con dobles

`run.py` compila para Cortex-M3 y ejecuta con Unicorn. Simula APIs RTOS/drivers;
no demuestra planificación/preempción real ni hardware. Instalar dependencias
en el directorio local ignorado, sin cambiar Python global:

```powershell
python -m pip install --target build/test-deps -r tests/us015/requirements.txt
python tests/app/run.py --deps build/test-deps --suite control
python tests/app/run.py --deps build/test-deps --suite adquisicion
python tests/app/run.py --deps build/test-deps --suite tareas
python tests/app/run.py --deps build/test-deps --suite protocolo
python tests/app/run.py --deps build/test-deps --suite final
```

`run.py` también acepta --compiler. Exige retorno completo del banco y cero
CHECK fallidos; compila fuentes de prueba con Wall/Wextra/Werror.

| Suite | Checks19/10 | Cobertura |
| --- | ---: | --- |
| control | 114 | Bandas, válida/error, origen propio, antigüedad, reordenamiento/wrap, configuración atómica y recalculo. |
| adquisicion | 29 | Rutina común, ID y evento copiado, error, timeout, publicación fallida. |
| tareas | 101 | Modo8: creación/prioridades/pilas, calendario y esperas LED. |
| protocolo | 133 | Gramática estricta, overflow, límites/formato STATUS, ausencia y orígenes, truncamiento, encuadre200ms/wrap. |
| final | 557 | Modo9: seis tareas, Control/comandos, LED inmediato, ACK descartado, RX/rearme, errores/descarte/recuperación, colas llenas, consumidor TX de App. |

## Inicialización con FreeRTOS real

`check_init.py` usa un ELF modo8/9 con símbolos Debug. Ejecuta app_init con
kernel/heap reales, funciones de port simuladas y **sin iniciar scheduler**.
Llama al wrapper CMSIS real para defaultTask, como main antes de App, y
comprueba prioridad nativa3 y las prioridades de las tareas funcionales.
Lee layouts desde DWARF, sin suponer tamaños de enums/TCB.

```powershell
python tests/app/check_init.py --deps build/test-deps --elf build/verificacion-integracion/8/Obligatorio.elf
python tests/app/check_init.py --deps build/test-deps --elf build/verificacion-integracion/9/Obligatorio.elf
```

Resultados19/10: modo8,14checks y4992bytes de heap libres/mínimos; modo9,
20checks y992bytes. Verifica colas y elementos reales: eventos32, LED4,
TX98 y RX8bytes. No usar un ELF7. No valida la posterior autoeliminación
de defaultTask, concurrencia, mínimos tras iniciar tareas ni márgenes en placa.
Idle tiene reserva estática en el firmware. La [etapa17](../../docs/pruebas/17-integracion-uart-final.md)
detalla evidencia y prueba física pendiente.
