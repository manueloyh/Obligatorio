# Protocolo UART de la aplicación final

q_eventos conserva cuatro lugares tras un ensayo con uno sin problemas
observados por el usuario. La restauración es conservadora; comandos,
tramas y espera20ms se mantienen. Ver [etapa24](pruebas/24-eventos-cola-uno.md).

Actualizado el 19/10/2026 contra el código de la rama
`feature/arquitectura-freertos`, base publicada `322ef32`.
Describe la única aplicación de seis tareas. Los comandos de ensayo fueron
retirados y las tramas periódicas ya no llevan el tick de diagnóstico.
Ver [arquitectura](arquitectura-actual.md) y [funcionamiento](funcionamiento-actual.md).

## 1. Enlace y alcance

El montaje actual con Raspberry usa [UART aislada a 4800/8N1](pruebas/25-uart-optica-4800.md).
Los 9600 de la tabla y los cálculos siguientes corresponden al enlace histórico
con el puente NodeMCU; la gramática de los comandos base no cambia.

| Extremos | Configuración |
| --- | --- |
| STM32 USART2 ↔ puente NodeMCU | 9600 baudios, 8 bits, sin paridad, 1 bit de parada (8N1). |
| STM32 TX → ESP RX | PA2 → D5/GPIO14. |
| ESP TX → STM32 RX | D6/GPIO12 → PA3. |
| Referencia eléctrica | Señales lógicas de 3,3 V y GND común. |
| PC/Monitor Serial ↔ USB NodeMCU | 115200 baudios; seleccionar Nueva línea. |

El puente reenvía bytes y terminadores; la STM32 interpreta el protocolo.
Las líneas `[ESP] ...` son mensajes locales del puente y no son respuestas
STM32. ST-Link/SWD se utiliza para depurar, no transporta este protocolo.
Ver [preparación del puente](../tools/esp8266/README.md).

Es texto con telemetría espontánea y dos comandos. No incluye negociación
de versión, identificador de comandos, checksum, confirmación remota,
retransmisión automática ni control de flujo. Enviar un comando por vez y
buscar su respuesta por el primer campo: pueden intercalarse medidas y errores.
El siguiente renglón recibido no necesariamente es su respuesta.

## 2. Líneas y números

| Regla | Comportamiento |
| --- | --- |
| Texto de entrada | Bytes ASCII imprimibles, de 0x20 a 0x7E. |
| Terminadores de entrada | LF (0x0A), CR (0x0D) o CRLF; CRLF produce una sola línea. |
| Línea vacía | Se ignora sin respuesta. Una línea de espacios no está vacía. |
| Longitud de entrada | Hasta 63 caracteres antes del terminador; buffer interno de 64 bytes con NUL. |
| Separador | Coma literal, sin espacios agregados. |
| Mayúsculas | Obligatorias tal como aparecen en los comandos. |
| Números de entrada | Uno o más dígitos 0–9, decimal sin signo, hasta 4294967295 (uint32). |
| Ceros a la izquierda | Se aceptan; las respuestas normalizan el valor. |
| Salida STM32 | ASCII y LF al final; no envía CR ni NUL. Máximo 96 bytes incluyendo LF. |

Los signos < y > de las gramáticas indican campos y no se transmiten.
La notación \n significa el byte LF, no los caracteres barra y letra n.
En los bloques de conversación cada renglón acaba con un terminador real.

El encuadrador admite espacios como texto, pero la gramática de comandos
los rechaza. Tabulador, retroceso, NUL, DEL y bytes UTF-8 fuera del rango
ASCII producen error de carácter. No hay edición de línea en la STM32:
escribir la orden completa en el campo del Monitor Serial.

### Plazo y descarte de una línea parcial

La tarea RX espera bytes hasta 20 ms por consulta y comprueba la línea
parcial antes de incorporar el siguiente byte. Si transcurrieron **200 ms
o más** desde el último carácter incorporado, informa ERR,INCOMPLETE y
entra en descarte. Un terminador procesado después de ese plazo no ejecuta
la orden parcial.

Este tiempo se toma al consumir bytes en tarea, no al llegar al cable.
La cola RX puede contener bytes recibidos antes; pausas del debugger y
carga del scheduler alteran esa observación. No es un timeout de respuesta
al comando ni una garantía de latencia de extremo a extremo.

