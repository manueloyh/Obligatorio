# ECHO alto antes del disparo y reposo de TRIG

**HISTORICO, SUSTITUIDO:** [sensor simple](15-sensor-simple.md). Se retiraron del firmware los resets RCC y la ampliacion DIAG; consultar el estado vigente antes de aplicar estas instrucciones.
Fecha: 17/10/2026. Esta revisión continúa el diagnóstico de `13-recuperacion-sensor.md`. El rearme por RCC anterior no resolvió el fallo observado en placa. Las correcciones siguientes cierran defectos verificables del software; su resultado físico queda pendiente de que el usuario cargue y pruebe esta versión.

## Qué muestra el nuevo registro

El usuario informó rechazos repetidos con este patrón:

```text
TEST SENSOR ERROR ECHO_ALTO
DIAG ECO r=ECHO_ALTO sub=0 baj=0 us=0 ms=1
DIAG PIN irq=0 ahora=1 flags=0x0
DIAG CNT ok=0 desb=0 sin=0 rear=49
```

`rear` siguió aumentando hasta 57 sin capturas correctas ni desbordes. Después apareció un intento `SIN_ECO`, con ECHO bajo y una duración de 67 ms.

`ECHO_ALTO` se comprueba leyendo PA10 antes de armar la captura y de emitir TRIG. En esos intentos se rechazó el disparo porque la entrada ya estaba alta. No hubo una espera de captura agotada: `ms=1` corresponde al rechazo temprano. `irq=0` no significa que una interrupción haya visto ECHO bajo; en esa ruta no se atendió una IRQ de captura.

El aumento de `rear` contaba reconstrucciones de TIM1/TIM3, no recuperaciones del sensor. La transición posterior a `SIN_ECO` muestra que PA10 llegó a estar bajo y se permitió iniciar un intento; no demuestra que el módulo volviera a entregar un eco válido.

Los registros anteriores de `DESBORDE`, con subida cerca de 901 us, ECHO alto en la IRQ y después, y duración de 66–67 ms, siguen siendo evidencia válida. Corresponden a una ruta distinta: se disparó y se esperó la bajada. El nuevo rechazo ocurre antes del disparo. No deben mezclarse ambas situaciones como si todas fueran desbordes.

## Revisión y cambios de esta etapa

### Diagnóstico del intento actual

El port limpia timestamps, ancho, flags y la foto de IRQ antes de comprobar si ECHO permite iniciar. Antes, un rechazo por ECHO alto podía conservar campos de un intento previo. Los acumulados se conservan. La foto de IRQ solo debe interpretarse como evidencia de una IRQ cuando el intento realmente llegó a atenderla.

El serial vuelve a incluir `alto`, el contador de rechazos por ECHO alto. `rear` permanece como contador de reconstrucciones exitosas de los timers. Ninguno de los dos equivale a una medición recuperada: esa evidencia es `TEST MEDICION` y el aumento de `ok`.

### Recuperación dirigida al error

Se retira el reset por RCC como respuesta general a ECHO alto, ausencia de eco, rango y falta de presupuesto. La reconstrucción se reserva para errores de captura. Cancelar y cerrar una transacción sigue deteniendo la captura y descartando avisos tardíos.

Un timer reconstruido no puede ordenar que la salida ECHO del módulo baje. Si ECHO está alto antes de TRIG, el software debe conservar el control de su propia salida, rechazar el disparo y permitir un intento posterior cuando la señal vuelva a ser apta. No debe informar una recuperación por haber reseteado un periférico.

### Reposo de TRIG y configuración de ECHO

PA6/TRIG queda explícitamente como salida GPIO push-pull en bajo durante reposo, cancelación y reset/reconfiguración de los timers. Solo vuelve a función alternativa para emitir el pulso cuando ECHO está bajo. Esto define el nivel de reposo aunque el canal de TIM3 esté deshabilitado o en reconstrucción. Antes PA6 permanecía en función alternativa durante esas transiciones; el programa no aseguraba ese reposo mediante una salida GPIO explícita.

El port configura explícitamente PA10/ECHO como entrada sin pull interno. Se mantiene el divisor externo y su resistencia de 18 kOhm hacia GND. Esta configuración no reemplaza una conexión física correcta de la resistencia.

No se conduce ECHO como salida, ni siquiera temporalmente, para intentar reiniciar el sensor. Tampoco se trata TRIG como una salida de alimentación: el módulo tiene su propia alimentación y puede seguir activo aunque se reseteen los timers o la STM32.

