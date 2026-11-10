# Gestor Raspberry: primera etapa

09/11/2026. Se implementó el protocolo puro en `protocolo.py`, según
`docs/obligatorio2-contratos.md`. No es todavía un servicio ejecutable: no crea
hilos, abre UART, accede a MariaDB ni atiende el socket de la web.
El firmware base todavía no produce RSP/BOOT ni acepta REQ.

## Quién ejecuta y qué entrega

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

## Verificación y próximo paso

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