Longitud excesiva, carácter inválido, pérdida o vencimiento hacen descartar
hasta CR/LF. Ese terminador libera el descarte y la siguiente línea puede
aceptarse. Repetir texto sin terminador no permite salir de ese estado.
No se informa cada byte adicional de una línea descartada; se suprimen
notificaciones de pérdidas sucesivas de esa misma línea.

## 3. Comandos

### GET_STATUS

~~~text
GET_STATUS
~~~

No lleva parámetros. RX valida la sintaxis y copia un comando a q_eventos.
Control responde STATUS usando su estado al procesarlo. **No dispara el
sensor**, no reinicia el calendario ni cambia el LED. Puede no incluir
una adquisición todavía en curso o cuyo evento aún no llegó a Control.

### SET_THRESH

~~~text
SET_THRESH,<u1_mm>,<u2_mm>
SET_THRESH,400,800
~~~

RX exige exactamente dos números decimales sin signo. Control valida después:

~~~text
20 <= u1_mm < u2_mm <= 4000
~~~

Si son válidos, reemplaza ambos umbrales en una misma operación y recalcula
el semiperíodo con la última distancia válida. No realiza una nueva medida.
Sin válida conserva el LED apagado. Responde ACK,SET_THRESH con los valores
aplicados.

Si la sintaxis es correcta pero falla la condición, responde ERR,THRESH y
conserva ambos umbrales. Si el comando no pudo entrar en la cola, no llega
a esa validación y RX intenta responder ERR,EVENT_QUEUE.

Los valores sólo viven en RAM: reiniciar la STM32 restablece 200/600 mm.
No cambian el período de 3 s ni las tres frecuencias del LED. Los límites
20–4000 mm son los admitidos por software, no una certificación de precisión.

| Entrada | Resultado si se procesa y la respuesta puede transmitirse |
| --- | --- |
| SET_THRESH,00020,04000 | ACK,SET_THRESH,20,4000. |
| SET_THRESH,600,200 | ERR,THRESH: orden incorrecto. |
| SET_THRESH,200,200 | ERR,THRESH: deben ser distintos. |
| SET_THRESH,0,600 | ERR,THRESH: primer umbral menor a 20. |
| SET_THRESH,200,4001 | ERR,THRESH: segundo umbral mayor a 4000. |
| SET_THRESH,200,4294967296 | ERR,COMMAND: uint32 desbordado; no llega a Control. |
| SET_THRESH,-1,600 | ERR,COMMAND: signo no admitido. |
| SET_THRESH,200,600,800 | ERR,COMMAND: campo adicional. |
| GET_STATUS seguido de un espacio | ERR,COMMAND: no coincide exactamente. |
| get_status o PING | ERR,COMMAND: no son comandos vigentes. |

### ACK y efecto sobre el LED

~~~text
ACK,SET_THRESH,<u1_mm>,<u2_mm>
ACK,SET_THRESH,400,800
~~~

| Condición con la última válida d | Semiperíodo | Ciclo completo | Frecuencia |
| --- | ---: | ---: | ---: |
| d < u1_mm | 100 ms | 200 ms | 5 Hz |
| u1_mm <= d < u2_mm | 250 ms | 500 ms | 2 Hz |
| d >= u2_mm | 1000 ms | 2000 ms | 0,5 Hz |
| Todavía no hay válida | 0 | — | LED apagado |

Control publica una orden por sobrescritura si cambió el semiperíodo.
La tarea LED la aplica al ejecutarse: un cambio inicia una fase encendida;
el mismo semiperíodo no reinicia la fase. **ACK confirma la configuración
en Control**, no que el pin ya cambió ni que el receptor recibió la respuesta.
Repetir el mismo SET_THRESH es idempotente respecto a los umbrales.

## 4. Telemetría de adquisición

### Medida correcta: MEAS

~~~text
MEAS,<id>,<mm>,<origen>
MEAS,12,350,P
~~~

| Posición después de MEAS | Campo | Tipo y significado |
| ---: | --- | --- |
| 1 | id | uint32 decimal: ID de solicitud asignado por App. |
| 2 | mm | Distancia válida en milímetros, de 20 a 4000 inclusive. |
| 3 | origen | P: Periódica; B: Botón. |

Se genera sin comando remoto cuando Control recibe un resultado correcto,
incluso si llegó atrasado y no reemplaza la medida conservada. No transmite
ancho ECHO, contador interno del driver ni tick de inicio. Ambos orígenes
usan el mismo número de campos.

