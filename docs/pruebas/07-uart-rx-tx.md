# UART RX/TX: ensayo temporal con la PC

**Actualización 15/10/2026:** el usuario confirmó funcionamiento en placa tras
corregir el perfil OpenOCD. RX UART desde Arduino Uno/monitor serial queda
pendiente para el16/10. Ver [cierre de etapa](11-cierre-15-oct.md). Las menciones
de verificación física pendiente más abajo describen el estado al escribir
la revisión; no equivalen a validar el enlace serial externo.


El usuario autorizó retomar UART y eligió estos comandos temporales. La PC con
monitor serial y Arduino Uno será el extremo remoto; PuTTY queda como alternativa de terminal. No se implementó el protocolo final del equipo,
Control por rangos ni lectura adicional al pulsar. CONFIG solo cambia un valor
de ensayo en RAM; no cambia períodos, distancias, LED ni sensor y se pierde al reset.

## Qué ejecuta cada parte

El modo predeterminado APP_PRUEBA_TODO_UART=7 conserva las tareas LED, sensor y
botón y añade dos: prueba_uart (prioridad 1, pila de 512 palabras) y uart_tx
(prioridad 2, pila de 256). Todas ceden CPU mediante colas, semáforos o delays RTOS.
APP_PRUEBA_UART=6 aísla el serial. Los cinco modos anteriores siguen disponibles;
el modo5 permite volver al ensayo conjunto sin inicializar el driver UART.

- El driver uart_driver copia tramas completas de 1..96 bytes a cola TX de 4.
  uart_enviar OK significa aceptado en cola, no recibido por la PC. Timeout
  de productor 0..1000 ms. La aplicación de prueba usa 0 ms: ante saturación cuenta
  el envío perdido y sigue recibiendo, sin reintentos infinitos.
- Una sola tarea TX conserva el buffer hasta fin/abort, llama a Transmit_IT
  a través del port y espera un semáforo hasta 250 ms. A 9600 una trama de 96 bytes
  tarda aproximadamente 100 ms en el cable. No es HAL polling ni DMA. El port
  cancela solo TX, sin borrar el pending compartido con RX.
- RX usa Receive_IT de un byte. Su ISR copia byte+secuencia a una cola de 64
  y rearma la recepción. No interpreta comandos ni imprime desde la ISR.
- uart_recibir espera cola con presupuesto0..1000 ms incluyendo mutex de lector.
  Un único consumidor habitual arma líneas. Salida intacta ante timeout/error.
- La tarea prueba_uart bloquea hasta 20 ms por byte, procesa comandos y consume
  eventos de una cola de 4. Sensor y botón publican copias de eventos a esa cola;
  no se leen sus variables globales de diagnóstico para comunicar tareas.
- La aplicación conserva la última medición válida separada del estado del último
  intento. ESTADO refleja los eventos ya consumidos. Puede quedar atrasado si
  la cola de eventos se satura: eventos_descartados lo registra.

Solo port_uart_driver incluye HAL. Inicializar colas/tarea antes del scheduler;
armar RX desde tarea una vez iniciado, con USART2_IRQn prioridad 5. Se mantienen
los 3 bits NVIC y configASSERT. No se modificó el port FreeRTOS ni los drivers
de LED/sensor/botón. Su aplicación solo publica eventos si el modo tiene UART.

## Conexión y PuTTY

Hace falta un puerto COM que esté conectado físicamente a USART2. El ST-Link/V2
común con SWD no transporta UART automáticamente. Usar un adaptador USB-UART con
señales TTL de 3,3 V; no conectar un puerto RS232 de niveles positivos/negativos.

| STM32 | Adaptador |
| --- | --- |
| PA2 TX | RX |
| PA3 RX | TX de 3,3 V |
| GND | GND |

La placa ya tiene alimentación: esta prueba solo necesita las tres señales de
la tabla. El adaptador no debe aplicar 5 V sobre PA3. El número de COM lo indica
Windows al conectar el adaptador; no fijamos uno inventado en el firmware.
La consulta de puertos COM durante esta implementación no devolvió ninguno
presente. No se validó cableado ni comunicación física.

En PuTTY: Connection type Serial; Serial line COM que corresponda; Speed 9600.
Connection/Serial:8 bits, parity None, stop 1, flow control None.
Terminal: Local echo Force on y Local line editing Force on. Esto permite
editar localmente y enviar la línea completa al pulsar Enter; el timeout del
parser no obliga a escribir cada tecla en menos de 1 segundo. Solo una aplicación
puede abrir el mismo COM a la vez. Abrir PuTTY antes de reset para ver el banner;
si se pierde el banner se puede verificar la conexión con PING.

Refrescar CubeIDE y compilar sin Generate Code; cargar ELF/símbolos y reset/F8
como en README. El agente no programó, pausó ni reinició la placa en esta etapa.

## Comandos del ensayo

ASCII, sensibles a mayúsculas, máximo 63 caracteres sin fin de línea. Acepta
CR, LF o CRLF; las líneas vacías se ignoran. Las respuestas terminan CRLF.

| Enviar y Enter | Respuesta |
| --- | --- |
| PING | PONG |
| ECO hola | ECO hola |
| ESTADO | ESTADO cfg=0 sensor=0 mm=135 valida=1 tiene=1 (ejemplo) |
| CONFIG 42 | OK CONFIG 42 |
| CONFIG 101 o CONFIG -1 | ERR CONFIG; conserva configuración anterior |
| Cualquier otro comando | ERR COMANDO |

