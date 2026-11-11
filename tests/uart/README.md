# Pruebas del driver y port UART

Desde la raíz, con GCC ARM de CubeIDE y dependencias Unicorn/pyelftools:

```powershell
python tests/uart/run.py --deps build/test-deps --suite driver
python tests/uart/run.py --deps build/test-deps --suite port
```

Opciones --compiler ruta/al/gcc.exe y --deps carpeta/de/dependencias.
Compila C real con Wall/Wextra/Werror y ejecuta en Unicorn Cortex-M3.

- driver:141checks. API de una trama uart_procesar_tx sin tareas internas,
  segundo consumidor rechazado, colas/copias, IT/timeout/limpieza, avisos
  tardíos, RX con secuencia, errores/rearme, presupuesto y wrap.
- port:45checks. HAL/registros simulados, USART2/4800/8N1, IRQ5, rearme,
  callbacks, RX preservada al cancelar TX y pending compartido conservado.

El banco de comandos temporales fue retirado con esos comandos. El protocolo
actual GET_STATUS/SET_THRESH y el encuadre serial_linea se verifican en
[tests/app](../app/README.md), suites protocolo y final.
No se modelan electricidad, preempción o tiempos UART reales ni se programa
hardware. Ver [estado actual](../../docs/funcionamiento-actual.md).