### Adquisición fallida: ERR,SENSOR

~~~text
ERR,SENSOR,<id>,<codigo>,<origen>
ERR,SENSOR,13,4,B
~~~

Después de los campos fijos ERR,SENSOR aparecen ID uint32, código decimal
del driver y origen P/B. No hay distancia ficticia. Un error conserva la
última válida y el semiperíodo; sin válida continúa apagado.

El driver conserva nombre us015 aunque el sensor físico sea HC-SR04:

| Código | Nombre de us015_status_t | Condición concreta |
| ---: | --- | --- |
| 0 | US015_OK | Éxito. Se usa en STATUS; el resultado se transmite como MEAS. |
| 1 | US015_ERR_PARAM | Instancia/salida inválida o timeout fuera de 1–1000 ms. App usa instancia fija y 200 ms; no es un resultado esperado del uso normal. |
| 2 | US015_ERR_STATE | Driver no inicializado o lectura fuera de un scheduler en ejecución. Un fallo de init de App detiene el arranque; no genera por sí solo esta trama. |
| 3 | US015_ERR_OCUPADO | No alcanzó el presupuesto para obtener el mutex o cumplir la separación mínima entre disparos. No equivale a objeto fuera de rango. |
| 4 | US015_ERR_SIN_ECO | No se registró subida antes del desborde TIM1 o del fin de espera software. No identifica la causa física. |
| 5 | US015_ERR_ECO_INCOMPLETO | Hubo subida pero no bajada al vencer la espera software. |
| 6 | US015_ERR_ECHO_ALTO | ECHO estaba HIGH antes de armar; no se emitió TRIG en ese intento. |
| 7 | US015_ERR_RANGO | Desborde TIM1 con subida registrada, o pulso completo cuya distancia convertida queda fuera de 20–4000 mm. |
| 8 | US015_ERR_CAPTURA | Inicio rechazado por otra causa, sobrecaptura, captura final no posterior a la inicial o señal ya baja al atender la subida. |

TIM1 cuenta a 1 MHz en 16 bits: ventana de 65,536 ms desde el armado.
Desborde sin subida produce 4; con subida, 7. Se rechaza el wrap para no
transformar un pulso largo en distancia corta. Timeout software y desborde
hardware son caminos distintos: ausencia de bajada puede terminar en 5 o 7
según qué límite se alcance.

La conversión es (pulso_us * 17 + 50) / 100, entera y redondeada, con velocidad
de referencia de 340 m/s. SIN_ECO/RANGO no distinguen por sí solos desconexión,
mala superficie o fallo eléctrico. Los errores UART del driver son
diagnósticos internos y no usan esta numeración de sensor en el cable.

### IDs y orden de actualidad

El ID comienza en 1 al reiniciar la STM32 y se incrementa antes de llamar
al driver, incluso sin TRIG. P/B comparten secuencia; comandos no consumen IDs.
Tras 4294967295 vuelve a 0. No representa tiempo ni número de pulsos físicos.

Dos lectoras pueden entregar resultados fuera del orden de solicitud.
Control considera posterior al candidato si es distinto y, en uint32:

~~~text
(candidato - referencia) < 0x80000000
~~~

Requiere separaciones menores a 2^31 solicitudes. Un evento atrasado también
puede producir telemetría. Un salto de ID puede deberse a pérdida de evento,
trama o recepción: no demuestra por sí solo ausencia de disparo. El cliente
debe considerar reinicios; no existe identificador de arranque en el protocolo.

## 5. Estado: STATUS

Respuesta a GET_STATUS, con **11 campos después del nombre** (12 en total):

~~~text
STATUS,<valida>,<id_valida>,<mm>,<origen_valida>,<edad_ms>,<id_ultimo>,<resultado_ultimo>,<origen_ultimo>,<u1>,<u2>,<semiperiodo_ms>
~~~

| Posición después de STATUS | Campo | Valores y significado |
| ---: | --- | --- |
| 1 | valida | 0: aún no hay válida en Control; 1: conserva una. |
| 2 | id_valida | ID uint32 de la válida más reciente según orden modular de solicitud. |
| 3 | mm | Distancia conservada, en mm. |
| 4 | origen_valida | P/B de esa medida; - si no hay válida. |
| 5 | edad_ms | uint32: tiempo desde el tick registrado por el driver al completar esa lectura válida. |
| 6 | id_ultimo | ID del intento más reciente conocido por Control según orden modular, aunque haya fallado. |
| 7 | resultado_ultimo | 0–8 de la tabla anterior, o N si no recibió ningún intento. |
| 8 | origen_ultimo | P/B de ese intento; - si no existe. |
| 9 | u1 | Primer umbral vigente, en mm. |
| 10 | u2 | Segundo umbral vigente, en mm. |
| 11 | semiperiodo_ms | 0, 100, 250 o 1000: orden de Control, no nivel instantáneo del pin. |

