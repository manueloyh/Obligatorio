# Pruebas de integración local

`run.py` compila C real para Cortex-M3 y lo ejecuta con Unicorn. Simula APIs
RTOS y drivers para probar Control, la rutina común y los bucles de tareas;
no demuestra planificación real ni hardware.

Requiere el compilador ARM de CubeIDE y dependencias de
`tests/us015/requirements.txt`. Se pueden instalar sin tocar Python global:

```powershell
python -m pip install --target build/test-deps -r tests/us015/requirements.txt
python tests/app/run.py --deps build/test-deps --suite control
python tests/app/run.py --deps build/test-deps --suite adquisicion
python tests/app/run.py --deps build/test-deps --suite tareas
```

Si no se encuentra CubeIDE en `C:/ST`, agregar `--compiler` con la ruta de
`arm-none-eabi-gcc.exe`. Se exige retorno completo del banco y ningún CHECK
fallido; todos los fuentes de cada prueba compilan con Wall/Wextra/Werror.

`check_init.py` usa un **ELF modo8 compilado con símbolos Debug** y ejecuta
`app_init` con kernel/heap reales. Sustituye cuatro funciones de hardware y
no inicia scheduler. Reproduce además la tarea default de128palabras que main
crea antes de App. Lee tamaños/offsets desde DWARF, sin suponer layout del TCB.

```powershell
python tests/app/check_init.py --deps build/test-deps --elf build/verificacion-integracion/8/Obligatorio.elf
```

También se puede indicar `Debug/Obligatorio.elf` tras compilar modo8 en CubeIDE.
No usar un ELF modo7. El resultado de heap es del banco y del ELF indicado,
no un margen medido en placa. Ver `docs/pruebas/16-integracion-local.md`.
