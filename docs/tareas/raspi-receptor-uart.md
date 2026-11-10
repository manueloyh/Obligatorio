# Recepción directa STM32 a Raspberry

Rama: codex/raspi-receptor-uart. Fecha: 04/11/2026.
Responsable: usuario de este chat asistido por Codex; revisor por asignar.
Objetivo: telemetría actual P/B sobre /dev/serial0 a 9600/8N1, sin comandos.

Usuario confirmó prueba manual Python/MariaDB: dos filas insertadas y trama inválida
rechazada, luego filas consultadas. Limpieza por IDs indicada; aún sin confirmación.
Equipo informado: Raspberry Pi 2 Model B Rev 1.1, serial0 -> ttyAMA0, usuario pi en
dialout. Se conectará directo PA2 TX -> pin10 RX, PA3 RX <- pin8 TX, GND pin6.
No hay confirmación todavía de consola serial desactivada ni recepción física.

recibir_uart.py reutiliza interpretar/guardar. Principal lee bytes y encuadra LF;
trabajador posee conexión SQL y consume cola de 256. Timestamp UTC al completar LF.
Inicio descarta hasta primer LF; daño/longitud >95/pausa parcial >=1s descartan
hasta LF. El protocolo STM32 actual sólo emite LF. No agrega soporte CRLF de salida.
Cola llena descarta y registra pérdida, SQL falla detiene sin reintento. Ctrl+C
drena cola si DB funciona. Cola sólo RAM, sin durabilidad ante apagado.
Sin socket, web, comando remoto, reconexión automática ni soporte REQ/RSP/W.
No modificar los contratos futuros para declarar completo este primer receptor.

Ver pruebas y pasos en raspberry/README.md. Próximo paso: usuario copia ambos
scripts e instala pyserial, verifica UART liberada y ejecuta; registrar salida real,
filas nuevas por origen y recuperación tras ausencia de eco. No cargar firmware.

Verificación local ejecutada: 13 tests unittest correctos (5 de guardado manual
y 8 de receptor/encuadre/cola/SQL simulado). git diff --check sin errores.
Sin prueba física nueva. Cambios locales sin commit ni publicación.
