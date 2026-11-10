# Nodo · panel provisional para Raspberry Pi y STM32

Panel local para el Obligatorio 2, compatible con el protocolo de la rama
`docs/arquitectura-funcionamiento-protocolo`, commit `99f67c9`.
No modifica ni carga firmware STM32.

En este repositorio la aplicación está en la raíz. La carpeta raspi-panel
corresponde al paquete original de instalación. Si clonás con otro nombre,
usá esa ruta al ejecutar y al editar el servicio systemd. No cambies la ruta
de la base sin conservar los datos previos.

## 1. Probar sin hardware

Copiar la carpeta `raspi-panel` a `/home/pi/raspi-panel` y ejecutar en PuTTY:

```bash
cd /home/pi/raspi-panel
python3 server.py
```

Abrir desde la laptop: **http://172.20.16.33:8080**.
La Raspberry debe seguir conectada por Ethernet y conservar esa IP.
Detener con Ctrl+C. El modo demo no requiere paquetes adicionales.

El simulador genera una medida cada 3 s y algunos errores. En una base nueva
precarga 60 lecturas SIMULADAS para explorar la gráfica y el historial.
La cabecera indica DEMO. Los cambios de umbrales sólo afectan al simulador.
Los registros demo y los seriales se mantienen separados por campo `mode`;
la web muestra sólo los del modo en ejecución. El archivo de base de datos
es `data/panel.sqlite3`; no requiere Internet ni una base externa.
Las fuentes de Google son opcionales: sin Internet se usan fuentes del sistema.

## 2. Conectar con STM32

Instalar el único paquete adicional necesario para UART:

```bash
sudo apt install python3-serial
```

### Opción A: conservar el puente ESP8266 del obligatorio 1

Conectar el USB del ESP8266 a la Raspberry, manteniendo su sketch de puente
y el cableado existente ESP ↔ STM32. Identificar el puerto:

```bash
ls -l /dev/serial/by-id/
```

Usar preferentemente la ruta estable mostrada por ese comando. Ejemplo:

```bash
python3 server.py --serial /dev/ttyUSB0 --baud 115200
```

El USB del puente es 115200; el tramo ESP ↔ STM32 sigue a 9600.
Los banners `[ESP] ...` se ignoran y cuentan como líneas no reconocidas.
Cerrar otros monitores seriales que usen el mismo puerto.

### Opción B: UART directa por GPIO

Con ambas placas apagadas, señales TTL de 3,3 V:

| Raspberry | STM32 |
| --- | --- |
| GPIO14 TX, pin físico 8 | PA3 RX |
| GPIO15 RX, pin físico 10 | PA2 TX |
| GND, pin físico 6 | GND |

Alimentar las placas por sus fuentes habituales y revisar el montaje antes
de unirlas. No conectar señales de 5 V ni unir alimentaciones por inferencia.
Desconectar el transmisor del puente ESP de PA3 si se cambia a UART directa.

En `sudo raspi-config`, habilitar el hardware serial y DESHABILITAR la consola
de login por serial. Reiniciar si la herramienta lo pide. SSH sigue por Ethernet.

```bash
python3 server.py --serial /dev/serial0 --baud 9600
```

El servidor vuelve a intentar abrir la UART si se desconecta. Consulta
GET_STATUS automáticamente cada unos 3 s y también desde el botón de la web.
Si no recibe una respuesta en el plazo, informa error y reconecta. No cambia
automáticamente a demo cuando falla el hardware.

## 3. Qué permite

- Ver última distancia válida, su antigüedad, último intento, frecuencia lógica
  ordenada al LED y umbrales confirmados. El estado real se obtiene de STATUS;
  la llegada de MEAS no sustituye una consulta de estado.
- Guardar cada MEAS y ERR,SENSOR con hora de recepción UTC en SQLite.
- Consultar historial desde/hasta (controles en hora local de la laptop).
- Exportar CSV con fechas UTC.
- Aplicar SET_THRESH y esperar ACK antes de mostrar éxito.

Un único hilo es propietario de UART; el servidor HTTP le entrega comandos
por cola. Distingue telemetría y respuestas aunque lleguen intercaladas.
Valida tipos, campos y rangos; no guarda como medida una trama inválida.
No convierte errores de sensor en distancias de cero.

