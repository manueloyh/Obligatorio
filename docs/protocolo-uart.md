# Protocolo UART de la aplicación completa

Versión inicial concretada el 19/10/2026, por autorización del usuario.
Corresponde a la unica aplicacion actual de seis tareas. Los modos y
comandos temporales de ensayo fueron retirados durante la limpieza.

## Transporte y encuadre

USART2, PA2 TX / PA3 RX, 9600 baudios, 8N1, niveles3,3V y GND común.
El NodeMCU es un puente transparente: USB/monitor a115200 y D5/D6 a9600.
Su banner `[ESP] ...` es información del puente, no una respuesta STM32.

Se reciben líneas ASCII imprimibles terminadas en LF, CR o CRLF. CRLF produce
una sola línea. Una línea vacía se ignora. Hay un máximo de **63 caracteres
antes del terminador**, conservando el encuadrador existente de buffer64.
Las respuestas terminan en LF y ocupan como máximo96bytes, incluido LF.
El NUL interno de C no se transmite. No hay checksum ni control de flujo.

El plazo entre bytes es200ms. RX comprueba la antigüedad al consumir bytes
de su cola, con esperas de recepción de20ms: no representa un timestamp por
byte en el cable ni una garantía exacta de latencia. Al detectar longitud
excesiva, carácter inválido, discontinuidad o vencimiento, descarta la línea
hasta su terminador. Después acepta otra línea. No notifica cada pérdida
adicional de la misma línea mientras la descarta.

Enviar una orden por vez y esperar la respuesta; pueden intercalarse medidas
espontáneas y errores. Este transporte no garantiza entrega ante saturación.

## Comandos

```text
GET_STATUS
SET_THRESH,200,600
```

Son sensibles a mayúsculas; no admiten espacios, signos ni campos sobrantes.
Los números son decimales sin signo; se aceptan ceros a la izquierda.
El parser rechaza desborde de uint32. Control valida **20 <= U1 < U2 <=4000**,
en milímetros. Estos límites son una elección de esta implementación,
no una certificación del rango físico del sensor.

`GET_STATUS` consulta la copia que posee Control; **no dispara una lectura**.
`SET_THRESH` cambia ambos umbrales en una sola operación de Control y
recalcula inmediatamente el LED usando la última válida disponible. No cambia
el período de adquisición, las tres frecuencias ni guarda configuración en
Flash. Reiniciar restablece200/600mm.

## Respuestas y telemetría

### Medida correcta

```text
MEAS,<id>,<mm>,<origen>
MEAS,12,350,P
```

`id` es el identificador uint32 asignado al admitir la solicitud en App,
antes de llamar al driver; `mm` es la distancia válida. `origen` es `P`
(Periódica) o `B` (Botón). No es el contador interno de capturas del driver.

El campo temporal de tick de las tramas P se retiró tras la comprobación del
usuario. Ambos orígenes usan el mismo formato; STATUS conserva la antigüedad.
Ver [etapa22](pruebas/22-retiro-ticks-periodica.md).

Se intenta publicar una trama por cada resultado recibido por Control,
incluso si llegó atrasado y no reemplazó la medida almacenada. Por eso las
tramas pueden tener IDs fuera de orden. El receptor debe usar el ID si quiere
reconstruir el mismo criterio de actualidad que Control.

### Error de adquisición

```text
ERR,SENSOR,<id>,<resultado>,<origen>
ERR,SENSOR,14,4,P
ERR,SENSOR,13,4,B
```

No contiene una distancia ficticia. Control conserva la última válida y su
frecuencia. Los códigos corresponden a `us015_status_t`:

| Código | Nombre |
| ---: | --- |
| 0 | OK, utilizado en STATUS; el éxito se transmite como MEAS |
| 1 | ERR_PARAM |
| 2 | ERR_STATE |
| 3 | ERR_OCUPADO |
| 4 | ERR_SIN_ECO |
| 5 | ERR_ECO_INCOMPLETO |
| 6 | ERR_ECHO_ALTO |
| 7 | ERR_RANGO |
| 8 | ERR_CAPTURA |

Un código describe el resultado del driver, no identifica por sí solo la
causa física de una señal o de un fallo acústico.

### Estado

```text
STATUS,<valida>,<id_valida>,<mm>,<origen_valida>,<edad_ms>,<id_ultimo>,<resultado_ultimo>,<origen_ultimo>,<u1>,<u2>,<semiperiodo_ms>
```

