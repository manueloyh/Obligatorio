# Pruebas ARM del pulsador

Ejecutan el C real del driver y del port con Unicorn y GCC de CubeIDE.
No programan ni acceden a la placa. No forman parte del firmware.

- test_driver.c: 50 comprobaciones de contrato, rebotes, mantenido, arranque
  apretado, presupuestos de espera, avisos agrupados y wrap de tick.
- test_port.c: 15 comprobaciones de PB13, pull-up, ambos flancos, prioridad
  y atención exclusiva de EXTI13 en su vector compartido.

Usar el entorno de tests/us015 (mismas dependencias de requirements.txt):

```powershell
.\.venv-pruebas\Scripts\python tests/boton/run.py
.\.venv-pruebas\Scripts\python tests/boton/run.py --port
```

--deps permite señalar dependencias ya instaladas y --compiler la ruta de
arm-none-eabi-gcc. Se reutilizan los fakes de FreeRTOS/semáforos de tests/us015,
con declaraciones de tarea y HAL específicas del botón en fakes/.
No se simulan planificación real, prioridad efectiva del NVIC ni ondas
eléctricas. Ver docs/pruebas/05-boton.md para completar la prueba en placa.
