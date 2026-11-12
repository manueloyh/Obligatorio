# Firmware STM32 del obligatorio 2

Actualizado: 09/11/2026. Responsable: Compañero 1 (usuario de este chat).
Revisor: Compañero 2. Rama: codex/stm32-comandos-obl2. Base: 9bb06b0.
Estado: REQ/RSP, TX128, W y BOOT implementados localmente y validados en software.
Pendientes revision final, acuerdos con Raspberry e integracion fisica.
Commit y push de esta rama autorizados por el usuario tras validar la correccion W.
Publicacion pendiente de confirmar; sin integracion en main ni pruebas nuevas en placa.
Las secciones por etapa conservan evidencia historica; sus pendientes anteriores
no sustituyen este estado ni la lista de cierre al final.

## Objetivo y contrato

Implementar docs/obligatorio2-contratos.md: REQ/RSP correlacionados,
GET_STATUS, MEASURE y SET_THRESH; conservar comandos antiguos y tramas P/B.
W identifica adquisición solicitada por web. request_id no es id de adquisición.
Una única respuesta W, sin duplicado espontáneo. TX pasa a 128 bytes;
auditar buffers y pruebas. Entrada conserva 63 caracteres.

Persistencia en MariaDB/Raspberry, sin escritura Flash STM32. Extra elegido:
arranque automático de servicios Raspberry. Fecha UTC de recepción asignada
por Raspberry al completar la línea; no es fecha exacta de adquisición STM32.

## Decisiones de ejecución

Reutilizar tarea Periódica para P/W, sin tarea nueva. Control admite W y entrega
request_id uint32 por notificación. RX y Control no esperan al sensor.
Botón conserva su recorrido y todas las lecturas usan el mutex privado del driver.
Control es único dueño de w_activa e ID activo. Otra W recibe BUSY sin consumir
ID de adquisición. La notificación consumida no significa que W haya terminado.

Calendario absoluto de 3000 ticks. Si P ya empezó, termina antes de W.
Si P/W coinciden antes de empezar, W primero y luego una P atrasada.
Antes de ejecutar otra W se atiende esa P. Conservar como máximo una P pendiente;
omitir vencimientos adicionales y volver al próximo vencimiento futuro del
calendario original. No usar ventana de proximidad para eliminar una P por W.

## Resultado W y recuperación

Mailbox exclusivo de un resultado W, con IDs y resultado por valor.
Publicación sin espera y sin sobrescritura. Control revisa mailbox antes de
procesar un evento compartido por vuelta; espera máxima en eventos 20 ms.
No agregar notificación común de despertar de todos los productores.

Si publicación falla: conservar resultado separado de resultados P, un único
reintento tras 20 ms. Intento no bloqueante antes de una P vencida. Una lectura
en curso puede demorar el reintento. Si vuelve a fallar: diagnóstico y notificación
excepcional a Control con request_id. Conservar aviso hasta entregarlo.
Control revisa ese aviso antes del mailbox y compara IDs: un resultado/aviso
antiguo nunca libera una W nueva. Si mailbox contiene resultado de W activa,
procesarlo una sola vez y registrar el aviso simultaneo como anomalia; si contiene
otro ID, registrar y retirar el ajeno. Cerrar W activa con error interno solo si
el aviso de fallo corresponde a su ID; un resultado/aviso viejo no la libera.
P/B continúan durante recuperación; nuevas W se rechazan hasta completar cierre.

Control retira y procesa resultado una sola vez. Si TX llena, guarda respuesta
propia para único reintento a los 20 ms, atendiendo otros eventos mientras tanto.
Libera w_activa al encolar respuesta o agotar reintento, registrando descarte.
Encolado no garantiza recepción. No reintentar MEASURE automáticamente.
Si falla entrega inicial por notificación, revertir admisión y responder error;
notificación preexistente es inconsistencia, no sobrescribirla a ciegas.

## Arranque y acuerdos con consumidores pendientes

BOOT,2 al iniciar tareas/RX y cada 2 s hasta SET_THRESH válido antiguo/nuevo.
Defaults 200/600; medición y LED siguen funcionando mientras configura.
Raspberry restaura al iniciar/reconectar y al recibir BOOT, verifica ACK y STATUS.

