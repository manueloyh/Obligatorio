# Retiro del tick de diagnóstico de Periódica

19/10/2026. El usuario informó que la comprobación del período ya estaba hecha
y pidió retirar el contador publicado. No aportó valores, duración ni una
matriz de pruebas; no se atribuyen resultados físicos adicionales.

Se quitó inicio_tick de app_evento_medicion_t y su toma en adquisición.
app_protocolo_medicion vuelve al mismo formato para ambos orígenes:

```text
MEAS,<id>,<mm>,<origen>
ERR,SENSOR,<id>,<codigo>,<origen>
```

Por ejemplo: MEAS,12,350,P o ERR,SENSOR,14,4,P, terminados en LF.
Se conserva el ID de intento, fin_tick interno y el tick de la última medida
válida para calcular antigüedad en STATUS. Se mantienen las seis tareas,
colas y prioridades, vTaskDelayUntil cada3000ticks a1000Hz, y la espera
máxima20ms para publicar eventos. Drivers, Core, IOC y hardware sin cambios.

## Verificación de software

Se ejecutaron los cinco bancos de tests/app/run.py con dependencias locales:

| Banco | Comprobaciones | Resultado |
| --- | ---: | --- |
| Control | 114 | Pasó |
| Adquisición | 46 | Pasó |
| Tareas | 112 | Pasó |
| Protocolo | 238 | Pasó |
| Integración final | 557 | Pasó |

Total1067 comprobaciones. Se ajustaron formatos esperados, prueba de
truncamiento y estructuras; se conservaron pruebas del calendario, wrap,
antigüedad, espera20ms y encuadre serial. No se repitieron bancos de drivers
porque no cambiaron. Las cifras de etapas20/21 se mantienen como historia.

python tests/app/build.py: build final sin errores ni warnings; App con
Wall/Wextra/Werror y sin HAL/main.h transitivos. ELF en
build/verificacion-final/Obligatorio.elf: text38976, data96, bss15936bytes.

python tests/app/check_init.py --deps build/test-deps --elf build/verificacion-final/Obligatorio.elf:
20 comprobaciones correctas con kernel/heap reales y ports simulados.
Seis tareas App más defaultTask transitoria. q_eventos conserva capacidad4,
elemento32bytes frente a36 anteriores; libera16bytes de almacenamiento.
Heap libre/mínimo992/992bytes antes del scheduler, frente a976/976 anteriores.

Estos bancos no prueban preempción, márgenes de pila ni memoria bajo carga.
El agente no inició scheduler en placa, no cargó firmware ni operó hardware.
