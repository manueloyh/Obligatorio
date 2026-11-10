# Socket del gestor Raspberry

Rama codex/raspi-socket-gestor. Primera etapa sin hardware: historial
paginado, CSV y estado desconectado mediante JSON v1 y MariaDB. Guía en
raspberry/servicio/README.md. El trabajo local anterior del receptor UART
se conserva. Pendiente probar en Raspberry con MariaDB real, integrar la
web y extender el gestor a UART, configuración y concurrencia de clientes.

Integración local con codex/raspi-web-gestor (5f3aef8): gateway HTTP real y
gestor se prueban juntos con MariaDB simulada y sockets reales; CI Linux usa
AF_UNIX y Windows sin AF_UNIX usa un adaptador TCP de prueba. Operaciones UART
siguen pendientes. El protocolo UART de la rama web queda disponible aparte
en protocolo.py; el gestor de historial aún no lo usa.
