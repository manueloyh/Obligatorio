# Arranque automático del Obligatorio 2

## Componentes

MariaDB, el gestor UART y el panel web quedan habilitados al inicio de la
Raspberry. El gestor espera a MariaDB, abre `/dev/serial0` a 4800/8N1 y
restaura los umbrales guardados. El panel usa el socket
`/run/obligatorio2/gestor.sock`. El directorio de ese socket pertenece al
servicio del gestor y systemd lo retira al detenerlo.

Ambos procesos se ejecutan como `pi`. El gestor accede al grupo `dialout`.
El instalador guarda el código en `/opt/obligatorio2` y verifica la clave
de MariaDB antes de guardarla en `/etc/obligatorio2/mariadb-password`,
con acceso de root y modo 0600. Systemd entrega la credencial al gestor.
La clave se solicita en PuTTY durante la instalación y no forma parte del
paquete, de los argumentos del proceso ni de los registros.

## Instalación en la Pi

Se parte del banco con MariaDB, las migraciones 001 y 002, `python3-serial`,
`python3-pymysql` y el firmware extendido a 4800 ya instalados.

1. Detener los procesos manuales del gestor, receptor y web. En cada
   terminal correspondiente, pulsar Ctrl+C. El instalador informa el PID
   si detecta un proceso ajeno a los servicios en la UART o en el puerto 8080.
2. Copiar el ZIP de arranque automático a `~/obligatorio2/` y extraerlo.

   ```bash
   python3 -m zipfile -e ~/obligatorio2/arranque-automatico.zip ~/obligatorio2
   sudo bash ~/obligatorio2/arranque-automatico/raspberry/systemd/instalar.sh
   ```

   Si la rama ya está clonada en la Pi, también se puede ejecutar
   `sudo bash raspberry/systemd/instalar.sh` desde la raíz del clon.

   Introducir la clave del usuario MariaDB `embebidos` cuando se solicite.
   En una reinstalación, el instalador comprueba y reutiliza la clave
   existente. Si se cambió en MariaDB, ejecutar el mismo comando con
   `--cambiar-clave`.
3. Confirmar que responde el panel en el puerto 8080 de la Pi. Antes de
   habilitar los servicios para el arranque, el instalador verifica las
   unidades con `systemd-analyze` y comprueba que el panel llega al gestor.

## Prueba de aceptación

Con el gestor y el panel funcionando, apagar la Pi ordenadamente con
`sudo poweroff`. Cortar la alimentación de ambas placas y volver a
alimentarlas. Desde Windows, abrir la web por su IP antes de iniciar otra
sesión de PuTTY. En Configuración, consultar que se apliquen los umbrales
guardados. Pulsar **Medir ahora** y verificar que aparece una sola fila W
nueva en el historial.

Para inspeccionar un fallo desde PuTTY:

```bash
sudo systemctl --no-pager status mariadb.service obligatorio2-gestor.service raspi-panel.service
sudo journalctl -b -u obligatorio2-gestor.service -u raspi-panel.service --no-pager -n 60
```

## Verificación

Pasaron 45 tests de Raspberry, incluidos la lectura de la credencial sin
prompt y el rechazo de archivos de clave inválidos. Se verificaron la
sintaxis del instalador y la coherencia de las dos unidades en la PC.
El instalador ejecuta `systemd-analyze verify` en la Pi. El operador
confirmó el funcionamiento en el banco y la recuperación en la corrida
final. Ver [registro de aceptación](../pruebas/26-aceptacion-obligatorio2.md).