Propuestas aprobadas por Compañero 1, pendientes de coordinación con gestor:
- RSP,id,ERR,INTERNAL por fallo interno de entrega de resultado. La lectura puede
  haber ocurrido; no inventar adquisición ni reintentar MEASURE automáticamente.
- Primer BOOT invalida pendientes anteriores e inicia restauración. Repetidos
  durante restauración no la cancelan ni duplican. BOOT,2 no distingue un segundo
  reinicio real en ese lapso: recuperar por timeout, reenvío acotado y verificación.
No se modificó el contrato compartido ni se contactó a otros integrantes.

## Validación y secuencia

Usuario elige evaluar memoria experimentalmente, sin cálculo teórico previo.
Comparar banco init real y después heap/pilas en placa; no reducir reservas ni
ampliar heap sin evidencia. Emulación no valida tiempos físicos/preempción.

1. Verificar herramientas y ejecutar build/suites base antes de firmware.
2. Protocolo correlacionado y buffers TX con tests de límites/regresión.
3. Ejecución P/W, mailbox, BUSY y recuperación con pruebas de intercalados.
4. BOOT/restauración y pruebas de fallos/reinicios simulados.
5. Build, banco init y regresión; ajustar según evidencia de memoria.
6. Integración física autorizada: P/B/W, colas, reinicios, corte conjunto, UTC.
7. Documentar resultados y preparar revisión. Commit/push/hardware requieren
   autorización correspondiente; no realizados en esta preparación.

Archivos previstos: Proyecto/App/Inc y Src (eventos, control, adquisición,
protocolo e integración); límite TX en driver UART y buffers derivados;
tests/app y pruebas UART pertinentes; contexto y documentación del protocolo.
No se prevén cambios de pines, IOC ni regeneración CubeMX.

## Estado de esta sesión

Usuario ejecutó pull en Git Bash y reportó Already up to date. main y rama de
trabajo en 9bb06b0. Fetch desde terminal del agente falla autenticación.

## Línea base verificada el 05/11/2026

CubeIDE 1.19.0 instalado en C:/ST; Python 3.13.17 funciona por ruta completa.
Dependencias unicorn 2.1.4 y pyelftools 0.33 instaladas en build/test-deps.
El compilador falla al iniciarse dentro del entorno del agente con WinError 623,
pero funciona desde PowerShell externo del usuario. No es un fallo del firmware.

Evidencia: salida de PowerShell aportada por el usuario en este chat, sobre la
base sin cambios de firmware. Build correcto, sintaxis Wall/Wextra/Werror y
comprobación App sin HAL/main.h transitivos correctas.
Tamaños ELF: text 38976, data 96, bss 15936 bytes.
Suites: control 114, adquisición 46, tareas 112, protocolo 238, final 557.
Total 1067 comprobaciones; primera línea fallida 0 en todas las suites.
Banco init: 20 comprobaciones; seis tareas App más defaultTask CMSIS(3).
Cola eventos: elemento 32 bytes; estructura RTOS 72 bytes.
Heap libre/mínimo: 992/992 bytes, kernel real y ports simulados, sin scheduler.
Estos valores no acreditan margen de pila ni heap bajo carga en placa.
Cinco tests Python de Raspberry también pasaron ejecutados por el agente.

Próximo paso: protocolo correlacionado y TX de 128 bytes con pruebas, conservando
protocolo antiguo. Después W y sincronización, según secuencia acordada.
No se modificó firmware, no hubo commit/push ni operación de hardware.


## Etapa REQ/RSP y TX validada en software

GET_STATUS y SET_THRESH admiten REQ con ID uint32 no nulo y respuestas RSP.
Errores COMMAND con ID recuperable, EVENT_QUEUE y THRESH correlacionados.
Comandos antiguos y telemetria P/B conservan sus formatos. MEASURE/W y BOOT
siguen pendientes: REQ,id,MEASURE devuelve RSP,id,ERR,COMMAND en esta etapa.
TX_MAX 128 incluido LF; request_id 0 identifica legado/evento espontaneo.
Prefijo RSP insertado en el mismo buffer, sin otra trama completa en pila.

