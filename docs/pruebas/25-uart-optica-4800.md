# UART aislada a 4800 baudios

11 de noviembre de 2026. Ensayo en Pi 3 B+ y STM32 con firmware base.
Dos 4N25, uno por sentido: TX alimenta el LED mediante 330 Ω hacia GND
local; el colector está a 3,3 V del lado receptor y la salida se toma del
emisor, con pull-down a la tierra del receptor. Cada lado conserva su
propia referencia. Verificar el montaje final y sus valores con el docente.
En las pruebas se ensayaron distintos pull-down; no se confirmó en este chat
el valor exacto de ambas resistencias en la corrida final.

- A 9600, la Pi recibió telemetría, pero una consulta GET_STATUS dio
  ERR,CHAR y no STATUS. El [informe de diagnóstico](https://github.com/manueloyh/Obligatorio/blob/6a877cb/docs/pruebas/25-uart-raspberry.md)
  registra errores de trama y capturas en otra rama.
- A 4800/8N1, el usuario repitió la consulta GET_STATUS en varias ejecuciones
  de probar_retorno_uart.py e informó respuestas correctas. No se registró
  un conteo exacto ni se ensayó tráfico continuo.
- El uso previsto es un comando por vez, espaciado, esperando la respuesta.
  No se requiere una ráfaga de comandos para reproducir este caso de uso.

USART2 queda a 4800 en Obligatorio.ioc. La sección USER CODE de main.c aplica
ese valor también al compilar sin regenerar. El port valida 4800/8N1.
El firmware base admite hasta 96 bytes por trama (200 ms de cable a 4800);
se conservan los 250 ms de espera TX. Antes de integrar tramas extendidas,
revisar ese plazo: 128 bytes pueden tomar unos 267 ms a esta velocidad.

Copiar a la Pi los scripts de raspberry/ y usar un solo lector de /dev/serial0.
probar_uart.py escucha; probar_retorno_uart.py manda una sola consulta; patron_uart.py
manda U para medir los flancos; recibir_uart.py guarda P/B en MariaDB. El patrón
no es un comando válido: ERR,COMMAND es esperable durante esa prueba.

Pendiente: validar P/B reales en MariaDB y el historial web en la Raspberry.
El gestor de historial no abre UART; los comandos web y la restauración de
configuración aún no están integrados. La prueba con el firmware base no
valida REQ/RSP ni BOOT.
