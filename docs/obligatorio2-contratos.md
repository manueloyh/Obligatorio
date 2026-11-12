# Contratos del obligatorio 2 versión 1

04/11/2026. Especificación para implementación paralela; no declara funcionalidades
ya implementadas. Base actual: docs/protocolo-uart.md. Reparto: obligatorio2-equipo.md.
Cambiar un campo exige coordinar firmware, servicio y web antes de integrar.

## Estado actual y objetivo

Ya existen MEAS y ERR,SENSOR P/B, GET_STATUS y SET_THRESH sin correlación.
El script guardar_tramas.py sólo prueba ingreso manual y guardado de P/B.
MariaDB y la tabla inicial fueron probadas por el usuario en Raspberry.
Esa era la base al acordar el contrato. El avance de REQ/RSP, origen W, BOOT,
socket, HTTP y persistencia queda en [la integración web](tareas/integrar-medicion-web.md).
No alimentar el parser manual con estas extensiones esperando que las admita.

## Propiedad y ejecución

Un proceso gestor posee UART, estado observado, restauración y acceso a MariaDB.
Un lector UART sigue consumiendo líneas mientras otras operaciones esperan base o
respuesta; usar colas acotadas y un trabajador de base. La web se comunica con el
gestor por socket Unix. Cada consumidor usa su conexión de base, sin compartir
conexiones PyMySQL entre hilos. Planificar cola de adquisiciones de 256 entradas;
al llenarse, contar pérdidas y mostrar almacenamiento degradado, sin bloquear RX.
No prometer historial completo durante fallos: esta etapa no tiene spool durable.

El servidor HTTP tiene varios clientes; el gestor serializa comandos UART: una
operación pendiente y hasta 8 esperando. Una saturación produce BUSY explícito.
Las consultas históricas se ejecutan sin detener RX. La web sólo muestra lo que el
gestor informa; no deduce conectividad de la existencia de una fila antigua.

## UART extendida

Usar 4800/8N1 en el enlace aislado actual, con ASCII y LF.
Antes de integrar el firmware extendido, ajustar su velocidad y verificar que
el plazo TX cubra las tramas largas (128 bytes pueden tomar unos 267 ms). Mantener tramas espontáneas actuales P/B y comandos
antiguos para diagnóstico. La Raspberry integrada usará sólo las órdenes nuevas:

```text
REQ,101,GET_STATUS
REQ,102,MEASURE
REQ,103,SET_THRESH,400,800
```

request_id es uint32 decimal no nulo asignado por el gestor, distinto de id_stm32.
No reutilizarlo durante la vida del proceso; cambiar proceso invalida pendientes.
Responder con el mismo identificador:

```text
RSP,101,STATUS,1,12,350,P,1800,13,4,B,200,600,250
RSP,102,MEAS,14,360,W
RSP,103,ACK,SET_THRESH,400,800
RSP,104,ERR,THRESH
RSP,105,ERR,SENSOR,15,4,W
```

STATUS conserva exactamente los 11 campos de la base, extendiendo orígenes a P/B/W.
MEASURE dispara una adquisición nueva compartiendo mutex y asignación de ID; no
reinicia el calendario P. La adquisición remota produce UNA trama RSP con MEAS o
ERR,SENSOR, sin una segunda copia espontánea W. El gestor guarda ese resultado una
sola vez. STATUS y ACK nunca crean adquisiciones en el historial.

El ACK confirma aplicación en Control, no persistencia. SET_THRESH conserva
20 <= U1 < U2 <= 4000. Medir no debe bloquear Control esperando el sensor: coordinar
un trabajador o notificación de adquisición y conservar las prioridades justificadas.
Definir el tratamiento de una solicitud W mientras otra está activa: responder
RSP,id,ERR,BUSY sin tomar otro ID de adquisición. No hay cancelación remota.

Para órdenes reconocibles con request_id válido, errores de comando/cola usan
RSP,id,ERR,COMMAND o EVENT_QUEUE. Errores de encuadre sin ID recuperable conservan
ERR,CHAR/LINE_LONG/INCOMPLETE/RX_LOSS y no completan una solicitud pendiente.
La respuesta tardía se identifica por ID, nunca se asigna a la orden siguiente.
No reintentar MEASURE automáticamente: podría repetir una adquisición ya ejecutada.
Repetir SET_THRESH con iguales valores es idempotente, pero usar un ID nuevo.

Mantener entrada máxima 63 caracteres. Elevar capacidad de trama TX a 128 bytes
incluyendo LF para respuestas extendidas; revisar todos los buffers derivados,
formatos, cola, RAM y pruebas de longitud. No cambiar sólo una constante sin auditar.
Timeout por comando en gestor: 2 segundos desde envío; espera de cola hasta 3 s.
Una respuesta fuera de plazo no resuelve otra operación. Una medida tardía válida
se puede guardar una vez y actualizar estado; no se afirma éxito HTTP retroactivo.