Validacion del 05/11/2026: salida de PowerShell externo aportada por el usuario.
Build y controles de sintaxis/capas correctos. ELF text 39540, data 96, bss 15936.
App: control 114, adquisicion 46, tareas 112, protocolo 275, final 838;
total 1385 comprobaciones, sin fallos. UART driver 146 y port 45, completos
sin fallos (191). Banco init 20 comprobaciones correctas; seis tareas App mas
defaultTask CMSIS(3). Eventos 36 bytes, estructura RTOS 72, elemento TX 130.
Heap libre/minimo 848/848 bytes: 144 menos que la base de 992/992.
Kernel real y ports simulados; sin scheduler ni placa. No es margen bajo carga.
El agente sigue sin poder iniciar GCC por WinError 623; no atribuirle estas
corridas externas. git diff --check correcto. Sin commit, push ni carga de placa.

Siguiente etapa: adquisicion W compartiendo tarea Periodica y calendario,
mailbox y recuperacion conforme a decisiones anteriores. Medir memoria otra vez.

## Etapa W: implementacion y validacion previa a BOOT

MEASURE ahora se admite solo como REQ,id,MEASURE. Periodica comparte P/W mediante
notificacion con ID. Mailbox de un resultado y notificacion excepcional a Control;
Control mantiene W activa, responde BUSY y gestiona unico reintento TX a 20 ms.
Publicacion del resultado sin espera, unico reintento y aviso persistente si falla.
P conserva calendario y una sola oportunidad atrasada; Boton conserva su camino.
No se agregaron tareas, ni BOOT/restauracion, ni operaciones de placa.
ERR,INTERNAL sigue pendiente de coordinacion con responsable Raspberry.

Pruebas ampliadas: parser MEASURE y origen W; lectura W sin publicar a eventos;
coincidencia W/P y calendario; fallo doble del mailbox y reintento del aviso;
Control BUSY, respuesta unica W, reintento TX y estado; init verifica mailbox.
Resultados aportados por el usuario en PowerShell externo, registrados el
09/11/2026: build y controles de sintaxis/capas correctos. ELF text 41196,
data 96, bss 16088 bytes. App: control 114, adquisicion 50, tareas 167,
protocolo 279, final 904: 1514 comprobaciones sin fallos.
Init: 22 comprobaciones, seis tareas App mas defaultTask CMSIS(3).
Eventos 36 bytes, estructura RTOS 72; heap libre/minimo 728/728 bytes.
Kernel real, ports simulados, sin scheduler ni placa. Son resultados de W
antes de BOOT; no validan los cambios siguientes ni el margen bajo carga.

## BOOT y restauracion: implementacion local del 09/11/2026

Rama codex/stm32-comandos-obl2. HEAD, main y origin/main locales coinciden
en 9bb06b03306c8e356d1baa97bc0bf43d321ff441, fechado 04/11/2026 15:28 -03.
No se pudo verificar el remoto por autenticacion desde la terminal del agente.
Se preservaron los cambios preparados en el indice; esta etapa queda sin stage,
sin commit, sin push y sin operaciones de hardware.

RX publica APP_EVENTO_RX_LISTA tras habilitar la recepcion. Si la cola esta llena,
reintenta sin espera en la siguiente vuelta mientras sigue consumiendo bytes.
Control envia BOOT,2 al recibir esa disponibilidad y cada 2000 ms mientras no
se haya aplicado un SET_THRESH valido, antiguo o correlacionado. Control sigue
atendiendo eventos y W con su espera maxima de 20 ms; no se agregan tareas.
Un error TX se cuenta y espera el siguiente periodo; no acumula anuncios.

SET_THRESH valido aplica los umbrales en RAM y detiene BOOT antes de intentar
el ACK. Un comando invalido mantiene los anuncios. GET_STATUS permite verificar
lo aplicado si se perdio el ACK, y repetir SET_THRESH es seguro. Antes de
restaurar se mantienen los valores 200/600 y el funcionamiento P/B/W.
La persistencia y el envio de restauracion pertenecen a Raspberry; no hay Flash
ni reloj UTC en STM32. Esta etapa no implementa el consumidor Raspberry.

Pruebas final y boot_legacy cubren ambos formatos de restauracion, valores
400/800 verificados con GET_STATUS, disponibilidad RX con cola llena, primer
BOOT con TX llena, periodicidad y wrap de tick, umbrales invalidos, ACK perdido
y aviso RX duplicado. boot_legacy ejecuta la misma regresion desde arranque con
el primer SET_THRESH valido sin REQ.

