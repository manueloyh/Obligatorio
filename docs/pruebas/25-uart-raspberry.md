# Diagnóstico UART entre Raspberry Pi y STM32

**11 de noviembre de 2026.** Pruebas de banco con el firmware base y el enlace
aislado por optoacopladores. Las observaciones de la placa y de la terminal son
del ensayo del equipo. La inspección del código y del ELF se hizo en la PC.

## Resultado al cierre

- **STM32 → Raspberry** transmitió telemetría `MEAS` y errores del sensor
  legibles a 9600 baudios. También se recibieron errores del protocolo
  provocados durante las pruebas.
- **Raspberry → STM32** mostró actividad en PA3 y recepción parcial. No se
  observó una respuesta `STATUS` a `GET_STATUS` en las corridas documentadas.
- El primer error capturado dentro de la HAL en varias corridas fue
  **`errorflags = 0x02`**, correspondiente a **`USART_SR_FE`**. La USART
  registró un nivel inválido al muestrear un bit de parada.
- En las capturas de diagnóstico, **los descartes por cola llena y los
  fallos de rearme permanecieron en cero**. Queda por aislar el origen del
  error de trama y comprobar los registros de configuración en la placa.

## Montaje y configuración

| Elemento | Configuración observada o reportada |
| --- | --- |
| Raspberry Pi 3 Model B+ | GPIO14/TXD1 en pin físico 8 y GPIO15/RXD1 en pin físico 10 |
| Puerto en la Pi | `/dev/serial0 → ttyS0`. `pinctrl get 14` y `pinctrl get 15` mostraron TXD1 y RXD1. En `/proc/cmdline` se observó `console=tty1`, sin consola serial en esa línea |
| STM32 | USART2, PA2/TX y PA3/RX. Firmware local a 9600, 8 bits, sin paridad, 1 bit de parada y sin control de flujo |
| Raspberry → STM32 | GPIO14 → 330 Ω → ánodo del 4N25, cátodo a masa de la Pi. Colector a 3,3 V de la STM32. Emisor a PA3 y resistencia de emisor a masa de la STM32 |
| STM32 → Raspberry | PA2 → 330 Ω → LED del opto, con el cátodo a masa de la STM32. Colector a 3,3 V del lado receptor, emisor a GPIO15 y resistencia de 1 kΩ a masa del receptor, según el montaje informado |
| Cambio bajo prueba | En el tramo investigado se pasó de 1 kΩ a 820 Ω. Los flancos todavía se veían redondeados y no apareció `STATUS` en las pruebas posteriores. No se cuantificó el efecto del cambio con una medición antes/después a igual escala |
| Osciloscopio | Tektronix TBS 1042. Acoplamiento DC y ajuste de sonda ×10 en las capturas que muestran el menú. Cada medición usó la masa de su lado. Para repetir, medir los dos lados por separado para conservar el aislamiento |

Se reportaron aproximadamente 2,99 V en reposo al medir PA2 y PA3. El reposo
alto es compatible con la UART. Una lectura en reposo no describe la forma
de los pulsos durante un envío.

## Pruebas de terminal

Se usó PuTTY como terminal SSH de la Raspberry. Quien transmite por GPIO14
es la Raspberry. El protocolo de firmware analizado admite CR, LF y CRLF
como terminadores y caracteres ASCII imprimibles en el cuerpo de la línea.
[Protocolo UART del firmware base](../protocolo-uart.md).