Sin válida, ID/distancia/edad son 0 y origen es -; no son una medición de
cero milímetros. Usar valida para distinguir ausencia. Para ausencia de todo
intento usar resultado_ultimo=N; ID 0 puede ser real por wrap.

La edad es resta uint32 de ticks a 1 ms. No es hora de calendario, no se
reinicia al consultar y vuelve a cero tras 2^32 ms. Si se pierde un evento,
Control sigue mostrando lo último recibido. Si sólo se pierde su telemetría,
STATUS sí puede reflejar ese evento procesado.

| Ejemplo ilustrativo | Lectura |
| --- | --- |
| STATUS,0,0,0,-,0,0,N,-,200,600,0 | Ningún resultado llegó a Control; valores de arranque. |
| STATUS,0,0,0,-,0,1,4,P,200,600,0 | Primer intento falló sin eco; aún no hay válida. |
| STATUS,1,12,350,P,1800,13,4,B,200,600,250 | Conserva 350 mm periódicos de hace 1800 ms; el intento posterior por botón falló con código 4. |

Última válida y último intento son registros independientes. Si primero
llega un error ID 13 y después una válida ID 12, puede guardar esa válida
sin borrar el resultado fallido ID 13. Una válida más vieja que otra ya
conservada no la reemplaza. La respuesta refleja lo procesado por Control
hasta ese comando, no todo lo ocurrido físicamente hasta su llegada a la PC.

## 6. Errores de recepción y comandos

Todas estas tramas terminan en LF y tienen dos campos:

| Trama | Dónde se detecta | Efecto |
| --- | --- | --- |
| ERR,COMMAND | Parser RX | Línea completa, comando desconocido, número desbordado o sintaxis incorrecta. No se encola comando. |
| ERR,THRESH | Control | Sintaxis válida, umbrales no admitidos. Configuración intacta. |
| ERR,EVENT_QUEUE | RX al publicar | Comando sintácticamente válido que no entró en q_eventos al vencer la espera de 20 ms. No se aplica. |
| ERR,LINE_LONG | Encuadrador RX | Se superaron 63 caracteres; descarta hasta terminador. |
| ERR,CHAR | Encuadrador RX | Byte no admitido; descarta hasta terminador. Si ya se alcanzó el límite de longitud, prevalece LINE_LONG. |
| ERR,INCOMPLETE | Encuadrador RX | Línea parcial sin progreso durante al menos 200 ms observados por tarea; descarta hasta terminador. |
| ERR,RX_LOSS | Driver/encuadrador RX | Salto de secuencia por byte perdido/error; descarta hasta terminador. Se detecta al consumir un byte posterior. |

Estos errores comparten cola TX y tampoco tienen entrega garantizada.
Silencio no significa éxito ni identifica la etapa fallida. No se envía
un ERR específico por cada fallo de transmisión UART.

## 7. Colas, tiempos y garantías

| Recurso | Capacidad | Si se llena o falla |
| --- | --- | --- |
| RX del driver | 64 elementos de 8 bytes, byte más secuencia. | ISR no espera: cuenta descarte; discontinuidad visible en una recepción posterior. |
| q_eventos | 4 eventos copiados de 32 bytes; sensor y comandos comparten FIFO. | Productor espera hasta 20 ms y luego descarta/cuenta. Un comando intenta responder EVENT_QUEUE. |
| TX del driver | 4 tramas de hasta 96 bytes útiles; elemento de 98 bytes. | Control/RX usan espera 0: pierden la trama y cuentan si no entra. |
| q_led | Una orden de 4 bytes. | Sobrescribe con la vigente; no guarda historial. |

Los tamaños internos corresponden al ELF ARM verificado y no agregan
campos al cable. Puede haber además una trama en transmisión, ya retirada
de la cola y mantenida en el buffer local de TX. La única tarea TX evita
mezclar bytes de tramas distintas. El orden es el de encolado TX; errores
creados por RX pueden adelantarse a respuestas aún pendientes en Control.