Validacion de BOOT registrada el 09/11/2026, segun salida de PowerShell externo
aportada por el usuario (no ejecutada por el agente): build correcto con
Wall/Wextra/Werror y comprobacion App sin HAL/main.h transitivos.
ELF: text 41404, data 96, bss 16096 bytes; 208 bytes mas de text y 8 de bss
respecto de W. Suites: control 114, adquisicion 50, tareas 167, protocolo 279,
final 979 y boot_legacy 979; total 2568 comprobaciones, primera linea fallida 0
en todas. boot_legacy repite la regresion con restauracion antigua; el total
no implica 2568 escenarios independientes.
Init: 22 comprobaciones, seis tareas App mas defaultTask CMSIS(3); elemento
eventos 36 bytes, estructura RTOS 72; heap libre/minimo 728/728 bytes, igual a W.
Kernel y heap reales, ports simulados, sin scheduler ni placa. No valida pilas,
preempcion, tiempos fisicos ni margen de memoria bajo carga. GCC dentro del
agente sigue limitado por WinError 623; estas corridas son externas.
Quedan integracion con Raspberry, coordinacion de ERR,INTERNAL y ensayos fisicos
autorizados de reinicios, restauracion, colas, heap/pilas y fecha UTC de recepcion.

## Fundamentos de las decisiones acordadas

- Ejecutar W en Periodica evita una septima tarea y su pila. Una notificacion
  transporta request_id y despierta al ejecutor; un semaforo solo no transportaria
  la identidad. Control conserva la admision hasta cerrar la respuesta, no solo
  hasta que el ejecutor consuma la notificacion o termine el sensor.
- Separar el resultado W de la cola general impide perderlo por saturacion de
  eventos P/B. Mailbox de capacidad uno, sin overwrite: existe una sola W activa,
  y sobrescribir ocultaria una inconsistencia de coordinacion.
- Control consulta el mailbox en cada vuelta y espera hasta 20 ms en eventos.
  Se considero despertar Control inmediatamente, pero se eligio la espera acotada
  por simplicidad para este proyecto. No es garantia de latencia fisica total.
- El reintento de entrega del resultado se atiende primero cuando vence, sin
  bloquear P esperando espacio. Tras un fallo doble se conserva un aviso de fallo
  hasta entregarlo: recuperacion automatica, sin exigir reset manual ni admitir
  nuevas W antes del cierre. No se vuelve a medir para reintentar la entrega.
- TX llena es fallo de transporte compartido, no de sensor. Para W se conserva
  texto en Control para un unico reintento; no se devuelve al mailbox ni se procesa
  otra vez la medicion. Agotar TX puede dejar al gestor con timeout aun si se midio.
- Se descarto perder siempre la P solapada y tambien usar una ventana de cercania
  W/P. Se acordo una P atrasada, sin rafagas de todas las vencidas, conservando el
  calendario absoluto y atendiendola antes de otra W para evitar postergacion.
- Memoria se evalua experimentalmente. No se aprobo reducir pilas ni ampliar heap
  por estimaciones. El init permite comparar etapas, pero no mide carga real.
- Persistencia y arranque automatico quedan en Raspberry; STM32 aplica en RAM.
  Esto evita escrituras Flash y mantiene una sola fuente durable de configuracion.
  Fecha/hora UTC corresponde a recepcion en Raspberry; STM32 no agrega RTC.

## Pendientes de cierre del Compañero 1, en orden

1. Completado: regresion posterior a la correccion de cierre W, con salida de
   PowerShell externo aportada por el usuario y registrada abajo.
2. Acordar con responsable Raspberry ERR,INTERNAL y tratamiento de BOOT repetido,
   segundo reinicio durante restauracion, respuestas tardias y ACK perdido.
   Actualizar el contrato compartido de forma coordinada, no unilateralmente.
3. Preparar revision de la rama y publicacion cuando el usuario lo autorice.
   Mientras no haya push, el compañero no puede obtener este firmware desde GitHub.
   Conservar cambios preparados y no preparados; no incluir build ni preferencias.
