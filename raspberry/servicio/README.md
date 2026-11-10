# Gestor local del obligatorio 2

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
