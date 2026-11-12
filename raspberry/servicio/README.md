# Gestor local del obligatorio 2

Para el [arranque automático](../../docs/tareas/arranque-automatico.md),
el instalador configura los servicios y entrega la clave al gestor mediante
la credencial de systemd. La ejecución manual sigue pidiéndola por consola.

El [gestor con UART](../../docs/tareas/integrar-medicion-web.md) requiere el
firmware extendido a 4800 y la migración `002_configuracion.sql` en MariaDB.
Se inicia con `--puerto /dev/serial0`. La guía cubre las filas W y la
aplicación y restauración de umbrales. Sin `--puerto` se mantiene el modo
de historial descrito abajo.

Primera implementación de la interfaz JSON por socket Unix. history y
export_history consultan la tabla adquisiciones de MariaDB. El estado informa
conectado=false sin acceso a placa, con configuracion=null hasta integrar la
tabla de configuración. measure responde SERIAL_OFFLINE; get_config y set_config
responden CONFIG_PENDING. No abre UART ni cambia la base. El receptor UART
actual puede seguir guardando datos en paralelo como proceso independiente.

En la Raspberry con MariaDB y python3-pymysql, copiar gestor.py y ejecutar como
pi (no root). Para la prueba en una sola cuenta:

```sh
install -d -m 700 ~/obligatorio2/socket
python3 gestor.py --socket ~/obligatorio2/socket/gestor.sock
```

Pide la contraseña de embebidos. El socket tiene permisos 0660; el directorio
privado limita el acceso a pi. Para desplegar con cuentas separadas, configurar
un directorio de ejecución /run/obligatorio2 con grupo compartido, tal como indica
el contrato. No abrir el directorio a escritura del cliente. Si la ruta ya existe,
el gestor se niega a reemplazarla; verificar primero que no haya otro gestor activo.

Desde otra terminal de la Raspberry, un cliente mínimo:

```python
import json
import socket
from pathlib import Path

ruta = Path.home() / "obligatorio2/socket/gestor.sock"
peticion = dict(v=1, request_id="prueba-1", op="history", args={
    "desde": "2026-11-04T00:00:00Z", "hasta": "2026-11-10T23:59:59Z",
    "limit": 10, "offset": 0,
})
with socket.socket(socket.AF_UNIX) as cliente:
    cliente.settimeout(8)
    cliente.connect(str(ruta))
    cliente.sendall((json.dumps(peticion) + "\n").encode())
    with cliente.makefile("rb") as entrada:
        print(json.loads(entrada.readline()))
```

Ajustar el rango a la fecha UTC de las filas guardadas. Una respuesta items=[]
es válida si no hay registros en el intervalo. Para exportar, usar
export_history con sólo desde y hasta: leer una línea JSON y luego CSV hasta EOF
desde el mismo objeto de lectura. Un error durante el flujo cierra la conexión;
EOF por sí solo no permite distinguir CSV completo de truncado, limitación del
contrato actual. El servidor inicial atiende una operación a la vez; una
exportación lenta puede demorar otras solicitudes. No es aún el servicio final
para varios clientes ni incluye una unidad systemd.

Pruebas locales: python -B -m unittest discover -s tests/raspberry

---

## Módulo de protocolo UART

09/11/2026. Se implementó el protocolo puro en `protocolo.py`, según
`docs/obligatorio2-contratos.md`. No es todavía un servicio ejecutable: no crea
hilos, abre UART, accede a MariaDB ni atiende el socket de la web.
El firmware base todavía no produce RSP/BOOT ni acepta REQ.

### Quién ejecuta y qué entrega

El futuro lector UART llamará a `Encuadrador.alimentar(bytes)` al recibir datos.
El encuadrador conserva un fragmento acotado, espera LF y entrega líneas completas.
Acepta CRLF. Descarta una línea dañada o demasiado larga hasta el próximo LF y
cuenta `lineas_descartadas`. Al cerrar/reabrir el puerto se llama `reiniciar()`;
conserva el contador pero retira el fragmento de la conexión anterior.

