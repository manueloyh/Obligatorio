# Protocolo del gestor Raspberry

Actualización 10/11/2026: trabajo guardado en 3fbf9b6 y continuado dentro de
codex/raspi-web-gestor para la consolidación pedida por el usuario. El único
repositorio activo es manueloyh/Obligatorio; la web está en raspberry/web.
El texto del 09/11 siguiente documenta el estado previo a esa consolidación.

09/11/2026. Rama `codex/raspi-protocolo-gestor`, base `main` 9bb06b0.
Responsable: usuario de este chat, asistido por Codex. Revisor pendiente de asignar.

Pedido: releer letra/estado actual y comenzar a programar. Primera etapa acotada:
protocolo UART del gestor, sin conexiones ni ejecución en hardware. No se modificó
firmware, web, contrato compartido ni SQL ya aplicado. No se hizo commit/push nuevo.

Se leyó la letra del obligatorio 2 aportada el 05/11, el reparto del equipo y el
contrato v1. Sus requisitos no autorizan por sí solos despliegue u operación de placas.
La web está en el repositorio separado obligatorio-2; su rediseño eea16a5 sigue
local en codex/web-letra-obl2. No afirmar que está integrado/publicado en main.

Archivos de producto: raspberry/servicio/__init__.py, protocolo.py y README.md.
Banco: tests/raspberry/test_protocolo_gestor.py. Documentación: este contexto,
referencia en raspberry/README.md y nota de trabajo local en CONTINUAR.md.

Contrato respetado: REQ/RSP con request_id uint32 no nulo; MEAS/ERR,SENSOR P/B
espontáneas y W correlacionada; STATUS, ACK, ERR y BOOT,2. Datos inmutables sin
dependencias externas. Sin medida es None; error sensor no se transforma en 0 mm.
Encuadre por LF/CRLF con capacidad 128 incluyendo LF, descarte hasta LF tras daño
y reinicio del fragmento al reconectar. El contador de descartes se conserva.

El parser no implementa correlación, deduplicación, timeouts, reconexión, estado
compartido ni persistencia. Estas funciones siguen pendientes del gestor. Los
IDs de adquisición no se usan para inferir reinicios. BOOT,2 es versión, no nonce.

Verificado localmente: 19 tests unittest (5 anteriores y 14 nuevos), sintaxis Python
y diff sin errores de espacios. No hubo UART, MariaDB, Raspberry ni STM32 reales.
No ejecutar una prueba física ni aplicar SQL como consecuencia de leer esta nota.

Próximo paso: receptor UART y cola acotada, con pruebas de puerto simulado; después
trabajador DB, configuración durable, coordinador de solicitudes y socket de la web.
Mantener una sola implementación del gestor y un único dueño del puerto.
