# Funcionamiento actual y comprobación manual

q_eventos vuelve a cuatro lugares con espera20ms. El usuario informó que
el ensayo de un lugar no mostró problemas; conserva cuatro por margen
conservador. Ver [resultado](pruebas/24-eventos-cola-uno.md) y
[primera medición de memoria](pruebas/23-memoria-bajo-carga.md).

Actualizado el 19/10/2026 contra la versión publicada `322ef32`.
La STM32 ejecuta siempre la aplicación final de seis tareas. El sensor
físico es HC-SR04 y conserva driver/API us015 tras la auditoría. Esta guía
describe comportamiento y comprobaciones propuestas; sus ejemplos no son
capturas ni nuevas pruebas físicas.

Ver [arquitectura](arquitectura-actual.md) para módulos, tareas y colas;
el [protocolo UART](protocolo-uart.md) detalla campos, errores y límites.

Para una explicación breve del recorrido de medida/comando y del trabajo
realizado, ver el [cierre final](cierre-final-desarrollo.md). El código propio
está comentado con contexto de ejecución, esperas, datos y tratamiento de fallos.

## 1. Preparación y arranque

Compilar la STM32 desde CubeIDE después de guardar y refrescar con F5.
Tras la limpieza de fuentes de ensayo, usar Clean Project y Build Project.
No existe app_pruebas_config.h ni hay que elegir un modo. Compilar no carga
la placa ni cambia el firmware que ya está ejecutando.

Core inicializa reloj y periféricos; app_init prepara drivers, colas, estado
y seis tareas antes del scheduler. Si falla la inicialización, main entra
en Error_Handler. defaultTask es transitoria y se elimina al ejecutarse.
La recepción UART se habilita desde RX cuando el scheduler ya está activo.

| Estado de arranque | Valor |
| --- | --- |
| Medida válida e intento conocidos por Control | Ninguno. |
| Umbrales | U1 = 200 mm; U2 = 600 mm. |
| LED | Apagado hasta la primera medida válida. |
| Secuencia de adquisición | Primer ID 1; incluye solicitudes periódicas y por botón. |
| Configuración persistente | No hay; reiniciar borra umbrales modificados y medidas. |

Un STATUS sin intentos puede observarse si la consulta se procesa antes del
primer resultado. No es obligatorio verlo: Periódica comienza a medir al
ejecutarse y podría haber publicado antes de recibir el comando.

## 2. Lecturas periódicas y por botón

Periódica solicita una lectura al comenzar y después mantiene un calendario
de 3 s con vTaskDelayUntil. El tiempo de lectura no se añade deliberadamente
al período. El usuario informó que ya comprobó el período y pidió retirar
el tick de diagnóstico: MEAS/ERR,SENSOR ya no llevan ese campo adicional.

El pulsador PB13 a GND, con pull-up, genera una adquisición después de
confirmar estabilidad durante 30 ms. Mantenerlo apretado no repite lecturas.
Si estaba apretado al inicializar, no inventa una pulsación de arranque:
requiere liberación y otra presión estable.

Botón no cambia el calendario de Periódica. Ambas usan la misma rutina y
el mutex privado del sensor: si coinciden, una espera a la otra. El driver
también impone al menos 100 ms entre TRIG. La lectura tiene un presupuesto
total de 200 ms; si no alcanza, entrega el error correspondiente.

No hay backlog de solicitudes por pulsación. Mientras la tarea Botón mide
no procesa un historial de pulsaciones breves; una transición puede no
convertirse en otra lectura. Prioridad mayor no permite interrumpir la
transacción de sensor que ya posee el mutex.

El ID representa orden de solicitud, no de finalización ni del pulso físico.
Por eso pueden verse resultados fuera de orden. Después de una lectura,
publicar el evento espera hasta 20 ms si q_eventos está llena; el mutex del
sensor ya fue liberado. Si no entra, Control no conoce ese resultado.

## 3. Distancia, errores y LED

Con umbrales de arranque:

| Última distancia válida | Semiperíodo | Ciclo completo | Frecuencia |
| --- | ---: | ---: | ---: |
| Menor a 200 mm | 100 ms | 200 ms | 5 Hz |
| Desde 200 y menor a 600 mm | 250 ms | 500 ms | 2 Hz |
| Desde 600 mm | 1000 ms | 2000 ms | 0,5 Hz |

Las fronteras son exactas en el cálculo: 200 mm entra en la banda intermedia,
600 mm en la lejana. Una válida en la misma banda no reinicia la fase.
Cambiar de semiperíodo enciende el LED e inicia una nueva fase. Las frecuencias
son nominales y pueden tener jitter de ejecución.

Un error conserva última válida y frecuencia; si nunca hubo válida, el LED
continúa apagado. El parpadeo no indica por sí solo que el sensor siga
respondiendo: puede corresponder a una medida antigua. Consultar STATUS
para ver edad y resultado del último intento.