## Reinicios y configuración persistente

Elegimos persistencia en MariaDB con restauración desde Raspberry. STM32 emite
BOOT,2 al iniciar tareas/RX y lo repite cada 2 s hasta aplicar SET_THRESH válido
(nuevo o antiguo). Ese comando detiene el anuncio en ese arranque. Default 200/600;
mediciones y LED pueden funcionar con default mientras configura. La web debe
mostrar configuración pendiente durante ese lapso.

El gestor consulta configuración durable al iniciar y también al recibir BOOT;
serializa SET_THRESH, espera ACK y comprueba con GET_STATUS. BOOT cancela pendientes
con DEVICE_RESTARTED e invalida estado previo. Al reiniciar sólo la Raspberry,
también restaura los valores durables, aunque no reciba BOOT.
Un BOOT recibido mientras ya se restaura no dispara restauraciones duplicadas.
La telemetría válida puede indicar presencia sin demostrar configuración aplicada.

La [migración 002](../raspberry/sql/002_configuracion.sql) crea la tabla
configuracion con fila id=1, u1_mm/u2_mm con la misma restricción y valores
iniciales 200/600, y actualizado_en DATETIME(3) UTC.

PUT de umbrales guarda primero configuración deseada mediante commit, después la
envía y verifica. Mantener separado deseado (durable) y aplicado (observado en RAM).
Si falla envío o confirmación, responder CONFIG_PENDING con persisted=true; indicar
que se restaurará al reconectar, no afirmar que el cambio fracasó sin efectos.
Si falla el commit, no enviar a STM32. Serializar cambios de configuración completos.
No permitir GET_STATUS o MEASURE del cliente hasta terminar restauración inicial;
responder CONFIG_PENDING. GET de configuración y consulta histórica siguen posibles.

## Almacenamiento y tiempo

Tabla adquisiciones definida por raspberry/sql/001_adquisiciones.sql. ID propio
BIGINT autoincremental; id_stm32 uint32 no único; resultado 0 con mm 20..4000 y
error 1..8 con NULL; origen P/B/W. Tomar recibido_en al completar línea, antes de
validación/inserción, en UTC. DATETIME(3) no contiene zona: UTC es convención común.
No inferir adquisición exacta ni reinicio por retroceso del ID: pueden llegar IDs
fuera de orden y hay wrap. RSP se correlaciona por request_id, no por id_stm32.

Historial desde/hasta usa extremos inclusivos con precisión de segundos. Para
incluir todo el segundo hasta, consultar recibido_en >= desde y < hasta + 1 s.
Mostrar UTC explícito en API; la pantalla convierte entradas/salidas a Uruguay.
Parámetros SQL siempre ligados; no concatenar entradas del navegador.

## Socket local gestor-web

Ruta /run/obligatorio2/gestor.sock. Un objeto JSON UTF-8 por línea, solicitud y
respuesta en una conexión por operación; máximo 64 KiB por mensaje. Sólo local,
permisos 0660 y grupo compartido para usuarios de ambos servicios. No abrir TCP
público para esta interfaz. Crear directorio mediante RuntimeDirectory en systemd.
Servidor valida versión, operación, tipos y límites; solicitudes inválidas no
llegan a UART. request_id local es texto de hasta 64 caracteres; no es ID UART.

```json
{"v":1,"request_id":"web-1","op":"measure","args":{}}
{"v":1,"request_id":"web-1","ok":true,"data":{"adquisicion":{"id":"25","recibido_en":"2026-11-04T18:00:00.123Z","id_stm32":14,"origen":"W","resultado":0,"distancia_mm":360},"persisted":true}}
{"v":1,"request_id":"web-2","ok":false,"error":{"code":"SERIAL_OFFLINE","message":"Sin respuesta de STM32"}}
```

id de base se publica como cadena para evitar pérdida de precisión en JavaScript.
Una adquisición fallida por sensor es respuesta ok=true con resultado no cero y
mm=null; no es una falla del transporte HTTP/socket. Si hay resultado pero falla
base, measure devuelve adquisición con id=null y persisted=false, sin inventar ID.

| op | args | data |
| --- | --- | --- |
| status | {} | conectado, observado_en, almacenamiento_ok, ultima_valida, ultimo_intento, semiperiodo_ms, configuracion |
| measure | {} | adquisicion con campos del ejemplo, persisted |
| get_config | {} | deseada:{u1_mm,u2_mm}, aplicada:{u1_mm,u2_mm} o null, sincronizada |
| set_config | {u1_mm:400,u2_mm:800} | mismo objeto de get_config, persisted:true |
| history | {desde:UTC,hasta:UTC,limit:100,offset:0,orden?:asc/desc} | items:[adquisicion], hay_mas:boolean |