### Observación adicional del GPIO

`DIAG PIN` agrega el nivel de TRIG, los nibbles de configuración de PA10 y PA6 (`cfg=echo/trig`) y el valor bruto de `AFIO_MAPR` (`map`). Estas lecturas permiten contrastar el modo real de los pines y posibles remapeos con la configuración esperada.

Con la transacción cerrada, PA10 como entrada flotante tiene nibble `4`; PA6 como salida push-pull de baja velocidad tiene nibble `2`. Durante la emisión por TIM3, PA6 usa función alternativa push-pull de baja velocidad, nibble `A`. El diagnóstico tomado después de cerrar una lectura debe mostrar reposo de TRIG, no necesita capturar el pulso de 50 us.

`trig=0` es una lectura digital de PA6 en ese instante. No demuestra por sí sola el ancho ni la amplitud analógica del pulso en el pin TRIG del módulo. El valor de `map` se guarda para revisar los campos pertinentes; no se exige que todos sus bits sean cero ni se modifica la configuración de SWD/JTAG a partir de una sospecha.

## Qué aún no está identificado

Estos cambios corrigen estado de diagnóstico, resets innecesarios y el control explícito del reposo de TRIG. No prueban que la causa física del ECHO alto esté resuelta. El programa leía PA10 alto; falta distinguir si provenía del módulo, del montaje/divisor/alimentación, de una configuración de GPIO alterada o de un efecto de TRIG durante una transición.

Los 66–67 ms registrados son coherentes con la ventana de TIM1 a 1 MHz y ARR 65535. No hay evidencia nueva para atribuir el fallo a prioridades RTOS, para ampliar la ventana de medición ni para deshabilitar `configASSERT`.

Las pruebas con registros y señales simuladas verifican lógica de software. No reproducen acústica, tensión de alimentación, contactos de protoboard ni el estado interno del módulo. Los resultados de tests y compilación de esta revisión deben registrarse después de ejecutarlos; esta guía no los da por realizados.

## Prueba física después de cargar esta versión

El usuario realiza la carga y el cableado. Registrar commit, montaje y alimentación. Mantener el firmware en Running, sin pausas de depuración durante la prueba; no regenerar código para cargarlo.

1. Apagar ambas placas y cualquier otra fuente. Para aislar la alimentación, desconectar también las señales UART entre placas si una puede quedar sin alimentación mientras la otra está encendida. Conectar de nuevo con GND común y alimentación prevista para cada dispositivo. El reset del ST-Link no equivale necesariamente a cortar la alimentación del módulo.
2. Con slider abierto antes de iniciar, observar cinco intentos completos. El nodo PA10 debe quedar bajo por la resistencia externa. Se espera `SIN_ECO`, `ahora=0`, TRIG en bajo después de cerrar cada lectura y configuración GPIO coherente. Si aparece ECHO alto aun con el contacto realmente abierto, revisar primero que el nodo PA10 tenga la resistencia a GND, la continuidad y el pin físico utilizado.
3. Apagar antes de modificar conexiones. Con slider cerrado, mantener una superficie plana perpendicular a 20–50 cm. Arrancar y guardar al menos veinte intentos sin pausas ni cambios del objetivo. Verificar el conjunto `r`, `irq`, `ahora`, `trig`, `cfg`, `map`, `ok`, `alto` y `rear`; no evaluar solo la etiqueta RANGO.
4. Con la línea base registrada, abrir el slider entre intentos y dejar cinco lecturas. Cerrar entre intentos y dejar diez más. Repetir cinco veces. Descartar como medida cualquier intento durante el que se mueva el slider: un corte durante ECHO puede fabricar una bajada. Evaluar la recuperación en los intentos posteriores.
5. Si vuelve ECHO alto antes de disparar, comprobar que `alto` aumenta y que los resets no se repiten por ese rechazo. Al volver PA10 a bajo debe permitirse otro intento. Recuperación válida significa nuevas mediciones correctas; un cambio de ECHO_ALTO a SIN_ECO no basta.

Si persiste la anomalía con GPIO coherente, medir cuando sea posible TRIG en el módulo y ECHO tanto antes como después del divisor, además de 5 V y GND. Una lectura digital de PA10 no reemplaza estas mediciones.

## Aislamiento propuesto con el ESP como generador

