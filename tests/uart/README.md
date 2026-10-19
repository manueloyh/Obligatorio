# Pruebas UART para ARM

Requieren Python con unicorn y pyelftools, y arm-none-eabi-gcc de CubeIDE.
Ejecutar desde la raíz del repositorio:

```powershell
python tests/uart/run.py --suite driver
python tests/uart/run.py --suite port
python tests/uart/run.py --suite parser
```

Opciones: --compiler ruta/al/gcc.exe, --deps carpeta/con/dependencias/Python.
Compila en un directorio temporal, con -Wall -Wextra -Werror y ejecuta el C
real bajo Unicorn Cortex-M3. No accede al ST-Link ni programa firmware.

- driver:141 checks. Ejecuta la API real uart_procesar_tx de una trama con
  colas/semaforos/port simulados; prohíbe creación de tareas en el driver.
  Comprueba exclusión de un segundo consumidor y espera de cola vacía.
  Se prueban seis transmisiones:
  éxito, inicio fallido, timeout, callback de error y dos éxitos posteriores;
  callbacks duplicados/inactivos y limpieza de semáforo entre operaciones.
  También contrato, limpieza de init fallida, copia de buffers, cola TX llena,
  recepción ordenada, discontinuidad, cola RX llena, error/rearme, timeout
  total y wrap de tick. Llamadas de productores serializadas en el banco:
  no se afirma validación de carreras de un scheduler real.
- port:45 checks. Compila port real con HAL/registros simulados: USART2/9600/8N1,
  rechazo de DMA/modo incorrecto, prioridad 5, activación y rearme, descarte de
  bytes con error, recuperación, callbacks de otro handle ignorados, RX que
  no aborta TX y cancelación TX que no altera RX/pending compartido.
- parser:214 checks. C real y libc de ARM: comandos/respuestas, configuración
  inválida intacta, CR/LF/CRLF, longitud máxima, caracteres inválidos,
  discontinuidad, timeout y wrap, recuperación y 100 líneas consecutivas.

Estas pruebas no modelan electricidad, tiempos de UART, preempción real,
PuTTY ni el ensamblado final de tareas en placa. Ver
[etapa17](../../docs/pruebas/17-integracion-uart-final.md) para la prueba física
final pendiente. El parser de214 checks sigue siendo el de comandos temporales;
el protocolo GET_STATUS/SET_THRESH y su integración se prueban en tests/app.