status ejecuta GET_STATUS correlacionado; no dispara medición. observado_en es UTC
al recibir STATUS o null si desconectado. ultima_valida es null o {id_stm32,
distancia_mm,origen,edad_ms}; ultimo_intento es null o {id_stm32,resultado,origen}.
configuracion tiene la forma de get_config. estado sensor y conectividad se muestran
por separado; semiperiodo_ms no representa nivel instantáneo del pin ni estado del
pulsador. No inventar estados de hardware que el protocolo no informa.
Si no responde, status puede devolver conectado=false con las observaciones previas
marcadas como antiguas; otras operaciones UART devuelven SERIAL_OFFLINE/TIMEOUT.
Cerrar descriptor serial ante fallo y reintentar apertura cada 2 s; no ejecutar
órdenes nuevas antes de restauración. El puerto abierto solo no demuestra conexión.

history valida timestamps RFC3339 UTC con Z y segundos, desde <= hasta; limit
1..500, offset >=0. `orden` admite `asc` (por defecto) o `desc` y se aplica a
recibido_en e id antes de paginar. El historial web solicita `desc`. Se consulta
LIMIT+1 para hay_mas. Los IDs pueden tener huecos. Ventana nueva ante nuevas consultas: paginación
no promete snapshot entre solicitudes. Exportación usa paginación por clave temporal
+ID, lotes de 500 y tope de ID fijado al inicio para excluir inserciones posteriores.
El responsable servicio provee operación export_history separada: mismos extremos,
respuesta inicial JSON {ok:true,data:{format:"csv",snapshot_max_id:"..."}} y luego
CSV UTF-8 hasta EOF, sin límite de mensaje JSON sobre los datos transmitidos.
CSV columnas id,recibido_en,id_stm32,origen,resultado,distancia_mm; NULL vacío.
Tras cabecera de éxito, cualquier fallo corta exportación y registra error, sin
mezclar JSON dentro del CSV. Cliente elimina descarga parcial o indica interrupción.

Errores: INVALID_ARGUMENT, BUSY, SERIAL_OFFLINE, TIMEOUT, DEVICE_RESTARTED,
DB_UNAVAILABLE, CONFIG_PENDING, INTERNAL. set_config con error puede incluir
persisted:true en error; web debe mostrar que la configuración deseada quedó guardada.
message es para personas, code para lógica. No devolver credenciales ni SQL interno.
Web espera hasta 8 s por operación normal; no reenvía automáticamente POST o PUT.
Exportación usa streaming y tiempo de inactividad de 30 s, sin cargar todo en RAM.

## HTTP servidor-navegador

JSON UTF-8 bajo /api/v1; mismo sobre ok/data o ok/error, sin v ni request_id local.
El servidor genera un ID local por solicitud. Mantener nombres JSON del socket.

| Método y ruta | Traducción |
| --- | --- |
| GET /api/v1/status | status |
| POST /api/v1/measure con {} | measure |
| GET /api/v1/config | get_config |
| PUT /api/v1/config con {u1_mm,u2_mm} | set_config |
| GET /api/v1/history?desde=...&hasta=...&limit=100&offset=0&orden=desc | history |
| GET /api/v1/history.csv?desde=...&hasta=... | export_history, descarga CSV |

HTTP 200 en éxito, 400 INVALID_ARGUMENT, 409 CONFIG_PENDING/DEVICE_RESTARTED,
503 BUSY/SERIAL_OFFLINE/DB_UNAVAILABLE, 504 TIMEOUT, 500 INTERNAL.
status desconectado devuelve 200 y conectado=false, con datos antiguos identificados.
El primer registro visible no sustituye una adquisición solicitada. Botón medir
siempre presente; deshabilitarlo mientras la solicitud de ese navegador está activa.
Sin refresco automático en v1: estado se consulta al abrir y por botón de estado;
medir ahora usa POST y muestra el intento nuevo aunque falle el sensor.
Historial por páginas; ofrecer descarga ante resultados grandes. Formularios muestran
zona America/Montevideo y convierten a UTC. Todas las pantallas indican conexión,
configuración pendiente y fallos de almacenamiento; no confundirlos con error sensor.

## Pruebas compartidas y límites

Firmware entrega ejemplos de éxito, error de sensor, umbral inválido y BOOT.
Servicio entrega doble de socket con esas respuestas para que web avance sin placa.
Probar respuesta tardía y BOOT durante una petición, cola llena, ID reiniciado,
fecha fuera de rango, historial paginado y exportación interrumpida.
Comprobar longitud TX y memoria después de extender protocolo, sin atribuir tests
simulados a pruebas físicas. Autenticación web no se define todavía: sólo red de
pruebas privada, sin publicación en Internet; decidir acceso antes de desplegar.
