# API HTTP provisional

Servidor: http://IP-DE-LA-PI:8080. Respuestas JSON UTF-8, sin cache.
POST exige Content-Type: application/json y cuerpo de hasta 2048 bytes.
El servidor rechaza Origin de navegador distinto del Host para los POST;
esto no sustituye autenticación. API destinada a una red local de laboratorio.

| Método | Ruta | Uso |
| --- | --- | --- |
| GET | /api/status | Copia de estado, modo, conexión, mensajes y hora del servidor |
| POST | /api/status/refresh | Cuerpo {}, encola GET_STATUS y espera STATUS |
| GET | /api/history | Historial del modo actual |
| GET | /api/export | Historial como CSV |
| POST | /api/config | Cuerpo con u1 y u2 enteros, espera ACK |

## Historial

```text
/api/history?desde=2026-10-27T18:00:00Z&hasta=2026-10-27T19:00:00Z
/api/history?seconds=120
```

Desde y hasta son inclusivos, ISO 8601 con zona horaria. Codificar los
parámetros con URLSearchParams o equivalente (especialmente el signo + de
un offset). Sin desde: desde 1970; sin hasta: hasta el reloj actual de la Pi.
Un intervalo explícito invertido responde 400.

seconds acepta un entero de 1 a 86400. Se calcula íntegramente con el reloj
de la Raspberry y no puede combinarse con desde/hasta. Se usa para el panel
en vivo, evitando fallos causados por relojes de laptop y Pi diferentes.

Respuesta: rows (filas más recientes primero), count (coincidencias totales),
total (filas de todo el modo), limit y server_time UTC. Máximo 500 filas;
acotar el rango cuando count excede limit. Export usa hasta 10.000 filas y
columnas fecha_utc,id_stm32,distancia_mm,origen,error,modo.

## Configuración

```json
{"u1":400,"u2":800}
```

No se aceptan floats, booleanos ni cadenas como números. Se exige
20 <= u1 < u2 <= 4000. Devuelve una copia de estado después de ACK, o error.
La frecuencia ordenada puede quedar momentáneamente sin confirmar hasta el
GET_STATUS siguiente. Un timeout exige consultar estado antes de repetir.

## Errores

| Código HTTP | Significado |
| --- | --- |
| 400 | Parámetros, fecha, JSON o cuerpo inválido |
| 403 | Origin no permitido en un POST |
| 404 | Ruta no encontrada |
| 415 | Content-Type no es application/json |
| 503 | Solicitud llena, vencida, sin confirmación o rechazo del dispositivo |
| 500 | Error interno de persistencia o procesamiento |

El campo error del JSON contiene el detalle disponible. Un 400 demuestra que
el servidor respondió; no equivale a caída de la interfaz de red. Un 503 no
garantiza que una configuración no haya sido aplicada por el STM32.