4. Con autorizacion explicita, cargar firmware y verificar P/B/W, BUSY, comandos
   antiguos/nuevos, restauracion real y funcionamiento previo con defaults.
   Probar reinicio STM32, reinicio Raspberry y corte conjunto; ACK perdido,
   respuestas tardias y saturacion mediante banco controlado cuando corresponda.
5. Medir heap minimo y margen de cada pila bajo carga P/B/W/UART. Registrar version,
   duracion, condiciones, contadores y valores reales. Los 728 bytes de init no
   permiten declarar suficiente el margen durante ejecucion.
6. Cerrar evidencia y documentacion de entrega: arquitectura y secuencia W,
   protocolo con ejemplos, restauracion, limites y matriz de pruebas. Enlazar este
   registro y actualizar documentos generales al integrar la rama. No atribuir
   pruebas de software a hardware ni declarar implementado el servicio Raspberry.

Del lado Raspberry quedan gestor UART/socket, persistencia/restauracion, historial
con UTC y servicios de arranque automatico segun contrato; no son desarrollo de
firmware del Compañero 1. Su integracion y pruebas si requieren coordinacion conjunta.

## Revision del cierre W posterior a la corrida BOOT

Se revisaron admision/notificacion, calendario P/W, mailbox, cierre de Control,
correlacion/formato y arranque BOOT contra las decisiones y pruebas existentes.
Correccion: si Control recibe resultado activo y aviso simultaneo, conserva la
medicion y suma fallos_control; si recibe resultado ajeno junto con aviso activo,
cuenta el descarte y responde INTERNAL para la solicitud activa. Un aviso viejo
no cierra otra W. No cambia el protocolo, recursos RTOS ni politica de reintento.

test_final.c agrega una secuencia de seis solicitudes admitidas: resultado con
aviso del mismo ID; resultado/aviso antiguos mientras otra W sigue activa (BUSY);
resultado ajeno con aviso activo (INTERNAL); resultado activo con aviso antiguo;
fallo activo sin resultado; duplicado durante respuesta pendiente por TX llena.
Comprueba tramas exactas, nueva admision tras cierre, reintento TX con el mismo
texto, solo tres resultados procesados y seis anomalias contadas. La secuencia
se ejecuta tambien en boot_legacy, que incluye el mismo banco.

git diff --check correcto. Build intentado desde el agente: GCC no inicia por
WinError 623, antes de compilar. Posteriormente el usuario ejecuto build, las seis
suites e init en PowerShell externo y aporto su salida; registro del 09/11/2026:

- Build correcto con Wall/Wextra/Werror y App sin HAL/main.h transitivos.
- ELF: text 41436, data 96, bss 16096 bytes (32 bytes mas de text que BOOT;
  data y bss sin cambios).
- control 114, adquisicion 50, tareas 167, protocolo 279, final 1071 y
  boot_legacy 1071: 2752 comprobaciones, primera linea fallida 0 en todas.
  Incluye la regresion repetida con restauracion antigua, no 2752 escenarios
  independientes. Sustituye el pendiente de ejecutar los nuevos intercalados W.
- Init 22 comprobaciones, seis tareas App mas defaultTask CMSIS(3); elemento
  eventos 36 bytes, estructura RTOS 72; heap libre/minimo 728/728 bytes.

Las 2568 comprobaciones y ELF 41404/96/16096 se conservan como evidencia anterior.
Esta corrida usa kernel/heap reales y ports simulados, sin scheduler ni placa;
no valida preempcion, tiempos fisicos o pilas bajo carga. Pendientes acuerdos con
Raspberry, integracion fisica y memoria en ejecucion. Sin commit/push ni hardware.

## Preparacion de publicacion de la rama

Tras la validacion anterior el usuario autorizo commit y push exclusivamente a
codex/stm32-comandos-obl2. Se incluyen firmware, pruebas y este registro; se
excluyen builds y preferencias. No se autoriza merge a main ni carga de placa.
Consulta remota desde el agente bloqueada: Git Credential Manager no logra
iniciar su shell MSYS (NtCreateDirectoryObject, acceso denegado). La publicacion
debe confirmarse por una salida exitosa de push; la autorizacion no es evidencia
de que la rama ya exista en GitHub. Los registros sin commit/push anteriores
describen el estado de cada corrida, previo a esta autorizacion.