| Ensayo | Resultado observado |
| --- | --- |
| Escucha inicial en la Pi | Aparecieron caracteres NUL al inicio y luego `ERR,SENSOR,1,4,P` y `MEAS,2,344,P` a `MEAS,15,353,P`. Los NUL no se reprodujeron como condición de esta prueba |
| Abrir el puerto con `echo` y `cat` sin configurar la TTY | En varios intentos no se imprimió nada. Esa prueba dependía de la configuración previa del puerto |
| Puerto en modo raw a 9600, seguido de `GET_STATUS` | Aparecieron `ERR,CHAR` y tramas `MEAS`. Agregar una pausa y una línea vacía antes del comando volvió a dar `ERR,CHAR` |
| Lazo local TX/RX de la Pi | `od -An -tc` mostró `G E T _ S T A T U S \n`. Se comprobó el texto y su terminador en la Pi durante ese ensayo |
| `PING\n` como control | `PING` es un comando deliberadamente desconocido en el firmware base. Una línea limpia daría `ERR,COMMAND`. Se vieron corridas con solo `MEAS` y una con `ERR,INCOMPLETE` |
| Tandas de 20 `GET_STATUS\n` | Se esperaron 3 s y luego se mandó una consulta por segundo. Las corridas completas mostraron solo `MEAS`. Una tanda fue interrumpida con Ctrl+C. No se observó `STATUS` |
| `GET_STATUS\n` con 30 ms entre caracteres | Una corrida mostró solo `MEAS`. En otras se observaron `ERR,RX_LOSS` o `ERR,CHAR`, incluso después de reanudar la STM. No se observó `STATUS` |
| Un solo `GET_STATUS\n` con captura antes/después | La Pi recibió `ERR,CHAR` seguido de `MEAS,511,364,P` y `MEAS,512,364,P`. Los contadores de la STM registraron 3 bytes y 3 errores adicionales |
| Prefijos sin terminador | `GE` no disparó el breakpoint. En la secuencia `GET`, `GET_`, `GET_S` y `GET_ST`, el equipo reportó el disparo al mandar `GET_ST`. El disparo también se reprodujo con `ST`. Los prefijos se usaron para observar RX y no forman líneas de comando |
| `ST` repetido para el Tek | Con tres segundos de espera y envíos separados por un segundo, el equipo volvió a informar que PA3 quedaba alto. No quedó una captura válida de la misma secuencia en los dos extremos |

Comando de referencia para una consulta única y escucha durante 8 s.

```bash
{ stty 9600 raw -echo cs8 -parenb -cstopb -crtscts min 1 time 0 <&3 &&
  printf 'GET_STATUS\n' >&3 &&
  timeout --foreground 8 cat <&3; } 3<> /dev/serial0
```

Para el control del parser se reemplaza el `printf` por `printf 'PING\n'`.
En la prueba por tandas, el lector y el emisor comparten el descriptor del
puerto. Al repetir, usar una sola sesión que lea el puerto. Si hay dudas,
comprobar con `sudo fuser -v /dev/serial0` si otro proceso lo tiene abierto.
Durante estas corridas no quedó confirmado si había otro lector.

```bash
(
  stty 9600 raw -echo cs8 -parenb -cstopb -crtscts min 1 time 0 <&3 || exit 1
  (
    sleep 3
    for i in $(seq 1 20); do
      printf 'GET_STATUS\n' >&3
      sleep 1
    done
  ) &
  timeout --foreground 25 cat <&3
  wait
) 3<> /dev/serial0
```

Envío espaciado y reproducción con dos caracteres, respectivamente.

```bash
(
  stty 9600 raw -echo cs8 -parenb -cstopb -crtscts min 1 time 0 <&3 || exit 1
  for c in G E T _ S T A T U S; do
    printf '%s' "$c" >&3
    sleep 0.03
  done
  printf '\n' >&3
  timeout --foreground 8 cat <&3
) 3<> /dev/serial0

printf 'ST' > /dev/serial0

# Repetición espaciada para armar el disparo del osciloscopio.
(sleep 3; for i in $(seq 1 10); do printf 'ST'; sleep 1; done) > /dev/serial0
```

## Formas de onda

Un bit a 9600 baudios dura aproximadamente **104,2 µs**. La consulta
`GET_STATUS\n` tiene once caracteres. En 8N1 dura **11,46 ms** sin huecos entre
bytes.

