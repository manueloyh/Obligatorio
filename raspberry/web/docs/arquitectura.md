# Arquitectura provisional

## Responsabilidades

```text
STM32 <---- UART ----> Device (un hilo)
                         |        ^
             mediciones  |        | cola de comandos
                         v        |
                      SQLite     HTTP handlers <----> Navegador
                         ^        |
                         +--------+ consultas historicas
```

`server.py` contiene las capas en un archivo para que el prototipo sea fácil
de ejecutar. No exige que una versión final conserve esa distribución física.

| Componente | Ejecuta | Espera | Entrega |
| --- | --- | --- | --- |
| Store | En el hilo llamador | SQLite, con timeout 5 s | Filas, conteos y auditoría |
| Device.run_serial | Único hilo UART | Bytes, cola de comandos y plazos | Estado y mediciones persistidas |
| Device.run_demo | Hilo alternativo, sólo demo | Próxima lectura y comandos | Datos simulados identificados |
| Handler | Hilos de ThreadingHTTPServer | Consultas SQLite o confirmación Device | JSON, CSV y archivos estáticos |
| app.js | Navegador | Fetch y acciones del usuario | Estado, gráfica, formularios y avisos |

## Datos y propiedad

Device conserva un diccionario de estado protegido por lock. Cada consulta
HTTP recibe una copia; los handlers no operan directamente sobre el puerto.
Las mediciones MEAS y errores de sensor se guardan como filas independientes.
STATUS no se convierte en otra medición, para evitar duplicar el historial.

Cada operación de Store abre y cierra su propia conexión SQLite. Se usa WAL,
transacciones y parámetros SQL; los hilos no comparten conexiones. No se
mantiene una transacción mientras se espera una respuesta UART.

`readings`: row_id, received_at UTC, device_id, mm nullable, origin P/B,
error nullable y mode demo/serial. Un error no inventa mm=0. row_id es la
clave propia porque device_id puede repetirse tras reset o wrap.

`configurations`: hora UTC, umbrales y modo de ACK recibidos. Es auditoría;
no restaura automáticamente los umbrales después de un reset del STM32.

## Consulta y configuración

El navegador consulta estado y últimos 120 segundos cada 3 s. Ambas peticiones
se resuelven independientemente: un fallo de historial no declara la placa
desconectada. La ventana y eje de gráfica usan la hora del servidor. El
historial manual acepta fechas absolutas y las muestra en hora local del cliente.

El hilo UART consulta GET_STATUS al conectar y periódicamente. El botón web
solicita otra consulta. Sólo hay un comando pendiente en el cable. Mientras
lo espera, procesa MEAS y ERR,SENSOR intercalados. Reconoce la respuesta por
tipo; para SET_THRESH también compara los umbrales confirmados con los pedidos.

La cola de solicitudes tiene ocho lugares. Las solicitudes tienen vencimiento
y la web espera hasta 4 s. Al vencer una solicitud enviada puede haber cambio
sin confirmación: no se informa éxito, se consulta estado antes de repetir.
El protocolo no tiene IDs de transacción y conserva esa limitación.

## Fallos y arranque

La desconexión UART provoca reintentos cada 1 s y mensaje de error; no cambia
a demo. Se considera enlace reciente si hubo una trama reconocida en 12 s.
Los valores conservados se marcan como potencialmente desactualizados.

systemd inicia el proceso y lo reinicia si termina con error. El mismo proceso
sirve archivos, API, adquisición y persistencia. SQLite no necesita un daemon
separado. El ejemplo debe adaptarse a la ruta real de instalación y puerto.

La disponibilidad del servicio no garantiza entrega sin pérdidas. La Pi
apagada no recibe medidas y el STM32 actual no conserva un backlog remoto.
