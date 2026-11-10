# Contrato con el STM32

Referencia: [protocolo del obligatorio 1 en 99f67c9](https://github.com/manueloyh/Obligatorio/blob/99f67c9/docs/protocolo-uart.md).
Este repositorio implementa un cliente de ese protocolo; no modifica firmware.

## Transporte

- STM32 USART2: 9600/8N1, PA2 TX / PA3 RX, TTL 3,3 V y GND común.
- GPIO UART directa Raspberry: también 9600/8N1.
- Puente ESP8266: USB a 115200; enlace con STM32 sigue a 9600/8N1.
- ASCII, comandos en mayúsculas, coma como separador, terminación LF enviada
  desde el panel. Se admiten CR y LF al recibir.
- La STM32 acepta comandos de hasta 63 caracteres y un plazo entre bytes
  observado por su parser de 200 ms. Enviar cada orden completa de una vez.

## Comandos y respuestas

```text
GET_STATUS
STATUS,1,12,350,P,1800,13,4,B,200,600,250

SET_THRESH,400,800
ACK,SET_THRESH,400,800
```

STATUS lleva 11 campos después del nombre:

| Posición | Campo |
| --- | --- |
| 1 | Existe última medida válida: 0/1 |
| 2 | ID de esa válida |
| 3 | Distancia válida en mm; interpretar sólo si campo 1 es 1 |
| 4 | Origen válida P/B o - si no existe |
| 5 | Antigüedad de la válida en ms |
| 6 | ID del último intento |
| 7 | Resultado del último intento 0..8 o N si no existe |
| 8 | Origen último intento P/B o - |
| 9 y 10 | Umbrales U1 y U2 vigentes |
| 11 | Semiperíodo ordenado al LED: 0, 100, 250 o 1000 ms |

GET_STATUS consulta el estado de Control, sin adquirir una medida nueva.
No implica que una adquisición en curso haya sido incorporada al estado.

SET_THRESH requiere enteros con 20 <= U1 < U2 <= 4000. Cambia ambos juntos
y recalcula LED usando la última válida. ACK confirma configuración en RAM,
no el nivel físico instantáneo del GPIO. Tras reset se restauran 200/600.

## Telemetría espontánea

```text
MEAS,12,350,P
ERR,SENSOR,13,4,B
```

MEAS: ID de solicitud, distancia mm, origen P (periódica) o B (botón).
ERR,SENSOR: ID, código de error 1..8, origen. No contiene distancia.

| Código | Nombre |
| --- | --- |
| 0 | Correcto, usado en STATUS |
| 1 | Parámetro inválido |
| 2 | Driver no inicializado/estado inválido |
| 3 | Ocupado |
| 4 | Sin eco |
| 5 | Eco incompleto |
| 6 | ECHO alto antes del disparo |
| 7 | Rango/desborde |
| 8 | Captura inválida |

Otros errores: ERR,COMMAND, ERR,THRESH, ERR,EVENT_QUEUE, ERR,LINE_LONG,
ERR,CHAR, ERR,INCOMPLETE y ERR,RX_LOSS. Sus causas precisas están en la fuente.
Las líneas [ESP] pertenecen al puente, no a respuestas STM32.

## Límites de interpretación

Las tramas pueden intercalarse y los resultados de adquisición llegar fuera
de orden de solicitud. El panel usa STATUS como autoridad del estado actual
y guarda cada evento recibido sin usar su ID como clave única de base.

No hay identificador de arranque, hora de calendario, checksum, ACK de cada
medición, retransmisión ni ID de comando. Ante silencio o pérdida de ACK no
se puede afirmar que SET_THRESH no se ejecutó. Consultar GET_STATUS.