| Captura u observación | Qué se pudo ver |
| --- | --- |
| Ráfaga alternada en PA3, 250 µs/div | 4,803 kHz, unos 0,08–3,08 V y una cola visible en la bajada. Otra captura parcial marcó 4,801 kHz y unos 0,04–2,96 V. La frecuencia del patrón alternado corresponde a dos bits por período |
| Inicio desde reposo en PA3, 250 µs/div | Nivel de reposo cercano a 3,1 V y patrón compatible con la `G` de `GET_STATUS`. Se distinguen el arranque bajo y los grupos de uno y tres bits esperados. La captura solo permite evaluar visualmente el comienzo de la consulta |
| Comparación informada GPIO14/PA3, 500 µs/div | El patrón al inicio fue visualmente similar en ambas capturas. En la segunda, atribuida a PA3 por el orden del ensayo, se aprecian bajadas más redondeadas. El orden de los puntos de sonda no estaba rotulado en las fotos |
| PA2, 100 µs/div | El equipo reportó que los pulsos aislados altos y bajos duraban una división y un poco más. Eso es compatible con 9600 baudios; no hubo lectura de cursores guardada |
| Corrida con contador asociado, 1 ms/div y 2,5 ms/div | La captura amplia muestra una ráfaga de unos 11 ms. En la captura ampliada se ve un tramo alto cerca del bit de parada esperado de la `E`. La foto no da el margen exacto respecto del instante de muestreo de la USART. [1 ms/div](evidencia/25-uart-raspberry/IMG_2507.jpeg) · [2,5 ms/div](evidencia/25-uart-raspberry/IMG_2508.jpeg) |
| Pruebas finales con `ST` | El equipo reportó que PA3 permanecía alto al observarlo. No quedó registrada una captura con disparo de GPIO14 y PA3 para esa misma condición. En CubeIDE sí se observó `FE` en la secuencia de pruebas |

Las fotografías muestran tensiones y duraciones aproximadas. La secuencia de
capturas no acredita que se haya visto cada bit del intento que disparó FE.
El error en el receptor y el nivel observado en la última serie quedan
registrados como observaciones separadas.

## CubeIDE y contadores

Los valores son acumulados desde el arranque correspondiente. Para atribuir
un incremento a una orden, se toma una foto de referencia, se reanuda la CPU,
se envía una sola orden y se toma la foto siguiente.

| Corrida | `bytes_rx` | `errores_rx` | `descartados_rx` | `fallos_rearme_rx` | Observación |
| --- | ---: | ---: | ---: | ---: | --- |
| `PING` con respuesta `ERR,INCOMPLETE` | 1 | 3 | 0 | — | Solo foto posterior. El error significa que se empezó una línea y expiró el plazo de 200 ms antes de completarla |
| Corrida de acumulación | 224 | 31 | 0 | — | Sin baseline inmediatamente anterior al envío |
| Envío espaciado | 532 → 541 | 332 → 333 | 0 → 0 | — | Las dos fotos muestran +9 bytes y +1 error. No se reconstruyó el contenido de los bytes aceptados |
| Consulta única con `ERR,CHAR` | 577 → 580 | 333 → 336 | 0 → 0 | 0 → 0 | Se transmitieron once bytes. Los errores y los bytes contabilizados no son una reconstrucción del flujo byte por byte |
| Primera captura clara de `errorflags` | 2 | 0 | 0 | 0 | `errorflags = 2` antes de que el callback contabilizara el error actual |
| Envío con capturas de osciloscopio | 13 → 14 | 10 → 10 | 0 → 0 | 0 → 0 | Primera parada con `errorflags = 2` tras un byte adicional. Si la referencia corresponde al mismo envío, la `E` queda como primer candidato |
| Corridas finales con `ST` | 0 → 0 | 0 → 1 | 0 → 0 | 0 → 0 | Otra parada mostró `errorflags = 2` con el contador aún en 1. La serie no entregó bytes al driver en las fotos aportadas |