Esta es una prueba posterior propuesta; requiere preparar un sketch específico. No confundirla con `tools/esp8266/prueba_us015_esp`, que usa el ESP para leer el sensor real. No se afirma aquí que se haya ejecutado ni validado el generador.

Con las placas apagadas, desconectar por completo la salida ECHO del módulo del nodo de ensayo. Solo un dispositivo debe conducir la señal. Conectar una salida de 3,3 V del ESP al nodo PA10, después del divisor, con GND común; puede mantenerse la resistencia de 18 kOhm a GND. No aplicar la señal de 3,3 V antes del divisor de 10 kOhm/18 kOhm: se reduciría a unos 2,12 V y podría invalidar el ensayo por nivel lógico insuficiente. No alimentar la STM32 mediante ese pin ni conectar una salida de 5 V directamente al ESP.

El sketch propuesto observa TRIG y genera un pulso de prueba después de cada disparo, manteniendo la salida baja en reposo. La adquisición debe probarse con secuencias conocidas:

| Secuencia de entrada | Resultado que se busca verificar |
| --- | --- |
| Pulsos de 588 us, 1176 us y 2941 us | Aproximadamente 100, 200 y 500 mm, con la tolerancia real del generador |
| Varios intentos sin pulso y luego pulsos normales | SIN_ECO y posterior retorno a mediciones, sin reiniciar STM32 |
| Un pulso superior a la ventana de captura, vuelta a bajo y luego pulsos normales | Desborde seguido de nuevas mediciones, sin distancia fabricada por wrap |
| Señal alta ya antes del intento, luego baja y pulsos normales | Rechazo ECHO_ALTO sin TRIG; retorno a captura cuando la señal permita iniciar |
| Repetición de las secuencias con PING y pulsaciones ocasionales | Que el tráfico concurrente no impida recuperar capturas válidas |

Esta prueba separa la cadena GPIO/timer/IRQ/driver de la acústica y del estado del US-015. Si falla con pulsos conocidos, se conserva evidencia temporal y se revisa la captura. Si funciona y el módulo real sigue manteniendo ECHO alto, se concentra la investigación en la señal, la alimentación y el módulo. Ningún resultado del generador, por sí solo, acredita estabilidad del montaje con el sensor real.

## Verificación de esta implementación

Build Debug: 0 errores y 0 warnings; text 40636, data 192, bss 15784 bytes. Siete modos pasan sintaxis con -Wall -Wextra -Werror. Los cuatro ports compilan con la prueba de capas; LED, botón, ECHO y ahora TRIG coinciden con IOC.

Pruebas ARM con dobles: driver 91 comprobaciones y port 214, sin fallos. El modelo distingue GPIO del módulo y GPIO de TRIG; configura los registros relevantes de los canales y comprueba que nunca se escribe ECHO como salida. Cubre captura válida seguida de ECHO alto sin arrastrar diagnóstico, rechazos repetidos sin reset RCC, ausencia/desborde seguidos de éxito sin reset, y reconstrucción fallida sin TRIG ante error interno de captura. Se retiró la inyección `latched` como supuesta evidencia de la causa física. El modelo no emula una forma de onda eléctrica ni los efectos completos del reset RCC sobre el silicio.

Formato actual después de cerrar la transacción, ejemplo ilustrativo:

```text
TEST SENSOR ERROR ECHO_ALTO
DIAG ECO r=ECHO_ALTO sub=0 baj=0 us=0 ms=0
DIAG PIN irq=0 ahora=1 trig=0 cfg=4/2 map=0 f=0
DIAG CNT ok=0 desb=0 sin=0 rear=0 alto=5
```

`irq=0` aquí no es una lectura de ECHO durante una interrupción: no hubo captura. `ahora` sí es el nivel al tomar la foto. `cfg=4/2` es entrada PA10 / salida GPIO baja PA6 en reposo; `map` es el registro AFIO bruto. `alto` aumenta por rechazo previo, mientras `rear` no debe crecer solo por esos rechazos.

Las tres líneas siguen dentro de 96 bytes: ECO máximo 84; PIN 63 con niveles booleanos y nibbles acotados; CNT máximo 87 con cinco uint32. La cola recibe copias completas; no se agregan lecturas directas desde App a HAL ni a globales del port. Registrar margen de heap y pilas en placa por el mayor tamaño de los eventos diagnósticos. No se programó ni ejecutó hardware desde el agente.
