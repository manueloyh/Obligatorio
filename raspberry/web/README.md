# Nodo: panel del obligatorio 2

Código mantenido en **manueloyh/Obligatorio**, carpeta `raspberry/web`.
Importado el 10/11/2026 desde obligatorio-2@548f31c; ese repositorio anterior
queda como antecedente. Para sincronizar, usar el repositorio raíz Obligatorio
y su SINCRONIZAR.md. El contexto vigente está en `../../docs/tareas/web-obl2.md`.

Panel local de mediciones STM32 para Raspberry Pi, rediseñado según la letra
aportada el05/11/2026. Estado, medición nueva, historial paginado, CSV y
configuración con estado guardado/aplicado. Interfaz sin dependencias web externas.

## Probar sin hardware

En Windows, doble clic en **ver_demo.bat**. Abre la demo en el navegador y
deja su consola abierta; Ctrl+C en esa consola detiene el servidor. Si el
navegador se abre antes de que termine de arrancar, refrescar la página.
El launcher usa Python instalado o, si existe, el runtime local de Codex.

Desde `raspberry/web`, con Python 3.9 o posterior:

```sh
python3 server.py
```

Abrir http://127.0.0.1:8080. La cabecera siempre identifica los datos simulados.
Para verlo desde otra computadora de la red de laboratorio:

```sh
python3 server.py --mode demo --host 0.0.0.0 --port 8080
```

Luego abrir http://IP-DE-LA-RASPBERRY:8080. La demo usa
`data/demo-v2.sqlite3`, separado del SQLite anterior. No usa UART ni MariaDB.
Los casos de prueba se eligen al final de la pantalla. La demo arranca con
24registros ficticios sólo en una base vacía y agrega una medida W al pulsar;
no genera tráfico ni mediciones periódicas de fondo.

## Conectar al gestor del equipo

```sh
python3 server.py --mode gestor --socket /run/obligatorio2/gestor.sock --host 0.0.0.0 --port 8080
```

El [gestor separado](../servicio/README.md) ya sirve historial paginado, CSV
y estado desconectado desde MariaDB. Para probar ambos como el usuario pi,
desde la raíz del repositorio, abrir dos terminales en la Raspberry:

```sh
# Terminal 1
install -d -m 700 ~/obligatorio2/socket
python3 raspberry/servicio/gestor.py --socket ~/obligatorio2/socket/gestor.sock
```

```sh
# Terminal 2 (desde la raíz del repo)
python3 raspberry/web/server.py --mode gestor --socket ~/obligatorio2/socket/gestor.sock --host 0.0.0.0 --port 8080
```

Requiere MariaDB, la tabla adquisiciones y python3-pymysql. Abrir la IP de la
Raspberry en el puerto 8080 desde la red privada de laboratorio. La web no abre
UART ni MariaDB. Si el gestor no está disponible, informa el error sin activar
demo. Usar el mismo socket en ambos procesos; el path bajo /run requiere preparar
el directorio y sus permisos aparte. No publicar el panel en Internet.

Las funciones remotas MEASURE, REQ/RSP y BOOT requieren también la ampliación
STM32 del contrato. No basta actualizar esta web para tenerlas funcionando.
La restauración de umbrales tras apagado depende de MariaDB, gestor y firmware;
la web diferencia lo guardado, aplicado y pendiente, sin prometerla por sí sola.

## Interfaz

- Estado consulta información actual sin disparar una adquisición.
- Medir ahora solicita una adquisición nueva y distingue error de sensor de
  error de comunicación o de almacenamiento.
- Historial con fechas de Uruguay, segundos,100filas por página y descarga
  CSV completa transmitida por partes. Los errores tienen distancia vacía.
- Configuración guarda U1/U2 juntos y muestra deseada/aplicada/pendiente.
- Sin refresco automático. No se leen niveles físicos del LED o del botón
  que el protocolo no informa. Se muestran frecuencia lógica y origen P/B/W.

## Archivos y compatibilidad

`server.py` conserva el prototipo previo y sus bancos, pero al ejecutarlo inicia
la web nueva de `web_gateway.py` y `web/`. `web_demo.py` es sólo un doble para
verificar la interfaz. Los archivos anteriores de `static/` se conservan como
referencia; el punto de entrada nuevo no los sirve ni utiliza sus rutas antiguas.
Las instrucciones antiguas con --serial ya no corresponden a este arranque.
No se borra `data/panel.sqlite3`, no se importan datos reales a la demo y no se
realiza migración de esa base a MariaDB. Los documentos de octubre describen
el prototipo y deben consultarse como historia, no como instrucciones vigentes.

## Verificación

```sh
python3 -m unittest discover -s tests -v
python3 -m py_compile server.py web_gateway.py web_demo.py
node --check web/app.js
node tests/test_web_model.mjs
```

16tests Python y9checks JS pasaron localmente. Pruebas con datos simulados y
socket doble; no acreditan UART, MariaDB, hardware ni arranque real tras apagón.
No se afirma que GitHub Actions haya ejecutado el cambio todavía.

[Requisitos, decisiones y límites](docs/redisenio-requisitos.md).
[Contexto de esta tarea](docs/tareas/web-letra-obl2.md).
[Contrato del equipo](https://github.com/manueloyh/Obligatorio/blob/9bb06b0/docs/obligatorio2-contratos.md).

El [instalador de arranque automático](../../docs/tareas/arranque-automatico.md)
habilita MariaDB, el gestor UART y el panel web. La web usa el socket
`/run/obligatorio2/gestor.sock`.
Su ruta de ejemplo es /home/pi/Obligatorio/raspberry/web en el checkout unificado.
Adaptar usuario/rutas y permisos, comprobar manualmente y después coordinar su
instalación con quien opera la Raspberry. No se instaló ni reinició ningún servicio.

Codex asistió en lectura de letra/contrato, código, documentación y pruebas.
Hallmark orientó diseño y revisión estática. El equipo debe revisar y poder
defender el resultado; las pruebas físicas siguen siendo evidencia independiente.
