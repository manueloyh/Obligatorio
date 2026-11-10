# Panel web dentro del repositorio Obligatorio

Aplican las instrucciones de AGENTS.md, CONTINUAR.md y SINCRONIZAR.md de la raíz.
Desde el 10/11/2026 este panel se mantiene únicamente en manueloyh/Obligatorio,
en raspberry/web. El repositorio obligatorio-2 es un antecedente de importación;
no enviar allí cambios nuevos. Leer docs/tareas/web-obl2.md en la raíz.

- Mantener explícito el modo demo. Nunca sustituir una conexión real fallida
  por datos simulados ni representar errores/ausencia como distancia cero.
- El arranque actual usa web_gateway.py. La web no abre UART ni MariaDB:
  consume las operaciones del gestor por socket Unix. server.py/static conserva
  el prototipo anterior sólo por compatibilidad y bancos históricos.
- Conservar última válida, último intento y configuración deseada/aplicada.
  Un ACK de STM32 no acredita persistencia; distinguir persisted y pendiente.
- Fechas de API/CSV UTC; controles web en America/Montevideo, con segundos.
  No añadir polling agresivo ni volver a cargar todo el historial en RAM.
- Datos, credenciales, bases y dependencias locales quedan fuera de Git.
- Verificar Python y JavaScript desde raspberry/web, y tests/raspberry desde
  la raíz cuando cambie el gestor. No atribuir pruebas con dobles a hardware.
- No desplegar ni instalar servicios por inferencia. El archivo systemd es
  una plantilla y el gestor/firmware extendidos siguen pendientes.
