# Medición solicitada desde la web

12/11/2026. Rama local `codex/integrar-medicion-web`. Integración del trabajo
STM32 `7f3276c` sobre `main` `5eb0f4d`. Se mantiene USART2 a 4800/8N1.
El plazo de fin de TX sube a 350 ms. Una trama de 128 bytes ocupa como
máximo unos 267 ms de cable. La prueba anterior P/B e historial sigue
siendo evidencia del firmware base.

## Flujo de la prueba

El gestor con `--puerto` posee la UART en exclusiva. El hilo de UART procesa
las tramas espontáneas P/B y serializa las solicitudes correlacionadas. Un
segundo hilo guarda en MariaDB con el mismo INSERT que el receptor anterior.
La respuesta de una medición W incluye el ID de base cuando el guardado se
confirma. Un error de sensor se guarda con distancia nula. Los mensajes
tardíos o con otro ID no completan la solicitud ni crean otra fila W.
Si la base no confirma el guardado, se devuelve la adquisición con
`persisted=false` y sin ID de base.

El gestor con `--puerto` lee los umbrales deseados de MariaDB al arrancar,
después de reconectar el puerto y al recibir `BOOT,2`. Envía `SET_THRESH`,
espera el ACK correlacionado y confirma con `GET_STATUS`. Mientras se
sincroniza, no se admiten nuevas mediciones web. Un BOOT durante una
petición la invalida y el gestor vuelve a sincronizar. Sin `--puerto`,
el gestor conserva el modo de historial.

**Guardar y aplicar** confirma primero el par U1/U2 en MariaDB. El hilo UART
lo lee y lo aplica por la misma ruta de restauración. Si la STM32 no confirma
los valores a tiempo, la web recibe `CONFIG_PENDING` con `persisted=true`.
Si el commit de MariaDB falla, esa petición no programa un envío.

## Prueba en el banco

1. Importar el proyecto de esta rama en un workspace de CubeIDE separado.
   Hacer Clean y Build, cargar el ELF con el perfil OpenOCD habitual y dejar
   la CPU en ejecución. El ELF compilado con el script local está en
   `build/verificacion-final/Obligatorio.elf`.
2. Detener el receptor `recibir_uart.py` y el gestor anterior. Mantener la web
   que ya funciona en el puerto 8080 con el socket
   `$HOME/obligatorio2/socket/gestor.sock`.
3. Si se quiere probar el firmware antes de arrancar el gestor, usar en la
   Raspberry, desde PuTTY y con el puerto libre:

   ```bash
   { stty 4800 raw -echo cs8 -parenb -cstopb -crtscts min 1 time 0 <&3 &&
     printf 'REQ,100,MEASURE\n' >&3 &&
     timeout --foreground 6 cat <&3; } 3<> /dev/serial0
   ```

   Buscar `RSP,100,MEAS,...,W` o `RSP,100,ERR,SENSOR,...,W`.
   Pueden intercalarse P/B y `BOOT,2`. Esta prueba de terminal no escribe en la
   base. Esperar que vuelva el prompt antes de iniciar el gestor.
4. Desde la carpeta de la integración copiada a la Pi, arrancar el gestor.
   Aplicar antes la migración de configuración en la Raspberry.

   ```bash
   sudo mariadb obligatorio2 < raspberry/sql/002_configuracion.sql
   install -d -m 700 "$HOME/obligatorio2/socket"
   python3 -m raspberry.servicio.gestor --puerto /dev/serial0 \
     --socket "$HOME/obligatorio2/socket/gestor.sock"
   ```

   Introducir la contraseña de MariaDB de `embebidos`. Esperar el aviso
   `STM32 sincronizada a 4800/8N1`. La web ya desplegada se conecta al mismo
   socket en la siguiente consulta. Si la web está detenida, arrancarla desde
   la carpeta de la prueba de historial:

   ```bash
   cd ~/obligatorio2/obligatorio2-main-5eb0f4d
   python3 raspberry/web/server.py --mode gestor \
     --socket "$HOME/obligatorio2/socket/gestor.sock" --host 0.0.0.0 --port 8080
   ```

5. Pulsar **Medir ahora** una vez. Verificar una adquisición de origen Web,
   el ID STM32 en el log y una sola fila W en el historial y el CSV. Repetir
   con el slider abierto para confirmar la fila de error. Cerrar el slider
   y verificar que siguen llegando medidas P y B. Usar la fecha de la Pi
   en el filtro si su reloj no está sincronizado.

## Verificación local

- Build ARM completo. ELF con 41 472 bytes de código, 96 de datos y 16 096
  de BSS. El banco de inicialización midió 728 bytes libres de heap con
  kernel real y ports simulados. Falta medir el margen bajo carga en placa.
- Pasaron 2752 comprobaciones de App, 22 de inicialización, 146 del driver
  UART y 45 del port. También pasaron los checks de capas.
- Pasaron 45 tests Raspberry, 16 tests web y 9 comprobaciones del modelo web.
  La prueba del gestor cubre correlación, respuesta duplicada, pérdida de
  guardado, medición W sin eco y reinicio sin reenvío. Usa un puerto y
  MariaDB simulados.
- Una prueba local atravesó `POST /api/v1/measure`, el socket del gestor
  y la UART simulada. Respondió HTTP 200 y guardó una sola fila W.

## Evidencia en la Raspberry

El equipo confirmó el funcionamiento y descargó `mediciones(1).csv`.
Se verificaron 797 filas, incluidas cuatro mediciones web correctas
(IDs STM32 75, 76, 78 y 89), una por pulsador y registros periódicos con y
sin error. Todas las marcas llevan sufijo UTC y los registros de error
conservan la distancia vacía. La [aceptación final](../pruebas/26-aceptacion-obligatorio2.md)
registra también una medición web sin eco, su recuperación y la restauración
de los umbrales tras un corte.

El historial y la lista de mediciones recientes pasan a mostrar primero
las más nuevas. El gestor aplica el orden por fecha de recepción e ID
antes de paginar. La descarga mantiene el orden cronológico.

## Prueba de umbrales persistentes

La migración agrega una fila con los valores iniciales 200/600 mm y concede
acceso a la tabla al usuario `embebidos` de la Pi. Repetirla conserva los
umbrales ya guardados. Para verificar el resultado en el banco:

1. Con la STM32 corriendo, guardar 400/800 mm desde la web. Verificar que
   **Deseada** y **Aplicada** muestran 400/800 y el estado dice **Confirmada**.
2. Reiniciar solo la STM32. En el log del gestor esperar
   `umbrales aplicados 400/800 mm` y pulsar **Consultar configuración**.
   Deben volver los mismos valores sin pulsar **Guardar y aplicar**.
3. Reiniciar solo el gestor con el mismo comando. Volver a verificar 400/800
   en la web y una medición W. Para la prueba de corte de las dos placas,
   volver a arrancar manualmente el gestor y la web tras el encendido.
   El arranque automático de servicios se verifica por separado.

La configuración se probó con dobles para
commit exitoso y fallido, ausencia de UART, ACK que no coincide con la
consulta de estado, BOOT repetido y arranque sin BOOT. El operador confirmó
en banco la recuperación de los valores 300/600 tras reiniciar solo la
STM32 y después de apagar ambas placas.
