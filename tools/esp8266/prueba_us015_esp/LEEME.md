# Prueba independiente del US-015 con NodeMCU

La reconstrucción de timers del firmware770541f no resolvió el fallo del usuario: ms66..67, ECHO alto en IRQ y después, rear6->7, ok fijo en2. La duración coincide con la ventana prevista; no es evidencia de un desborde instantáneo ni de que la tarea no reintente. La prioridad o el software de captura no quedan completamente excluidos, pero otro cambio de prioridad no distinguiría la señal física.

Este sketch reemplaza temporalmente el puente UART en el ESP. No carga ni modifica la STM32. Mide con pulseIn del coreESP8266, con un límite de250ms, para observar pulsos más largos que la ventana STM32. No convierte esos pulsos largos en medidas válidas de distancia. La precisión de pulseIn bajo interrupciones no sustituye un osciloscopio; el objetivo es separar cientos de microsegundos de decenas/cientos de milisegundos.

## Primero: arranque sin alimentación parásita

El usuario aclaró que solo desconectó el ST-Link, no el ESP. Si el sensor sigue tomando 5 V del ST-Link, también se corta esa fuente del sensor. Con el ESP encendido y la UART conectada puede quedar alimentación parásita de la STM32 por sus señales. No está demostrado que eso cause este fallo, pero impide asegurar un arranque completamente apagado.

Como prueba previa sin recablear: desconectar el USB del ESP y el ST-Link, más cualquier otra fuente externa si existe. Esperar 5 segundos. Con un objetivo plano perpendicular a 20-50 cm y slider cerrado, encender la STM32/sensor primero y luego el ESP. Confirmar que la STM32 ejecuta (Running). Guardar diez grupos DIAG. Si vuelve el fallo, seguir con la prueba independiente.

## Cablear con las placas apagadas

1. Separar del sensor los cables que iban a PA6(TRIG) y PA10(nodoECHO), y separar D5/D6 del puente UART de PA2/PA3. No dejar dos salidas conectadas al TRIG. El nodo de ECHO ya no debe alimentar una STM32 apagada.
2. NodeMCU D1/GPIO5 -> TRIG del sensor.
3. ECHO del sensor -> slider -> resistencia10kOhm -> nodo -> D2/GPIO4 del NodeMCU. Del nodo, resistencia18kOhm aGND. Conservar el divisor: el ECHO de5V nunca va directo al ESP. Esta prueba mantiene el mismo divisor/slider para comparar.
4. Sensor con su alimentación5V, NodeMCU porUSB y GND común. No unir salidas3V3/5V entre placas. No se pide cambiar la fuente en esta primera comparación.

## Cargar y observar

Abrir prueba_us015_esp.ino. Placa NodeMCU1.0(ESP-12E Module), coreESP8266 3.1.2, puerto delCP210x. Cargar manualmente y abrir Monitor Serial115200. El sketch envía un pulsoTRIG50us cada3s y mide ECHO sin SoftwareSerial ni FreeRTOS deSTM32.

Objeto plano perpendicular a20..50cm; slider cerrado; guardar20intentos. Retirar/inclinar objeto y restaurarlo sin reiniciar; repetir. Abrir slider varios intentos y volver a cerrarlo, registrar los posteriores (no interpretar como distancia el pulso cortado por el slider).

- us aproximadamente1000..3000 y largo65=0: hay ecos cortos; si solo falla STM32 con el mismo montaje, volver al caminoPA10/timer/IRQ. Comparar varias repeticiones porque el fallo es intermitente.
- largo65=1: el ESP también observó un pulso de al menos65,536ms. El desbordeSTM32 es coherente con una señal larga; revisar sensor/retorno/alimentación/divisor, sin culpar al capturador por ese dato.
- TIMEOUT con ahora=1: no observó un pulso completo en250ms y el nivel seguía alto al terminar.
- TIMEOUT con ahora=0: no hubo un pulso completo que pulseIn reconociera; no distingue por sí solo ausencia de subida de un pulso perdido.
- ALTO_ANTES: no generaTRIG porque ECHO ya está alto.

Una vez terminada la comparación, apagar antes de volver al cableado original y recargar puente_uart. No usar este sketch como firmware de la entrega.

## Otros datos pendientes

Aclarar qué alimentación se cortó al desenchufar. Medir5V del sensor bajo carga, revisar GND y la conexión efectiva del divisor. Ninguno de estos resultados permite declarar el sensor averiado por sí solo.
