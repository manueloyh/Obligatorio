# Lectura del código del Obligatorio 2

Rama codex/legibilidad-obligatorio2. Cambios de formato y comentarios para
seguir el camino de un comando sin modificar el comportamiento.

1. raspberry/web/web_gateway.py: adapta HTTP al socket Unix y conserva el lector
   abierto durante una descarga CSV. El identificador del socket vincula cada
   respuesta con su solicitud.
2. raspberry/servicio/gestor.py: decide cuándo una configuración quedó guardada
   en MariaDB y cuándo está confirmada en la STM32.
3. raspberry/servicio/uart_vivo.py: un hilo posee el puerto; otro escribe en
   MariaDB. Las colas separan la espera del comando de la escritura. P/B llegan
   espontáneamente; W completa la respuesta tras el intento de guardado.
4. Proyecto/App/Src/app_integracion.c: RX encuadra, Control coordina W con
   Periódica y TX transmite. Reintentar el envío de la respuesta no vuelve
   a disparar el sensor.

Mantener nombres de mensajes, tiempos y contratos. No editar código generado
ni dependencias externas para unificar estilo. Preferir comentarios que expliquen
propiedad, esperas y qué pasa ante un fallo.
