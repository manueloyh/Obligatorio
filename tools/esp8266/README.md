# Puente serial NodeMCU ESP8266 Amica

PC/monitor serial <-> USB del NodeMCU <-> SoftwareSerial <-> USART2 de STM32.
Este sketch es una herramienta externa de prueba;
no es un driver de la STM32 ni interpreta sus comandos. No usa Wi-Fi.

## Que archivo abrir

Para comunicar el monitor serial con la STM32, abrir
`puente_uart/puente_uart.ino`, unico sketch actual del repositorio.

Si la carga muestra `could not open port` y `FileNotFoundError`, comprobar
el puerto USB antes de cambiar el codigo: la compilacion puede haber terminado
correctamente aunque Windows no tenga disponible el puerto seleccionado.
En Administrador de dispositivos, el CP210x debe aparecer sin advertencias
y con un puerto COM activo. El codigo 10 indica que el dispositivo no pudo
iniciarse. Reconectar el USB y comprobar de nuevo; si persiste, probar otro
cable de datos/puerto y revisar el controlador. No asumir que el numero COM
es el mismo en todas las PCs o despues de reconectar.

## Conexiones

| NodeMCU | STM32 Blue Pill |
| --- | --- |
| D6 / GPIO12, TX por software | PA3, RX USART2 |
| D5 / GPIO14, RX por software | PA2, TX USART2 |
| GND | GND |

Usar las etiquetas D5/D6 de la placa: D5 no es GPIO5.
NodeMCU por USB, STM32 con su alimentacion actual. No unir 5V/3V3 entre placas.
Estas señales son de 3,3 V; no aplicar TX de 5 V al NodeMCU.

## Preparacion en Arduino IDE

1. Instalar el controlador USB que corresponda al chip realmente detectado.
   Un NodeMCU Amica suele llevar CP2102, pero confirmar el ID de Windows.
   CP210x: VID_10C4/PID_EA60. CH340 suele ser VID_1A86/PID_7523.
   Si el dispositivo aparece correctamente en Puertos (COM y LPT), no hace
   falta reinstalar su controlador. Si no aparece ningun dispositivo USB al
   enchufarlo, comprobar cable de datos y puerto antes de atribuirlo al driver.
2. Preferencias -> URLs adicionales del gestor de placas:
   https://arduino.esp8266.com/stable/package_esp8266com_index.json
3. Gestor de placas: instalar **esp8266 by ESP8266 Community**. Version usada
   para esta preparacion: **3.1.2**. El paquete esp32 no sirve para ESP8266.
   SoftwareSerial viene incluido; no instalar otra copia de esa biblioteca.
4. Seleccionar **NodeMCU 1.0 (ESP-12E Module)**, CPU80MHz, Upload Speed115200
   y el puerto COM del NodeMCU.
5. Abrir puente_uart/puente_uart.ino. Verificar y luego Subir al ESP8266.
   Esta carga reemplaza el programa anterior del ESP; no programa la STM32.
6. Abrir Monitor serial: **115200 baudios**, final de linea **Nueva linea**.
   El enlace ESP-STM32 permanece a **9600/8N1**. Son dos enlaces diferentes.
   Al reiniciar ESP aparece [ESP] LISTO; no implica respuesta de la STM32.
   El ROM del ESP puede imprimir caracteres ilegibles al arrancar por usar
   otra velocidad; evaluar las lineas posteriores de este sketch.

## Ensayo del puente sin STM32 (opcional para aislar cableado)

Desconectar D5/D6 de PA2/PA3 y unir temporalmente D6 con D5 en el NodeMCU.
Enviar PING con Nueva linea: debe volver **PING**, no PONG. Esto comprueba
USB y el lazo SoftwareSerial local; no valida firmware ni UART de la STM32.
Quitar ese puente y restaurar la tabla antes del ensayo integrado.

## Aplicacion final STM32

La STM32 ejecuta siempre la aplicacion final. Con la CPU ejecutando,
Monitor Serial a115200 y Nueva línea, enviar **GET_STATUS**. Debe responder
STATUS y pueden intercalarse MEAS o ERR,SENSOR. Para configurar, enviar
**SET_THRESH,400,800**: ACK,SET_THRESH,400,800; GET_STATUS permite verificarlo.
SET_THRESH,800,400 devuelve ERR,THRESH y conserva valores. El botón solicita
una lectura adicional y el LED depende de la última distancia válida.

Ver [todos los campos y límites](../../docs/protocolo-uart.md) y la
[matriz de prueba física pendiente](../../docs/pruebas/17-integracion-uart-final.md).
PING no es comando de la aplicacion. El banner nuevo del ESP indica GET_STATUS;
un ESP con el banner viejo sigue siendo transparente y puede transportar
estos comandos sin cambiar su lógica. No atribuir al banner validación STM32.

El puente actualizado compiló el19/10 para NodeMCU1.0/core3.1.2, sin carga.
La aplicación final STM32 aún requiere ensayo integrado en placa.

No pegar rafagas largas: USB es mas rapido que el enlace9600 y no hay control
de flujo. Si solo aparece [ESP] LISTO, comprobar Running, GND y TX/RX. Sin fin
de linea, no se ejecuta el comando; puede llegar ERR,INCOMPLETE. Si aparece
[ESP] ERROR: perdida en RX, hubo desborde del puente; revisar carga y buffers.

## Alcance y fuentes

Compilar solo valida la integracion de bibliotecas y la placa seleccionada;
la prueba fisica de USB, D5/D6 y comandos queda a cargo del montaje.
El ESP transporta bytes sin interpretar el protocolo final; éste está en la
aplicación STM32 y su especificación está enlazada arriba.

- Instalacion oficial: https://arduino-esp8266.readthedocs.io/en/latest/installing.html
- UART del ESP8266: https://arduino-esp8266.readthedocs.io/en/latest/reference.html#serial
- Biblioteca incluida: https://github.com/plerup/espsoftwareserial
- CP210x oficial: https://www.silabs.com/software-and-tools/usb-to-uart-bridge-vcp-drivers