La espera de eventos sólo bloquea al productor si falta espacio y termina
antes si aparece. En adquisición ocurre después de liberar el mutex del
sensor: suma hasta 20 ms al presupuesto de lectura de 200 ms. Son tiempos
de espera FreeRTOS, no un plazo total exacto bajo cualquier planificación.

TX espera hasta 1000 ms por una trama; cola vacía es normal. Una vez retirada,
inicia transmisión por interrupciones y espera fin hasta 250 ms adicionales.
Un fallo/timeout cancela TX y se cuenta, sin reenviar esa trama ni abortar RX.
Puede quedar un prefijo sin LF en el cable. El receptor debe reconocer
terminadores y validar tipo, cantidad de campos y valores antes de aceptar
una línea.

A 9600/8N1 cada byte ocupa nominalmente 10 bits: 96 bytes requieren unos
100 ms sólo de transmisión. Es un cálculo, no una medición; excluye colas
y planificación. USB a 115200 no aumenta la capacidad del tramo a 9600.

Aceptar uart_enviar significa copiar en cola. La finalización del periférico
no confirma recepción en PC. Si SET_THRESH ya se aplicó, perder ACK no
revierte el cambio: consultar GET_STATUS o repetir los mismos valores.
No hay ID de transacción para distinguir comando perdido de respuesta perdida.

## 8. Conversación y recuperación

Ejemplo coherente, no captura física. Los prefijos PC > y STM32 > son sólo
para distinguir sentidos y no se transmiten:

~~~text
STM32 > MEAS,12,350,P
STM32 > ERR,SENSOR,13,4,B
PC > GET_STATUS
STM32 > STATUS,1,12,350,P,1800,13,4,B,200,600,250
PC > SET_THRESH,400,800
STM32 > ACK,SET_THRESH,400,800
PC > GET_STATUS
STM32 > STATUS,1,12,350,P,1900,13,4,B,400,800,100
PC > SET_THRESH,800,400
STM32 > ERR,THRESH
~~~

350 mm pasa de la banda intermedia a la cercana al cambiar U1 de 200 a
400 mm: el semiperíodo pasa de 250 a 100 ms sin una medida nueva.

Después de un error de línea, terminar con CR/LF y enviar una orden completa.
Si se venía de una línea parcial sin error, un terminador puede completarla
y ejecutarla si resulta válida: no es una orden de cancelar. Reiniciar STM32
borra encuadre, IDs, medida y configuración. Reconectar sólo el USB del puente
no implica reinicio de la STM32.

## 9. Código y evidencia

| Fuente | Responsabilidad |
| --- | --- |
| [serial_linea.c](../Proyecto/App/Src/serial_linea.c) | Encuadre, caracteres, límite, plazo y descarte. |
| [app_protocolo.c](../Proyecto/App/Src/app_protocolo.c) | Gramática y formato MEAS/STATUS/ACK/ERR,SENSOR. |
| [app_integracion.c](../Proyecto/App/Src/app_integracion.c) | RX, errores, publicación y procesamiento en Control. |
| [app_control.c](../Proyecto/App/Src/app_control.c) | Estado, orden modular y validación de umbrales. |
| [app_adquisicion.c](../Proyecto/App/Src/app_adquisicion.c) | IDs y resultados P/B. |
| [uart_driver.c](../Proyecto/Drivers/uart/Src/uart_driver.c) | Copias, secuencias RX y transmisión IT desde la tarea TX. |
| [us015.c](../Proyecto/Drivers/us015/Src/us015.c) | Conversión y clasificación de errores. |

app_integracion_diag separa errores de línea/comando/configuración,
descartes RX hacia eventos y fallos de envío Control/RX. uart_diag contiene
contadores de cola, transmisión, recepción y rearme. Son observaciones del
debugger, no campos adicionales de STATUS.

Los bancos de [tests/app](../tests/app/README.md) cubren gramática, formatos,
límites, descarte, configuración y saturación con dobles. La
[etapa22](pruebas/22-retiro-ticks-periodica.md) registra la última verificación
de software. Esta ampliación documental no es una prueba física nueva ni
cambia el protocolo implementado.

El [cierre del desarrollo](cierre-final-desarrollo.md) conecta estos contratos
con el flujo completo. Los comentarios de App/driver/port explican dónde se
encuadra, valida, copia y transmite; no agregan comandos ni campos al cable.
