# Estado vigente — 19/10/2026, sólo aplicación final

Pedido de cierre: commit y push de los cambios pendientes. Se retiró el
diagnóstico de tick tras la comprobación del usuario.
Se conserva la limpieza: app_init llama siempre app_integracion_init. Se retiraron selector
app_pruebas_config.h, nueve modos, cuatro módulos app_prueba_*, comandos
temporales y sketch de sensor directo del ESP. El puente UART se conserva.

App tiene siete fuentes: app.c, app_integracion.c, app_adquisicion.c,
app_control.c, app_protocolo.c, app_uart_tx.c y serial_linea.c. Este último
sustituye serial_prueba y sólo conserva encuadre final63caracteres/200ms.
GET_STATUS/SET_THRESH son los únicos comandos. No hay elección de modo.

Se mantienen seis tareas/prioridades/pilas, eventos4x32bytes con espera máxima
20ms, LED1 overwrite y TX con espera0. MEAS y ERR,SENSOR terminan con el origen
P/B, sin tick inicial. Periódica sigue cada3s; fin_tick y antigüedad se conservan.
HC-SR04 usa driver/API us015 sin modificarlo.

La limpieza conserva tests automatizados actuales y adapta el banco de tareas
al arranque de seis tareas. Se retiró sólo el banco del protocolo temporal.
Tras retirar el tick: App114/46/112/238/557checks, total1067;
todos pasaron. Build final aislado GCC Debug sin errores/warnings ni HAL/main.h
transitivos en App; cifras de build en docs/pruebas/22-retiro-ticks-periodica.md. Banco init final20checks con
kernel real/ports simulados: seis tareas App más defaultTask transitoria;
heap libre/mínimo992/992bytes. Sin scheduler ni prueba física por el agente.

Build: python tests/app/build.py. ELF:
build/verificacion-final/Obligatorio.elf. Banco:
python tests/app/check_init.py --deps build/test-deps --elf build/verificacion-final/Obligatorio.elf
Ver tests/app/README.md. En CubeIDE: guardar, F5, Clean Project y Build Project
para quitar referencias generadas a fuentes retirados. No regenerar IOC.

Leer README.md, docs/arquitectura-actual.md, funcionamiento-actual.md y
protocolo-uart.md. Registro actual: docs/pruebas/22-retiro-ticks-periodica.md.
Los documentos de pruebas01–21 son registros históricos con índice; no restaurar
sus modos ni tomar sus cifras como la versión actual. El contexto extenso
anterior quedó en docs/historico/contexto-antes-limpieza-19-oct.md.

No se operó hardware ni se cargó firmware. La mejora del HC-SR04 es observación
cualitativa del usuario, sin matriz/precisión/duración inventadas. Pendientes:
comprobar aplicación completa en placa, pilas/heap bajo carga y tiempos reales.
No reintroducir recuperaciones especulativas del sensor.

Git: C:/Dev/Obligatorio, feature/arquitectura-freertos. Este cierre reúne la
espera20ms, limpieza y retiro del tick sobre62094f2. Consultar git log y la
rama remota para verificar el identificador publicado. Preferencias
.settings/stm32cubeide.project.prefs tienen cambios personales y se conservan
fuera del cambio. Drivers/Core/IOC/linker/configuración compartida sin modificar.
