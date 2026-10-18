# Sensor US-015: version simple para explicar y defender

Revision del 17/10/2026. Sustituye en el firmware las ampliaciones de diagnostico
y recuperacion de las etapas 12, 13 y 14. Esos documentos quedan como historial.

## Como funciona una lectura

1. La tarea toma un mutex: solo una lectura puede utilizar el sensor a la vez.
2. Respeta un intervalo minimo de 100 ms entre disparos reales.
3. Limpia la captura anterior y comprueba ECHO. Si ya esta alto, informa
   ECHO_ALTO sin emitir un nuevo TRIG.
4. TIM3 genera un solo pulso de TRIG de 50 us. TIM1 captura la subida y
   luego la bajada de ECHO; el hardware mide microsegundos.
5. La tarea espera bloqueada en una cola. La ISR entrega el ancho o el error;
   no calcula la distancia ni transmite por UART.
6. Si el resultado es valido, el driver convierte el ancho a milimetros.
   Siempre cierra la captura, limpia avisos pendientes y libera el mutex.
   Ante error no modifica la medicion de salida; otro intento puede comenzar.

El ensayo llama esta funcion cada 3 s mediante vTaskDelayUntil, con un
presupuesto total de 200 ms. La cola interna tiene un solo elemento porque
el mutex permite una unica transaccion. El timeout evita esperar para siempre
si el sensor o las interrupciones no responden. La tarea cede CPU al esperar.

## Que se retiro y por que

- Reset de TIM1/TIM3 por RCC y estado requiere_rearme: no resolvieron el
  problema observado. Un eco ausente o largo no prueba que el timer se corrompio.
- Cambio de PA6 entre salida GPIO y funcion alternativa en cada operacion:
  TIM3 vuelve a administrar TRIG con configuracion fija PWM2/OPM. Cancelar
  detiene el timer y fuerza CNT=0/fase baja mediante update.
- API us015_obtener_diagnostico, copia de registros en eventos y tres lineas
  DIAG por lectura: sirvieron durante la investigacion, pero agregaban interfaz,
  memoria y trafico. La UART conserva TEST MEDICION o TEST SENSOR ERROR.

Se mantienen los contadores de app_sensor_prueba y port_us015_diag para
inspeccion en el debugger; no se usan como comunicacion entre tareas.
Se conserva una correccion pequena: limpiar timestamps y flags incluso si
ECHO alto impide disparar, para no mostrar informacion del intento anterior.
El intervalo se llama INTERVALO_MINIMO_MS: expresa una espera, no un reset.

## Que significa desborde

TIM1 cuenta a 1 MHz de 0 a 65535: la ventana desde el inicio es 65,536 ms.
Si llega al limite sin una captura completa, se informa SIN_ECO si no hubo
subida, o RANGO si la hubo. Se descarta esa lectura: una resta con wrap podria
convertir un pulso demasiado largo en una distancia corta falsa.
No es un desbordamiento de RAM. No se cambia este limite ni el algoritmo
de captura en esta simplificacion. La duracion real de pulsos largos sigue
pendiente de medir; el ultimo registro no permite conocer su bajada.

La captura COM5 del 17/10, 12:29:05 a 12:31:04, contiene 25 lecturas aceptadas
y 15 desbordes. Tras el ultimo error hubo 15 lecturas aceptadas seguidas,
sin rearme RCC (rear=0). El usuario midio previamente ECHO fisicamente alto.
Esto respalda quitar resets especulativos, pero no identifica por si solo
la causa electrica/acustica. Las ultimas lecturas rondaban 1,9 m: hay que
compararlas con la distancia real del objeto, no solo con el estado OK.

## Comprobacion realizada y siguiente ensayo

Build Debug: 0 errores, 0 warnings; text 38872, data 192 y bss 15776 bytes.
Pruebas ARM con dobles: 72 comprobaciones del driver y 62 del port, sin fallos.
Incluyen errores consecutivos seguidos de exito, timeout total, aviso tardio,
resultado intacto ante error, wrap del tick y limpieza del diagnostico.
Los siete modos pasan -Wall -Wextra -Werror; los cuatro ports pasan el control
de capas. Son pruebas de software; no verifican ondas ni sensor real.

## Validacion en placa confirmada por el usuario

Confirmacion registrada el 18/10/2026: el usuario aclaro que el problema observado
era la superficie a la que apuntaba el sensor y que despues siguio funcionando
correctamente. Confirma el funcionamiento de la revision simplificada en placa.
La indicacion anterior de que faltaba probarla quedo desactualizada y se corrige.

La causa atribuida a la superficie y el funcionamiento posterior son evidencia
aportada por el usuario. No atribuirlos a los resets RCC retirados ni presentar
la captura anterior a la simplificacion como si fuese una captura nueva.
No se aportaron duracion exacta, medidas contra regla ni una matriz exhaustiva.

Para una caracterizacion adicional, cuando corresponda: usar una superficie
plana a distancia conocida, variar su orientacion y volver a apuntarla; registrar
lecturas y errores. Es una ampliacion del ensayo, no una confirmacion basica
pendiente de que el sensor funcione. UART, boton y LED se validan por separado.
