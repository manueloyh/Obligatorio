# Guardado de tramas en MariaDB

Trabajo local del gestor, 09/11/2026: [protocolo UART y pruebas](servicio/README.md).
Ese módulo prepara REQ/RSP/BOOT sin conectar hardware. El programa manual de esta
guía continúa sin cambios, admite sólo el protocolo base P/B y no es el gestor.

Primera etapa del obligatorio 2: ingresar una trama por teclado, validar sus
campos y guardarla en la tabla adquisiciones. Todavía no abre UART, no atiende
comandos ni sirve una web. No ejecutar como receptor definitivo de producción.

## Recorrido del programa

`main` espera una línea completa por terminal y toma la hora UTC de la Raspberry.
`interpretar` valida el formato actual de STM32 y devuelve ID, origen, resultado
y distancia. `guardar` ejecuta un INSERT parametrizado y confirma con commit.
Los rechazos de formato no se insertan. Un error de base intenta rollback y
termina el programa: no hay reintentos ni almacenamiento pendiente en disco.
Si se corta la conexión durante commit, el resultado puede ser incierto; revisar
la base antes de repetir manualmente para evitar duplicados.

MEAS,id,mm,P/B guarda resultado 0 y distancia de 20 a 4000 mm.
ERR,SENSOR,id,codigo,P/B guarda resultado 1 a 8 y distancia NULL.
El ID es uint32 y no es único en la base: puede repetirse tras reiniciar STM32.
STATUS, ACK y otros ERR no son adquisiciones y esta prueba los rechaza.
La tabla reserva W para una extensión futura; el parser sólo admite P/B actuales.

DATETIME no contiene zona horaria. El receptor pasa explícitamente UTC sin
información de zona al conector. Es hora de recepción de la línea, no hora exacta
de adquisición. El reloj del sistema debe estar sincronizado. En la prueba manual
el instante se toma al completar input; en UART se tomará al completar la trama.

## Preparación en Raspberry por PuTTY

Desde la terminal Linux, fuera del monitor MariaDB:

```sh
sudo apt update
sudo apt install python3-pymysql
mkdir -p ~/obligatorio2
```

Se usa el paquete de Raspbian y Python del sistema, sin pip global.
Prerequisitos: MariaDB funcionando, base obligatorio2, tabla adquisiciones y
usuario embebidos@localhost con SELECT, INSERT y UPDATE. Ya fueron creados por
el usuario en su Raspberry; no ejecutar de nuevo la creación de cuentas.
La contraseña se pide con getpass, no se guarda en el repositorio.
La conexión utiliza el socket local /run/mysqld/mysqld.sock.

Para comparar una tabla existente, entrar con `sudo mariadb obligatorio2` y usar:

```sql
SHOW CREATE TABLE adquisiciones;
```

En otra instalación donde la base exista pero la tabla todavía no, desde la raíz
del checkout en Raspberry se puede aplicar el esquema con:

```sh
sudo mariadb obligatorio2 < raspberry/sql/001_adquisiciones.sql
```

Ese script crea la tabla, no migra una existente ni crea usuarios. No contiene
DROP ni datos de ejemplo. Una vez aplicado, futuros cambios requieren otro script.

## Copiar y probar

Desde PowerShell de la laptop, en la raíz del repo, copiar el programa:

```powershell
scp ./raspberry/guardar_tramas.py pi@172.20.16.33:~/obligatorio2/
```

La IP es la Ethernet informada por el usuario; ajustarla si cambia.
SCP pide la contraseña Linux de pi. En PuTTY ejecutar:

```sh
python3 ~/obligatorio2/guardar_tramas.py
```

Ahora pide la contraseña de MariaDB de embebidos, que puede ser diferente.
Ingresar una por una estas líneas FICTICIAS:

```text
MEAS,12,350,P
ERR,SENSOR,13,4,B
MEAS,14,0,P
salir
```

Las primeras dos deben mostrar Guardado registro con sus IDs propios.
La tercera debe rechazarse sin insertarse. Cada guardado tiene commit y persiste
al cerrar el programa; un ROLLBACK posterior no retira esas filas.
Anotar los IDs impresos para distinguir datos ficticios de reales.

Consultar desde `mariadb -u embebidos -p obligatorio2`:

```sql
SELECT * FROM adquisiciones ORDER BY recibido_en DESC, id DESC LIMIT 10;
```

Para limpiar la prueba, coordinar antes con el equipo y usar la cuenta
administradora: embebidos no tiene DELETE. Consultar primero los IDs anotados y
borrar exclusivamente esos registros; no vaciar toda la tabla. No repetir la prueba
suponiendo que se deshace al salir, porque el programa confirma cada inserción.