CONFIG admite solo dígitos y valor 0..100. No se aceptan espacios adicionales.
ESTADO muestra cfg de ensayo; sensor es el enum us015_status_t (0 OK, 4 SIN_ECO,
5 ECO_INCOMPLETO, 6 ECHO_ALTO,7 RANGO, 8 CAPTURA; 1 PARAM, 2 STATE, 3 OCUPADO).
valida corresponde al último intento; tiene dice si hay alguna lectura válida.
mm conserva la última válida, aunque valida=0. No interpretar mm=0 con tiene=0
como distancia medida.

Cada 3 s se espera TEST MEDICION n=... mm=... us=... o TEST SENSOR ERROR SIN_ECO,
ECHO_ALTO, RANGO, etc. Una pulsación estable informa TEST BOTON número.
El LED conserva su secuencia fija y no depende todavía del valor configurado.

Una línea con caracteres de control o no ASCII da ERR CARACTER y se descarta
hasta fin de línea. Más de 63 caracteres da ERR LARGA. Si una línea parcial
deja de recibir bytes durante 1000 ms, da ERR INCOMPLETA y descarta su resto hasta
fin de línea. El timeout se mide cuando la tarea consume bytes; no se usa como
medición de tiempos eléctricos. Pérdida por cola RX llena/error UART marca
discontinuidad: ERR PERDIDA_RX y descarte hasta fin de línea. Esto puede
descartar también el primer comando posterior al corte si se perdió el delimitador.
Se prioriza no ejecutar comandos reconstruidos con bytes faltantes.

Errores PE/FE/NE/ORE afectan RX: se descarta el byte con error, se rearma y no
se aborta una TX sana. Si falla el rearme, la tarea lo reintenta cada vuelta,
con espera RTOS. Los envíos perdidos o con timeout no tienen ACK ni reenvío
automático: todavía no hay protocolo de entrega garantizada.

## Matriz física pendiente

1. PING/ECO y mensajes numerados sin caracteres corruptos.
2. CONFIG 42, ESTADO; rechazar 101, -1, texto y verificar cfg sigue42.
3. Abrir/cerrar slider mientras llegan mensajes y enviar PING; observar error
   del sensor y recuperación sin dejar de parpadear el LED ni recibir comandos.
4. Pulsación mantenida: un TEST BOTON por pulsación, sin autorrepetición.
5. Pegar varias líneas y luego una de más de 63 caracteres; comprobar recuperación
   con PING. Saturación extrema puede descartar respuestas: registrar contadores.
6. Con un emisor que permita envío parcial: PING sin Enter, esperar más de 1 s,
   enviar fin de línea; se rechaza. La siguiente línea completa funciona.
7. Desconectar y reconectar el adaptador: puede cambiar el COM; reabrir PuTTY,
   enviar fin de línea para sincronizar y luego PING. Sin afirmar que quitar
   un cable detecta por sí mismo desconexión remota en UART.
8. Dejar correr 10 min, registrar app_rtos_error=0, uart_diag y app_uart_prueba,
   app_heap_libre_tras_init_bytes, mínimo de heap y pilas. Márgenes reales pendientes.

uart_diag informa encoladas/cola_llena/enviadas/fallos_tx, bytes_rx,
descartados_rx/errores_rx/fallos_rearme_rx y pila_tx_libre_min_palabras.
app_uart_prueba informa comandos_ok, errores_linea/comando, fallos_envio,
eventos_descartados, flags de inicio/RX, pila_libre_min_palabras y
heap_libre_min_bytes. Una palabra de pila son 4 bytes. Son diagnósticos, no IPC.

## Evidencia de software

Pruebas ARM del C real con dependencias simuladas: driver 126, port 45, parser 214
(385 checks). Incluyen la tarea TX real, inicio fallido, fin correcto/error,
timeout, avisos duplicados/inactivos y limpieza entre transacciones; copia y
cola llena; RX con pérdida/error, recuperación y presupuesto incluyendo mutex;
CR/LF/CRLF, longitud límite, caracteres, timeout y wrap, CONFIG inválido y 100 líneas.
No se simulan NVIC real, velocidades eléctricas ni ejecución concurrente del
scheduler: la prueba simultánea en placa sigue pendiente. Regresiones sensor 38+57
y botón 50+15 pasaron. Los 7 modos pasaron -Wall -Wextra -Werror -fsyntax-only.

Heap FreeRTOS ampliado8192 -> 12288 bytes, coherente entre IOC y FreeRTOSConfig,
por las dos tareas, colas y buffers nuevos. Incluido dentro de bss, no sumarlo
dos veces al calcular RAM. Linker conservado64 KB Flash / 20 KB RAM. La compilación
comprueba que entra; los mínimos de heap/pilas deben registrarse en hardware.

Build de la etapa UART, previo al ajuste HSI de 08-arranque-hsi.md: 0 errores y 0 warnings. text=38728, data=192,
bss=15760 bytes; bss incluye el pool de heap RTOS de 12288 bytes. El linker
conserva además sus reservas de heap C y stack. No se midió consumo dinámico
real ni pila en placa en esta etapa.