`interpretar(texto)` valida una línea y devuelve un `Mensaje` inmutable. No modifica
el estado observado y no decide si una respuesta llegó tarde. La entrada para el
parser puede tener LF/CRLF final o carecer de terminador si ya la encuadró el lector.
La capacidad de recepción es 128 bytes incluyendo LF, prevista por el contrato
extendido; esto no aumenta ningún buffer del firmware actual.

| Contenido | Significado | Tratamiento pendiente del gestor |
| --- | --- | --- |
| `Adquisicion` | MEAS o ERR,SENSOR; distancia `None` ante error | Encolar para guardar una vez |
| `Estado` | Última válida, último intento, umbrales y semiperíodo | Actualizar estado observado; no insertar adquisición |
| `Umbrales` | ACK de SET_THRESH | Confirmar aplicación, no persistencia |
| `ErrorRemoto` | Error de comando o encuadre informado por STM32 | Resolver sólo la operación correspondiente, si tiene ID |
| `Arranque` | BOOT,2; versión de protocolo, no ID de reinicio | Invalidar pendientes y restaurar configuración sin duplicar trabajos |

`Mensaje.request_id` es `None` en telemetría/diagnósticos base. Sólo RSP lleva
ID de solicitud no nulo; es distinto de `Adquisicion.id_stm32`. P/B son adquisiciones
espontáneas y W sólo se admite dentro de RSP. Los dos registros de STATUS son
independientes; no se comparan sus IDs para deducir orden o reinicio. ID de
adquisición 0 es válido por wrap. Sin medición o intento se devuelve `None`.

`crear_solicitud(id, operacion, ...)` entrega bytes ASCII terminados en LF.
Valida GET_STATUS, MEASURE y SET_THRESH con 20 <= U1 < U2 <= 4000. No asigna IDs,
no transmite y no reintenta. El coordinador futuro debe impedir reutilización
de IDs y comprobar ID, tipo de respuesta, plazo y estado de restauración antes
de resolver una solicitud. Recibir un ACK por sí solo no demuestra persistencia.

Ejemplo desde Python en la raíz del repositorio, sin conectar ninguna placa:

```python
from raspberry.servicio.protocolo import Encuadrador, interpretar, crear_solicitud

rx = Encuadrador()
assert rx.alimentar(b"RSP,102,MEAS,14,") == []
for linea in rx.alimentar(b"360,W\n"):
    mensaje = interpretar(linea)
    print(mensaje.request_id, mensaje.contenido)
# 102 Adquisicion(id_stm32=14, origen='W', resultado=0, distancia_mm=360)

print(crear_solicitud(103, "SET_THRESH", 400, 800))
# b'REQ,103,SET_THRESH,400,800\n'
```

El ejemplo no envía nada. Su resultado es texto/bytes para inspeccionar.

### Verificación y próximo paso

Desde la raíz, con Python 3.9 o posterior:

```sh
python -m unittest discover -s tests/raspberry -v
```

19 tests correctos: cinco existentes del guardado manual y catorce nuevos del
protocolo. Cubren ejemplos del contrato, rangos, ausencia/errores, wrap, tamaños,
fragmentación de lecturas, recuperación tras daño y limpieza al reconectar.
Son pruebas de software; no validan UART ni MariaDB reales.

Orden propuesto para continuar:

1. Receptor UART con lectura acotada y cola de adquisiciones; conservar la hora UTC
   al completar cada línea, antes de interpretar/guardar. Probar con puerto simulado.
2. Trabajador de MariaDB y migración 002 de configuración; no bloquear RX al guardar.
3. Coordinador de solicitudes, plazos y restauración tras BOOT/reconexión.
4. Socket del contrato e integración con la web; luego ensayos en Raspberry/STM32.

No ejecutar simultáneamente dos receptores sobre el mismo puerto. El programa
manual `../guardar_tramas.py` sigue independiente y no utiliza este módulo.