Si falta pymysql, comprobar la instalación del paquete y usar python3 del sistema.
Access denied requiere revisar usuario/clave/permisos. Can't connect requiere
revisar `systemctl status mariadb --no-pager`. No cambiar a root en el programa.

## Verificación local

Desde la raíz del repo, sin MariaDB ni hardware:

```sh
python -m unittest discover -s tests/raspberry -v
```

Prueba formatos válidos, límites, rechazos, parámetros SQL y commit/rollback con
una conexión simulada. No acredita una inserción real en MariaDB ni recepción UART.
La prueba real debe completarla el usuario y registrarse en el contexto de tarea.

Referencia del conector: https://pymysql.readthedocs.io/en/latest/user/examples.html

Contratos futuros de integración: [interfaces v1](../docs/obligatorio2-contratos.md).
Reparto del equipo: [responsabilidades](../docs/obligatorio2-equipo.md).


## Recepción UART en Raspberry Pi

Nueva etapa: recibir_uart.py lee el protocolo P/B actual, no envía comandos.
El script manual guardar_tramas.py se conserva como dependencia y prueba aislada.
Un hilo lee UART y otro guarda con su conexión MariaDB, unidos por cola de 256.
No ejecutar otro lector sobre el mismo puerto. Todavía no es el gestor completo
REQ/RSP/socket definido en los contratos futuros.

Montaje actual aislado por 4N25: PA2 TX hacia GPIO15 RX (pin físico 10) y
GPIO14 TX (pin físico 8) hacia PA3 RX, cada sentido a través de su opto. No
unir tierras entre las placas. Ver [ensayo a 4800](../docs/pruebas/25-uart-optica-4800.md).
En sudo raspi-config, Interface Options / Serial Port: login shell NO,
hardware serial SÍ. Reiniciar si lo solicita y reconectar SSH.

En PuTTY, desde Linux:

```sh
sudo apt install python3-serial python3-pymysql
ls -l /dev/serial0
id
cat /proc/cmdline
systemctl is-active serial-getty@ttyAMA0.service
```

No debe haber console=serial0,... ni console=ttyAMA0,... en cmdline; getty debe
estar inactive o no existir. Una consola tty1 es diferente y se puede conservar.
pi debe pertenecer a dialout; ya lo informó el usuario. Si getty está activo,
revisar raspi-config antes de iniciar el receptor. No editar boot a ciegas.

Desde PowerShell de laptop, en la raíz del repo:

```powershell
scp ./raspberry/guardar_tramas.py ./raspberry/recibir_uart.py pi@172.20.16.33:~/obligatorio2/
```

En PuTTY:

```sh
python3 ~/obligatorio2/recibir_uart.py
```

Pide contraseña de embebidos. Usa /dev/serial0, 4800/8N1 y acceso exclusivo
cooperativo POSIX. Se puede indicar otro dispositivo con --puerto, sin cambiar
la velocidad. No usar los 115200 del USB del ESP anterior.
Al abrir descarta hasta el primer LF para evitar aceptar media trama: se puede
omitir la primera medición. Después debería guardar una adquisición periódica
cada unos 3s y adquisiciones B al pulsar el botón físico, con resultado o error.
No tomar la cadencia como una garantía bajo toda carga. Timestamp UTC es de lectura
del LF por Python; bytes demorados en buffers del SO pueden introducir demora.

Ctrl+C cierra RX y espera el guardado de la cola, si DB funciona. No desconectar
alimentación para parar una prueba. Desde otra sesión o al terminar, consultar:

```sh
mariadb -u embebidos -p obligatorio2
```

```sql
SELECT * FROM adquisiciones ORDER BY id DESC LIMIT 20;
```

Comprobar mm válidos, NULL con error y origen P/B. Si ya había filas, verificar
que los IDs nuevos avanzan y tienen fechas actuales. No borrar datos reales.

Límites: pausa parcial >=1s, bytes no imprimibles o longitud >95 descartan hasta LF.
STATUS/ACK/BOOT y nuevas RSP no se guardan en esta etapa y se informan como líneas
no guardadas. Sin checksum no se detecta corrupción que siga siendo sintácticamente
válida. Un silencio de 10s avisa falta de bytes, sin diagnosticar su causa física.
Un cable desconectado puede dejar el descriptor abierto sin producir excepción.
Cola llena pierde registros con aviso; error SQL detiene sin reintento automático,
y commit fallido puede ser incierto. Un apagón pierde cola RAM. No hay spool,
reconexión ni garantía de entrega: son etapas pendientes del servicio definitivo.
No confundir acceso exclusivo de pyserial con haber desactivado la consola Linux.

Referencia: https://pyserial.readthedocs.io/en/stable/pyserial_api.html
