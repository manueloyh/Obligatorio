# Estado al 11/11/2026

UART aislada con 4N25 a **4800/8N1**. El usuario confirmó varias consultas
GET_STATUS correctas con firmware base; ver docs/pruebas/25-uart-optica-4800.md.
Próximo paso: guardar P/B reales y verlas en el historial web.

## Integración web y gestor

Rama codex/raspi-socket-gestor. La web consume el socket JSON v1 del gestor:
historial paginado, CSV y estado desconectado. Ver raspberry/web/README.md y
raspberry/servicio/README.md para arrancar ambos procesos. Aún faltan la prueba
en Raspberry con MariaDB real y la integración de comandos UART y configuración.
La rama web incluye un parser para el protocolo extendido; el firmware con
REQ/RSP y BOOT permanece en codex/stm32-comandos-obl2 y no se integra aquí.

## Antecedentes

# Repositorio único y web — 10/11/2026

El usuario indicó trabajar sólo en manueloyh/Obligatorio. Rama actual de
consolidación: codex/raspi-web-gestor. La web de obligatorio-2@548f31c se importó
a raspberry/web con sus pruebas y referencias; ese repositorio previo queda
como antecedente, sin nuevos cambios. Ver docs/tareas/web-obl2.md.
El protocolo del gestor se guardó en un commit separado, sin perder el trabajo.
Para ver la demo local: raspberry/web/ver_demo.bat (http://127.0.0.1:8080).
La web no accede directamente a UART ni DB. El gestor real y las extensiones
del firmware siguen pendientes; no se cargó firmware ni se operó hardware.
Verificación local en el checkout unificado: 19 tests Raspberry, 16 tests web,
9 comprobaciones JS y sintaxis correctos. CI está en .github/workflows/raspberry.yml.
Consultar git log/origin para publicación; el contenido no implica merge a main.

# Primera etapa del gestor — 09/11/2026

Rama `codex/raspi-protocolo-gestor`, desde main 9bb06b0. Primera etapa del gestor:
raspberry/servicio/protocolo.py interpreta tramas base/extendidas, construye REQ
y encuadra bytes sin abrir puertos. Ver docs/tareas/raspi-protocolo-gestor.md y
raspberry/servicio/README.md. No es un servicio ejecutable ni está integrado en main.
19 tests Python de Raspberry y sintaxis correctos; sin pruebas físicas nuevas.
Pendientes receptor UART, DB/configuración, coordinación/restauración y socket.
No se cambió firmware ni se desplegó. Trabajo conservado en la rama de consolidación.

# Estado integrado y continuidad — 04/11/2026

La base de firmware en main es 99f67c9; el flujo de equipo se publicó en 7a8dd2e.
La tarea raspi-guardar-tramas añade programa manual, SQL inicial y cinco tests
locales correctos con dobles, sin prueba real nueva en Raspberry. Reparto y contratos
para trabajo paralelo: docs/obligatorio2-equipo.md y docs/obligatorio2-contratos.md.
REQ/RSP, BOOT, socket y HTTP son especificaciones pendientes de implementar.
No hay cambios nuevos de firmware en esta actualización del flujo de equipo.
La rama documental y feature/arquitectura-freertos quedan como antecedentes.

Flujo vigente: SINCRONIZAR.md y reglas comunes en AGENTS.md. Una rama codex/ por
tarea, revisión de otro integrante y PR a main con squash merge. Contexto propio
en docs/tareas/<tarea>.md; este resumen se actualiza de forma coordinada.
Las protecciones de GitHub son una configuración recomendada, no verificada.

Obligatorio 2, según lo informado por el usuario en el chat: Raspberry con
Raspbian 12 Bookworm ARM de 32 bits, MariaDB 10.11.3 instalado, base obligatorio2,
usuario embebidos@localhost y tabla adquisiciones creada y probada manualmente.
Guarda id, recibido_en DATETIME(3) en UTC, id_stm32, origen, resultado y distancia_mm
(NULL ante error); tiene índice temporal y restricciones. Datos ficticios retirados
al cerrar la transacción sin commit, confirmado por Empty set. Este estado remoto
lo aportó el usuario; no es una inspección directa de la Raspberry por Codex.

El script Python manual ahora está en raspberry/guardar_tramas.py junto con
esquema SQL y guía. Cinco tests verifican parser e inserción con dobles. Falta
confirmar ejecución real del script en Raspberry; luego implementar UART y socket. La hora se registra al recibir la línea completa; aún no hay UART/web nuevas.
El origen W es propuesta futura, no está implementado en el firmware base.
No se guardan contraseñas ni rutas personales como configuración compartida.

La documentación siguiente conserva el cierre histórico de octubre. Sus pedidos
ya completados de publicación no son autorizaciones nuevas ni estado actual de rama.

## Cierre histórico — 19/10/2026, sólo aplicación final

Pedido de publicación: commit y push del cierre en la rama actual, incluyendo
comentarios, LaTeX, evidencia de memoria y ensayo de cola. Excluir preferencias
personales y artefactos de build. Consultar git log/remoto para el commit final.

Pedido actual completado: comentar App, cuatro drivers y sus ports para
comprender/defender el código; actualizar Markdown y crear cierre final.
Los31fuentes/headers propios tienen comentarios de contexto, esperas,
unidades, contratos, propiedad y pasos de captura/rearme/error. Sin cambios
de lógica: comparación lexical sin comentarios/espacios idéntica e imagen
binaria aislada idéntica antes/después. Build0errores/0warnings;1452checks C,
20de init y checks de capas/ports pasaron. El build conserva tamaños/heap992.
Nuevo docs/cierre-final-desarrollo.md: producto, cómo trabajamos (incluye IA),
evolución, flujo breve, recorrido de fuentes, APIs RTOS y evidencia separada.
README, arquitectura/funcionamiento/protocolo e índices enlazan el cierre.
La revisión no implicó carga ni control de hardware; su publicación fue
solicitada en el pedido de cierre posterior.

Trabajo anterior: analizar primera captura de memoria bajo carga del usuario.
R1 en docs/pruebas/23-memoria-bajo-carga.md: unos5minutos, botón repetido,
Periódica, comandos erróneos y GET_STATUS;69pulsaciones. Mínimos libres de
pila P287/B286/C214/LED204/RX277/TX176palabras, equivalentes a
1148/1144/856/816/1108/704bytes. Todas conservan más de la mitad según las fotos.
Heap init1000 y mínimo copiado1000bytes; no hay hook RTOS ni descartes/fallos
en los contadores mostrados.3errores_comando,1comando procesado,114TX correctas.
Heap actual no capturado. No se infiere cobertura de SET_THRESH/saturación/MSP.
Banco local con Debug/Obligatorio.elf pasó20checks y dio1000/1000bytes,
consistente con la captura; el build aislado anterior da992/992. No asumir
identidad del firmware cargado por esa coincidencia. Se conservan reservas.

Trabajo anterior: restaurar q_eventos de longitud4 por conservadurismo.
El usuario informó que con longitud1 no observó problemas. Ensayo cerrado,
sin inferir contadores, duración o carga no aportados en ese ensayo de cola.
Restaurado EVENTOS_CAPACIDAD=4U en app_integracion.c, conservando espera20ms,
seis tareas, prioridades, pilas y todas las otras colas. Ver etapa24.
Build final0errores/0warnings; adquisición46/tareas112/final557,715checks
correctos. Banco init20checks: longitud4, elemento32bytes, heap992bytes
libres con kernel real/ports simulados; no es memoria en placa bajo carga.
El agente no cargó firmware ni operó hardware. Para volver a ejecutar4,
el usuario debe recompilar y cargar la versión restaurada.

Trabajo previo: preparación de memoria bajo carga tras validación en placa.
El usuario confirmó medición, botón, periodicidad, comandos, recuperación
de errores del sensor y comandos inválidos. Preparado procedimiento en
docs/pruebas/23-memoria-bajo-carga.md y comando de sólo lectura en
tools/openocd/memoria.gdb. Usa fotos de las seis pilas y símbolos heap_4;
validado con ELF local sin conectar al target. La primera captura ya fue recibida (R1).
Esa preparación no cambió firmware; no hubo carga ni control del depurador por el agente.
El usuario pidió simplificar la guía: la etapa23 empieza ahora con lectura
manual en Expressions (cuatro expresiones, sin GDB obligatorio). Solicitó
probar q_eventos de longitud1 después de la captura con4; el pedido más
posterior sustituyó ese orden. Ahora el ensayo ya terminó y se vuelve a4.

Trabajo anterior: documento LaTeX de decisiones de diseño para Overleaf.
Archivo nuevo: docs/latex/decisiones-de-diseno.tex, independiente con preámbulo
y ocho secciones: tareas, prioridades, colas, semáforos, pinout, periféricos,
errores y secciones críticas. Cada decisión tiene justificación basada en código.
Compilado con pdfLaTeX: 11 páginas, sin errores ni warnings; render revisado.
Salidas de comprobación en build/latex-diseno, ignoradas por Git. Sin cambios
de firmware ni pruebas físicas nuevas; el .tex sigue local, sin commit/push.
La actualización documental anterior se publicó en la rama
docs/arquitectura-funcionamiento-protocolo, creada desde322ef32.
Los tres documentos se contrastaron con fuentes reales: responsabilidades,
tareas/colas, secuencias, campos, gramática, errores, saturación y recuperación.
Sólo cambió documentación; se revisaron enlaces, ejemplos y formato. No se
repitieron builds ni pruebas de firmware por esta edición documental.
Se retiró previamente el diagnóstico de tick tras la comprobación del usuario.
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

Evidencia anterior con cola4: la limpieza conserva tests y adapta el banco de tareas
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
protocolo-uart.md y docs/cierre-final-desarrollo.md. Evidencia física en etapa23,
ensayo cerrado en24 y resultados de software del comentado en el cierre.
Los documentos de pruebas01–21 son registros históricos con índice; no restaurar
sus modos ni tomar sus cifras como la versión actual. El contexto extenso
anterior quedó en docs/historico/contexto-antes-limpieza-19-oct.md.

El agente no operó hardware ni cargó firmware. La aplicación funcional ya
fue confirmada por el usuario en placa con el alcance indicado arriba.
La mejora del HC-SR04 es cualitativa, sin precisión/duración inventadas.
Primera captura de pilas/heap recibida y documentada; no es cobertura exhaustiva.
No reintroducir recuperaciones especulativas del sensor.

Git: C:/Dev/Obligatorio, rama actual docs/arquitectura-funcionamiento-protocolo.
Base previa publicada6a05a74, sobre322ef32: conserva limpieza, espera20ms,
retiro del tick y actualización documental. Este cierre agrega comentarios,
LaTeX y evidencia; identificar el commit publicado con git log/remoto.
Por pedido posterior del usuario,
feature/arquitectura-freertos volvió a62094f2; no mover la rama nueva al sincronizar.
La versión limpia y el LaTeX se conservan en la rama documental. Preferencias
.settings/stm32cubeide.project.prefs tienen cambios personales y se conservan
fuera del cambio. App/drivers/ports solo recibieron comentarios; Core/IOC/linker
y configuración compartida siguen sin modificar.
