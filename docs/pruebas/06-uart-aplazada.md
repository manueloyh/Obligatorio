# Historial: UART aplazada y retirada de main — 15/10/2026

Este documento describe la retirada anterior. El usuario luego autorizó retomar
UART RX/TX y eligió los comandos temporales; el estado actual está en
[07-uart-rx-tx.md](07-uart-rx-tx.md).

El usuario pidió retirar el driver UART para comprender y revisar su diseño
antes de integrarlo. La versión anterior completa, commit 0f4dff1, quedó
conservada en la rama experimental/uart-tx. No se reescribió historial.

De main se retiraron los cuatro archivos del driver/port propios, include
paths, handler USART2 y habilitación NVIC propia. Se quitaron tarea TX, cola,
semáforo de transmisión y los mensajes TEST de la aplicación del sensor.
El ensayo ya no inicializa UART ni publica fallos_serial/uart_inicializada.
Se retiraron también las pruebas específicas del código UART de main.

Se conservan el mapeo PA2/PA3 y la inicialización HAL de USART2 que ya existían
en la base antes de agregar el driver propio. Los archivos HAL del fabricante
siguen formando parte del paquete STM32. No se llama a transmisiones y no se
habilita USART2_IRQn. El vector queda con el handler débil del startup.

LED, sensor y botón mantienen sus tareas. La distancia se consulta por
app_sensor_prueba en el debugger. Conectar una pulsación a otra lectura sigue
siendo trabajo de aplicación pendiente. Driver UART, protocolo, comandos,
formatos y parámetros se retomarán con explicación y acuerdo del equipo.

Verificación tras la retirada:

- Build limpio Debug: 0 errores y 0 warnings. text=28184, data=112,
  bss=11216 bytes. Sin reutilizar objetos anteriores del driver eliminado.
- 38 comprobaciones del driver del sensor y 57 del port pasaron con dobles
  de dependencias. Las pruebas del botón ya verificadas no cambiaron.
- ELF con las tres tareas de ensayo; sin uart_enviar, uart_tx_diag, tarea_tx
  ni port_uart propios. Se conserva HAL_UART_Init como parte de la base.
- No se programó, pausó, reanudó ni reinició la placa durante esta retirada.

Para ejecutar la revisión: terminar debug anterior, refrescar y compilar,
cargar ELF y símbolos nuevos, reset y F8. La validación física de esta
versión queda pendiente. Las confirmaciones anteriores del usuario no se
atribuyen a un ensayo nuevo.
