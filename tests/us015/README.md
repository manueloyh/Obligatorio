# Pruebas de software del sensor

Actualización19/10: sensor físico HC-SR04, driver/API us015 conservados por
decisión del usuario tras auditoría. Los nombres de estos tests no cambian.
No son pruebas eléctricas de HC-SR04 ni de desconexión física; ver
[etapa18](../../docs/pruebas/18-hc-sr04-compatibilidad.md).

Ejecutan los archivos C reales para ARM con Unicorn. run.py crea un ELF de
prueba temporal con GCC de CubeIDE; no programa ni accede a la placa. Esta
carpeta esta fuera de las sourceEntries de CubeIDE. No es parte del firmware.

- test_driver.c: FreeRTOS y ports falsos, 72 comprobaciones de API, errores,
  recuperacion, presupuestos, dato preservado, avisos viejos y wrap de tick.
- test_port.c: port US015 real con HAL/registros simulados, 62 comprobaciones
  de inicialización, rechazo ECHO alto, captura, desborde, IRQ tardía,
  recuperación y contadores persistentes.

No emulan la planificacion/preemption real, tiempo de ondas, respuesta del
sensor, ni recepcion de una PC. No sustituyen los ensayos fisicos de
docs/pruebas/02-us015.md.

Opcional, para reproducir en PowerShell desde la raiz del repo:

```
python -m venv .venv-pruebas
.\.venv-pruebas\Scripts\python -m pip install -r tests/us015/requirements.txt
.\.venv-pruebas\Scripts\python tests/us015/run.py
.\.venv-pruebas\Scripts\python tests/us015/run.py --port
```

run.py busca GCC en C:/ST. Si esta instalado en otra ubicacion, usar
--compiler "ruta/arm-none-eabi-gcc.exe". --deps admite dependencias locales
en una carpeta, sin instalar paquetes en el Python global. Estas dependencias
solo sirven a las pruebas, no a CubeIDE ni al microcontrolador.

UART RX/TX esta integrada en main y tiene pruebas separadas en tests/uart. La simplificacion del sensor y las comprobaciones vigentes se explican en docs/pruebas/15-sensor-simple.md.