SET_THRESH cambia ambos umbrales y recalcula con la distancia conservada,
sin disparar el sensor. Por ejemplo, con 350 mm y valores 200/600 corresponde
250 ms; al aplicar 400/800 pasa a 100 ms. La tarea LED aplica la orden al
ejecutarse; ACK confirma los umbrales de Control, no el instante del cambio físico.

## 4. Uso del Monitor Serial y el puente

Usar [puente_uart.ino](../tools/esp8266/puente_uart/puente_uart.ino).
La [guía ESP8266](../tools/esp8266/README.md) detalla preparación y puertos.

| Enlace | Configuración |
| --- | --- |
| Monitor Serial ↔ USB NodeMCU | 115200 baudios y final Nueva línea. |
| NodeMCU ↔ STM32 | 9600/8N1, D5 RX ← PA2 TX; D6 TX → PA3 RX; GND común. |
| Señales UART | Lógica de 3,3 V. |

La STM32 debe estar ejecutando: una CPU pausada no procesa comandos y puede
acumular pérdidas. El banner [ESP] confirma actividad del puente, no una
respuesta STM32. ST-Link/SWD no transporta esta UART.

Enviar una orden completa por vez y esperar su tipo de respuesta. La
telemetría espontánea puede intercalarse; no asumir que la primera línea
después de enviar una orden le corresponde.

| Entrada | Qué se espera si no hay pérdidas |
| --- | --- |
| GET_STATUS | STATUS con válida, edad, último intento, umbrales y semiperíodo. No mide. |
| SET_THRESH,400,800 | ACK,SET_THRESH,400,800; ambos umbrales aplicados en RAM. |
| SET_THRESH,800,400 | ERR,THRESH; configuración intacta. |
| SET_THRESH,-1,600 | ERR,COMMAND; error de sintaxis. |
| PING | ERR,COMMAND; comando temporal retirado. |

Sin espacios ni signos en los números; 20 <= U1 < U2 <= 4000.
Si se pierde un ACK, el cambio puede haberse aplicado: consultar GET_STATUS
o repetir los mismos umbrales. Reiniciar STM32 restablece 200/600; reconectar
sólo el USB del puente no demuestra que la STM32 se haya reiniciado.

Ejemplo ilustrativo; los sentidos están explicados en el
[protocolo](protocolo-uart.md):

~~~text
MEAS,12,350,P
ERR,SENSOR,13,4,B
STATUS,1,12,350,P,1800,13,4,B,200,600,250
ACK,SET_THRESH,400,800
~~~

P es Periódica y B Botón. Este STATUS conserva una válida periódica de
350 mm con edad 1800 ms y registra un intento posterior fallido por botón.
No interpreta los 350 mm como resultado de ese intento fallido.
El flag valida y resultado N distinguen ausencia; ID 0 puede ser real por wrap.

## 5. Fallos del sensor y recuperación

El HC-SR04 usa TRIG por TIM3 y captura ECHO por TIM1. El reemplazo no cambió
driver, tareas ni códigos. Ver [auditoría](pruebas/18-hc-sr04-compatibilidad.md).

| Observación del software | Código |
| --- | --- |
| No alcanzó presupuesto para obtener el recurso o cumplir intervalo mínimo | 3, OCUPADO. |
| No hubo subida antes del límite hardware/software | 4, SIN_ECO. |
| Hubo subida sin bajada al vencer espera software | 5, ECO_INCOMPLETO. |
| ECHO alto antes de armar, sin nuevo TRIG | 6, ECHO_ALTO. |
| Desborde con subida o distancia convertida fuera de 20–4000 mm | 7, RANGO. |
| Sobrecaptura, orden inválido, pulso ya bajo al atender subida o rechazo de inicio | 8, CAPTURA. |

No interpretar RANGO sólo como objeto lejano ni SIN_ECO como diagnóstico
de desconexión. El código informa lo capturado, no su causa física.
TIM1 tiene ventana absoluta de 65,536 ms: ausencia de bajada puede generar
RANGO antes que el timeout software.

Cuando el lector obtuvo el mutex, el cierre limpia captura y avisos y
libera el recurso. Si el sensor vuelve a responder, un intento posterior
puede ser correcto sin reinicializar. Si ECHO sigue físicamente alto,
seguirán los rechazos ECHO_ALTO: limpiar el timer no cambia esa señal.
El software no detecta presencia, no impone una estabilización particular
tras reconectar ni reinicia eléctricamente el sensor.

## 6. Líneas dañadas, saturación y ausencia de respuesta

El protocolo recibe hasta 63 caracteres y CR/LF/CRLF. Una línea parcial
vence a los 200 ms observados por tarea. Tras carácter inválido, exceso,
pérdida o vencimiento descarta hasta terminador; recién después acepta
otra línea. Enviar nuevamente texto sin cerrar el descarte no lo recupera.