El breakpoint se ubicó dentro del bloque de error de
[`HAL_UART_IRQHandler`](../../Drivers/STM32F1xx_HAL_Driver/Src/stm32f1xx_hal_uart.c#L2350),
en la primera condición del bloque que comienza cerca de la línea 2370.
`errorflags` es local a esa función y puede verse como no disponible al
pausar en otra parte. Su máscara es la del registro `USART_SR`, distinta de
la enumeración `HAL_UART_ERROR_*` del handle.

| Bit en `errorflags` | Significado |
| --- | --- |
| `0x02` | FE, error de trama |
| `0x04` | NE, ruido detectado durante el muestreo |
| `0x08` | ORE, un nuevo byte llegó antes de que se leyera el anterior |

Para diagnosticar el envío importa la primera parada. Los bytes que sigan
llegando mientras el núcleo está detenido pueden generar errores adicionales.
Un error de trama confirmado no identifica por sí solo si el origen está en
la señal, en el muestreo o en una configuración efectiva distinta de la esperada.

## Revisión del firmware

La revisión se hizo en el checkout `codex/raspi-web-gestor` en `5f3aef8`.
Los archivos del firmware de esa revisión coinciden con los de `99f67c9`
en `Core/`, `Proyecto/`, `Drivers/`, `Obligatorio.ioc` y `.cproject`.
El ELF local de CubeIDE se inspeccionó con las herramientas ARM. El binario
inicializa USART2 a 9600 y contiene el vector de USART2, el port y los
callbacks propios de RX y error. Eso verifica el artefacto local. El
contenido de la Flash de la placa no se comparó contra el ELF.

- [Reloj y formato UART](../../Core/Src/main.c#L351). HSI a 8 MHz con APB1
  sin divisor. USART2 en 8N1, TX/RX, sin control de flujo y sobremuestreo ×16.
- [Configuración GPIO](../../Core/Src/stm32f1xx_hal_msp.c#L204). PA2 es TX.
  PA3 es una entrada sin pull interno. En el código revisado no se encontró
  otro uso de PA3 ni remapeo de USART2.
- [Vector y port](../../Core/Src/stm32f1xx_it.c#L184). El vector llama al port.
  [Recepción y rearme](../../Proyecto/Drivers/uart/Src/port_uart_driver.c#L70).
  La recepción es por interrupción de un byte. Un byte que la HAL señala con
  error se descarta y el callback de error rearma RX.
- [Contadores y secuencia](../../Proyecto/Drivers/uart/Src/uart_driver.c#L194).
  `errores_rx` incluye avisos de la HAL y fallos de rearme.
  `fallos_rearme_rx` desglosa estos últimos. `descartados_rx` corresponde
  al fallo al encolar. El siguiente byte admitido expone el hueco de secuencia.
- [Encuadre](../../Proyecto/App/Src/serial_linea.c#L10). `ERR,RX_LOSS` señala
  un hueco de secuencia. `ERR,CHAR` señala un byte fuera del conjunto admitido.
  Tras una línea dañada se descarta hasta el terminador, de modo que un
  intento puede quedar sin respuesta aunque haya habido actividad en RX.

Se ejecutó `python tests/ports/run.py` con el Python del entorno. Compilaron
los cuatro ports, incluido UART, sin depender de `main.h` ni de headers de
App. El script también verificó los pines LED, botón y ECHO contra el IOC.
La compilación aislada no ejercita la recepción de la USART en hardware.

## Cómo retomar

1. Con la STM pausada en CubeIDE, verificar la configuración real con estas
   expresiones de solo lectura.

   | Expresión | Valor esperado |
   | --- | --- |
   | `(*(volatile unsigned int *)0x40010800 >> 12) & 0xF` | `4`, PA3 como entrada flotante |
   | `*(volatile unsigned int *)0x40010004 & 0x8` | `0`, USART2 sin remapeo |
   | `huart2.Instance->BRR` | `0x341` (`833`), para 9600 con PCLK1 nominal de 8 MHz |

2. Si se quiere leer el nivel instantáneo de PA3, usar
   `*(volatile unsigned int *)0x40010808 & 0x8`. La máscara anterior
   `0x400` corresponde a **PA10/ECHO**. La lectura al pausar no reemplaza
   una captura del osciloscopio.
3. Con los registros verificados, capturar la ráfaga de `ST` en GPIO14 y
   PA3 con el mismo ajuste, disparo descendente y masa correspondiente en
   cada pasada. A 9600, los centros nominales de los bits de parada están a
   0,99 y 2,03 ms desde la primera bajada, si ambos bytes salen seguidos.
   La prueba anterior con `ST` reprodujo el breakpoint y es más corta que
   volver a recorrer todos los prefijos.
4. Para dar por resuelto el enlace, repetir consultas `GET_STATUS\n` con
   la CPU corriendo, obtener `STATUS` y comprobar que los errores RX no
   aumentan durante esas consultas. Las lecturas de registro y esta
   confirmación bidireccional quedan pendientes.
