# Guardado de tramas en MariaDB

Rama: codex/raspi-guardar-tramas. Fecha: 04/11/2026.
Responsable de implementación: integrante que continúa este chat, asistido por Codex.
Revisor: otro integrante, todavía sin asignar.

Objetivo: incorporar al repo la primera prueba manual del receptor Python,
esquema SQL reproducible y guía de transferencia/ejecución en Raspberry.
No cambia firmware ni añade UART, web o persistencia de configuración STM32.

Contratos: MEAS,id,mm,P/B y ERR,SENSOR,id,codigo,P/B del protocolo actual.
Tabla adquisiciones ya probada por el usuario; fecha UTC al completar línea,
resultado 0 con distancia válida y error 1..8 con NULL. ID STM32 no es único.
W está reservado en SQL pero no se admite como trama hasta extender el firmware.
Sin credenciales en código; getpass y socket local para embebidos@localhost.

Archivos: raspberry/guardar_tramas.py, raspberry/sql/001_adquisiciones.sql,
raspberry/README.md, tests/raspberry/test_guardar_tramas.py y este contexto.
El esquema es la versión inicial acordada, no debe reaplicarse sobre tabla existente.

Validación local ejecutada: cinco tests unittest correctos; incluyen formatos,
limites/rechazos, parámetros SQL, commit y rollback mediante dobles.
Comando: python -m unittest discover -s tests/raspberry -v.
No hay conexión desde Codex a MariaDB ni evidencia nueva de UART/hardware.
Próximo paso: usuario instala python3-pymysql, copia el script y prueba dos tramas;
registrar salida, filas consultadas e IDs de prueba para limpieza selectiva.
Revisar por PR antes de integrar; esta tarea no autoriza publicar automáticamente.