q_eventos tiene cuatro lugares compartidos y espera hasta 20 ms al publicar.
Si vence, un resultado se pierde sin actualizar Control; un comando no
se aplica y RX intenta responder ERR,EVENT_QUEUE. TX tiene cuatro tramas
y productores con espera 0: cualquier respuesta también puede perderse.
No hay confirmación de entrega ni retransmisión automática.

| Síntoma | Qué comprobar |
| --- | --- |
| Sólo aparece el banner ESP | STM32 ejecutando, firmware final, enlace PA2/D5 y PA3/D6, GND y 9600/8N1. El banner no prueba comunicación con STM32. |
| Hay telemetría pero GET_STATUS no responde | Final de línea, mayúsculas/sintaxis y sentido ESP TX → STM32 RX; revisar descartes sin inferir causa única. |
| ERR,COMMAND | Comando exacto, sin espacios/signos/campos extra; evitar comandos antiguos. |
| ERR,INCOMPLETE | Enviar la línea completa con terminador; no escribir carácter por carácter con pausas prolongadas. |
| ERR,RX_LOSS o mensajes corruptos | Revisar configuración, carga, cableado y contadores; evitar ráfagas desde USB. |
| ACK ausente tras SET_THRESH | Consultar STATUS: el cambio puede estar aplicado aunque no se recibiera ACK. |
| LED continúa parpadeando y aparecen errores | Es el comportamiento de conservar última válida; revisar edad/último resultado en STATUS. |

Un terminador cierra descarte, pero no es una orden de cancelar: si hay una
línea parcial válida sin error, podría completarla y ejecutarla.
A 9600/8N1, una trama de 96 bytes necesita nominalmente unos 100 ms de cable;
USB a 115200 no elimina ese límite. No pegar ráfagas para asumir entrega.

## 7. Comprobación manual propuesta

El usuario confirmó en placa medición, botón, periodicidad, comandos,
recuperación de errores del sensor y detección de comandos inválidos.
Los pasos siguientes ayudan a detallar/repetir esa evidencia y completar
registros; no son pruebas físicas realizadas por el agente:

1. Arrancar STM32 y puente; observar telemetría y consultar GET_STATUS.
2. Usar distancias de referencia dentro de las tres bandas y registrar
   distancia informada, LED y condiciones físicas de la medición.
3. Pulsar y mantener pulsado: comprobar lectura B adicional y ausencia de
   autorrepetición. Comprobar coincidencia con Periódica sin cambiar su calendario.
4. Aplicar SET_THRESH,400,800 y consultar STATUS; comprobar recálculo sin
   necesitar una medida nueva. Probar orden invertido y verificar que no cambia.
5. Simular ausencia de eco con el montaje previsto, observar código y
   conservación de válida; restablecer señal y registrar recuperación.
6. Probar entradas inválidas y recuperación con otra línea completa.
   Para evaluar saturación registrar también contadores, no sólo mensajes recibidos.
7. Con la aplicación bajo carga, registrar mínimos de pila/heap y errores
   antes de sacar conclusiones sobre estabilidad.

## 8. Diagnóstico y evidencia disponible

| Variable de debugger | Qué observar |
| --- | --- |
| app_rtos_error | Hooks de fallo de memoria/pila. |
| app_heap_libre_tras_init_bytes | Foto del heap al terminar init, no lectura en vivo. |
| app_integracion_diag.control | Copia diagnóstica del estado de Control. |
| app_integracion_diag | Fallos de tareas/publicación, errores de protocolo, heap mínimo y high-water de Periódica/Botón/Control/LED/RX. |
| uart_diag | Encoladas/enviadas, cola llena, fallos TX, pérdidas/errores/rearme RX y high-water TX. |
| port_us015_diag | Razón y contadores del port; una captura correcta aún puede ser rechazada por rango en el driver. |

High-water se expresa en palabras y representa el mínimo libre observado,
no tamaño reservado. Los diagnósticos se actualizan en distintos momentos;
no forman un registro atómico de todo el sistema. Pausar el debugger altera
el comportamiento temporal.

La [etapa22](pruebas/22-retiro-ticks-periodica.md) registra build y bancos
de software: 1067 comprobaciones App y 20 de init correctas; heap libre de
992 bytes antes del scheduler con kernel real y ports simulados. No es una
medición en placa ni un margen de pila. [Cómo compilar/probar](../tests/app/README.md).

El usuario aportó una primera captura tras unos5minutos con botón repetido,
Periódica, comandos erróneos y GET_STATUS. La [guía y resultados de memoria](pruebas/23-memoria-bajo-carga.md)
registran los valores: seis pilas con más de la mitad libre según sus fotos,
heap mínimo copiado1000bytes y sin hook RTOS registrado. No se midió heap
actual ni MSP. Las instrucciones permiten repetir y ampliar el ensayo.