## 4. Arranque automático

Primero verificar manualmente el modo real. Editar `raspi-panel.service` si
cambia usuario, carpeta, puerto o baudios. El ejemplo usa usuario `pi`,
carpeta `/home/pi/raspi-panel`, UART directa `/dev/serial0` a 9600.
Para ESP USB, cambiar `ExecStart` a la ruta estable del USB y 115200.
Para arrancar sólo la demo, quitar `--serial /dev/serial0 --baud 9600`.

```bash
sudo cp raspi-panel.service /etc/systemd/system/
sudo systemctl daemon-reload
sudo systemctl enable --now raspi-panel
sudo systemctl status raspi-panel
```

Cerrar el proceso manual antes de iniciar el servicio, para liberar el puerto 8080.
Para registros y diagnóstico:

```bash
journalctl -u raspi-panel -n 50 --no-pager
```

Después de preparar el servicio, reiniciar la Pi y verificar la web desde
la laptop SIN iniciar sesión en SSH. Comprobar que guarda una lectura nueva
y que conserva el historial anterior. Se necesita alimentación y enlace de red.

Para parar y deshabilitar el arranque:

```bash
sudo systemctl disable --now raspi-panel
```

## 5. API provisional

| Método y ruta | Función |
| --- | --- |
| GET /api/status | Copia de estado mantenida por el proceso; incluye modo y conexión |
| POST /api/status/refresh | Envía GET_STATUS y espera STATUS; cuerpo `{}` |
| GET /api/history?desde=...&hasta=... | Intervalo inclusivo, fechas ISO 8601 con zona; 500 más recientes |
| GET /api/history?seconds=120 | Últimos 120 segundos según el reloj de la Raspberry; no combinar con desde/hasta |
| GET /api/export?desde=...&hasta=... | CSV, hasta 10.000 más recientes |
| POST /api/config | JSON `{"u1":400,"u2":800}`, espera ACK |

Los POST requieren `Content-Type: application/json`.
La actualización automática y la gráfica usan el reloj de la Raspberry para
no fallar si la laptop tiene otra hora. El panel avisa si difieren más de un
minuto. Las fechas iniciales del buscador usan la hora del servidor y se
muestran en la zona horaria del navegador. Un fallo de historial se anuncia
por separado del estado del dispositivo.
Ejemplo en PowerShell:

```powershell
Invoke-RestMethod http://172.20.16.33:8080/api/status
Invoke-RestMethod http://172.20.16.33:8080/api/status/refresh -Method Post -ContentType 'application/json' -Body '{}'
```

## Límites del prototipo

- Para uso local en laboratorio: escucha en 0.0.0.0:8080, sin autenticación
  ni HTTPS. No exponerlo a Internet. Se puede restringir con `--host`.
- GET_STATUS devuelve el estado de Control; NO dispara una lectura nueva.
- Los umbrales del STM32 viven en RAM. No se reenvían solos tras un reinicio;
  la web vuelve a consultar los valores que efectivamente informa la placa.
- El protocolo no tiene IDs de comando. Los comandos se serializan, pero
  ante un timeout no se puede asegurar si el cambio fue aplicado. Consultar
  estado antes de repetir. ACK confirma configuración, no nivel físico del pin.
- Los IDs de medida pueden reiniciarse o desbordarse. Cada fila tiene una
  clave propia de SQLite; no se deduplican por ID del STM32.
- Hora de recepción, no hora exacta de adquisición. Configurar correctamente
  el reloj/zona de la Raspberry para consultas históricas y tras reinicios sin red.
- No es un registrador con entrega garantizada: datos no recibidos mientras
  la Pi está apagada o el enlace está caído no pueden recuperarse del STM32.
- El contador muestra filas persistidas del modo actual, no pérdidas estimadas.
- Historial web limitado a 500 filas por consulta; acotar intervalo. CSV hasta
  10.000 filas. No se implementó paginación ni rotación de la base en esta versión.
- Cambiar de demo a real requiere detener y relanzar el servidor con --serial.

Validación de hardware y arranque tras reset pendientes de realizar en la Pi
del equipo. Las comprobaciones locales no sustituyen esa prueba.