| Campo | Significado |
| --- | --- |
| valida | 0 si nunca se recibió una válida; 1 si se conserva una. |
| id_valida / mm / origen_valida | Identificador, distancia y origen de la última válida conocida. |
| edad_ms | Tiempo desde el tick de fin de esa lectura, resta uint32 a tick1ms. |
| id_ultimo | Mayor identificador de intento conocido por Control. |
| resultado_ultimo | Código0..8, o `N` si todavía no recibió ningún intento. |
| origen_ultimo | P/B, o `-` cuando no existe intento. |
| u1 / u2 | Umbrales vigentes en mm. |
| semiperiodo_ms | Tiempo nominal entre cambios del LED;0 significa apagado. |

Sin medida válida se informa `id_valida=0`, `mm=0`, `origen_valida=-` y
`edad_ms=0` como campos vacíos convencionales. **No representan una medida
cero**. El identificador0 también puede ser real después de wrap: usar
`valida` y `resultado_ultimo=N` para distinguir ausencia.

Ejemplos:

```text
STATUS,0,0,0,-,0,0,N,-,200,600,0
STATUS,1,12,350,P,1800,13,4,B,200,600,250
```

El segundo ejemplo conserva una válida periódica y comunica un intento
posterior fallido por botón. No confunde los dos orígenes.

La comparación de IDs considera más nuevo al candidato si es distinto y
`candidato-referencia < 0x80000000`, con aritmética uint32. Requiere una
separación inferior a2^31 solicitudes. La edad da una vuelta tras2^32ms.
El orden elegido es el de solicitud en App, no el instante del pulso físico.

### Configuración aceptada

```text
ACK,SET_THRESH,400,800
```

Confirma que Control aplicó esos valores antes de intentar encolar la
respuesta. Si la respuesta se pierde, consultar GET_STATUS; no hay ACK del
receptor remoto ni reintento automático. SET_THRESH es idempotente.

Las bandas son `d<U1`:100ms (5Hz), `U1<=d<U2`:250ms (2Hz), `d>=U2`:1000ms
(0,5Hz). Cada frecuencia corresponde al ciclo completo encendido/apagado.
Sin válida, el LED permanece apagado aunque se acepte configuración.

### Errores de línea o comando

| Trama | Motivo / efecto |
| --- | --- |
| ERR,COMMAND | Gramática desconocida, número desbordado o campos inválidos. No aplica configuración. |
| ERR,THRESH | Gramática correcta, umbrales fuera de la condición permitida. Estado intacto. |
| ERR,EVENT_QUEUE | Comando de sintaxis válida que no pudo entrar en q_eventos tras esperar hasta20ms. No llega a Control ni se aplica. |
| ERR,LINE_LONG | Más de63 caracteres; descarte hasta terminador. |
| ERR,RX_LOSS | Discontinuidad del flujo detectada por el driver; descarte hasta terminador. |
| ERR,INCOMPLETE | Línea parcial sin progreso durante200ms; descarte hasta terminador. |
| ERR,CHAR | Byte no admitido en texto ASCII imprimible; descarte hasta terminador. |

## Copias, límites y saturación

`q_eventos`:4 eventos copiados; resultados de sensor y comandos comparten FIFO.
Publicar espera hasta20ms si está llena; si hay lugar es inmediato. Bloquea
la tarea productora, sin sondeo. Un resultado descartado al vencer no actualiza Control ni produce
telemetría; el productor cuenta el fallo. Un comando descartado intenta
responder ERR,EVENT_QUEUE. No hay reserva de lugares por productor.

Los20ms se aplican a sensor y comandos. En el sensor son adicionales al
presupuesto de lectura200ms y ocurren después de liberar su mutex. No cambian
el plazo de línea200ms ni los límites de las colas. Ver
[justificación y pruebas](pruebas/19-eventos-espera-acotada.md).

TX:4 tramas copiadas de hasta96bytes; Control y RX envían con espera0. Si la
cola está llena, se pierde la trama y se incrementa el contador del productor.
Esto incluye MEAS, STATUS, ACK y ERR. No se bloquea Control por un monitor
desconectado ni se deshace una configuración aplicada porque su ACK se perdió.

RX del driver:64 elementos con byte y secuencia. Una pérdida/error marca
discontinuidad para evitar ejecutar el resto de una orden dañada.
La tarea TX es el único consumidor: toma una trama y espera finalización por
interrupción hasta250ms; ante fallo la cancela y cuenta, sin retransmitir.
Una finalización correcta confirma el periférico, no la recepción remota.

Diagnóstico: `app_integracion_diag` separa errores de línea/comando/configuración,
descartes RX hacia eventos y fallos de envío Control/RX. El driver UART conserva
sus propios contadores de recepción/transmisión. Son observación por debugger,
no canales de comunicación entre tareas ni parte de STATUS en esta versión.

Implementación: `app_protocolo.c` (gramática/formato), `serial_linea.c`
(encuadre final), `app_integracion.c` (RX/Control) y `app_uart_tx.c`.
