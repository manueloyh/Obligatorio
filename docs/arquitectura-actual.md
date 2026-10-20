# Arquitectura implementada

Ensayo cerrado: el usuario informó que longitud1 funcionó sin problemas
observados y decidió conservar4 por margen conservador ante ráfagas.
La capacidad ya está restaurada; espera20ms, tareas y prioridades se mantienen.
Ver [etapa24](pruebas/24-eventos-cola-uno.md). Primera captura de memoria en
placa y sus márgenes documentados en [etapa23](pruebas/23-memoria-bajo-carga.md).

Base funcional publicada en `322ef32`, continuada en
`docs/arquitectura-funcionamiento-protocolo`. Existe una sola aplicación final
de seis tareas. La limpieza retiró selector, modos alternativos, app_prueba_*
y comandos temporales. Los bancos automatizados de tests/ siguen separados
del firmware. El cierre agregó comentarios en 31 fuentes/headers propios;
la comparación de código y binario confirmó lógica y prioridades conservadas.
El [documento de cierre](cierre-final-desarrollo.md) incluye historia,
flujo breve y recorrido de lectura por tareas, drivers y ports.

Para usar el sistema: [funcionamiento](funcionamiento-actual.md).
Para interpretar el enlace: [protocolo UART](protocolo-uart.md).
El [diseño original](referencias/arquitectura_freertos_completa.md) y el
[informe de contraste](referencias/informe_codex_contraste_arquitectura.md)
conservan decisiones y antecedentes; este documento describe los fuentes actuales.

## 1. Organización y límites de las capas

~~~text
Core: arranque e inicialización generada
Proyecto/App → API pública del driver → port STM32 → HAL/registros
~~~

App decide cuándo medir, qué estado conservar y qué comunicar. Los drivers
resuelven operaciones y sincronización de cada dispositivo. Los ports conocen
pines, periféricos y handles de Core. App no incluye HAL/main.h ni opera
hardware directamente. Los headers públicos no exponen handles HAL.

Drivers/ contiene las bibliotecas de ST y CMSIS; Proyecto/Drivers contiene
los cuatro drivers propios. Middlewares/ contiene FreeRTOS y su adaptación
CMSIS_V1. Los ports actuales no necesitan main.h; la aclaración docente permite
dependencias de plataforma por módulo, no obliga a agregar una capa board.h.

| Fuente App | Quién la ejecuta | Qué recibe, espera y entrega |
| --- | --- | --- |
| app.c | main, antes del scheduler | Inicia la aplicación y registra una foto del heap libre. Devuelve éxito/fallo. |
| app_integracion.c | Arranque y cinco bucles de tareas | Crea recursos/tareas y conecta resultados, comandos, Control y LED. |
| app_adquisicion.c | Periódica o Botón | Asigna ID, espera al driver y copia resultado a q_eventos. |
| app_control.c | Inicialización y luego exclusivamente Control | Conserva estado/configuración y calcula la orden LED; no espera hardware. |
| app_protocolo.c | RX para sintaxis; Control para respuestas | Convierte texto a comandos y estado/eventos a tramas. |
| serial_linea.c | RX | Acumula bytes, limita longitud/plazo y entrega líneas o errores de encuadre. |
| app_uart_tx.c | Tarea TX | Ejecuta repetidamente una transmisión del driver, esperando cola y fin por interrupción. |

Los drivers no crean tareas. Sus estados son privados y sus instancias
se obtienen mediante API. Las variables de diagnóstico son fotos para el
debugger; ninguna tarea las usa como canal principal de comunicación.

## 2. Arranque y propiedad del estado

main configura reloj, GPIO, TIM1, TIM3 y USART2; crea la defaultTask CMSIS
y llama app_init antes de osKernelStart. app_integracion_init inicializa
Control, crea q_eventos/q_led, inicializa LED, botón, adquisición y UART,
y crea las seis tareas. Un fallo retorna hasta main y conduce a Error_Handler;
no hay arranque parcial con reintentos.

Al arrancar, Control no tiene medida ni intento; usa umbrales 200/600 mm y
orden LED 0. UART sólo arma recepción desde la tarea RX, con scheduler activo.
defaultTask se elimina al ejecutarse. Idle usa reserva estática.

| Recurso o estado | Dueño operativo |
| --- | --- |
| Último intento, última válida y umbrales | Control; las otras tareas envían copias de eventos. |
| Calendario periódico | Periódica; Botón no lo modifica. |
| ID de solicitudes | Adquisición común, incremento protegido por sección crítica breve. |
| Transacción del sensor | Driver us015; mutex privado durante la operación completa. |
| Nivel y temporización del LED | Tarea LED mediante API del driver. |
| Encuadre de comandos | Tarea RX y su estructura local. |
| Transmisión UART | Tarea TX como único consumidor de tramas copiadas. |

## 3. Tareas, prioridades y bloqueos

Las seis tareas se crean en app_integracion_init, al final de
[app_integracion.c](../Proyecto/App/Src/app_integracion.c). Una prioridad
nativa mayor tiene precedencia entre tareas listas; las esperas permiten
ejecutar a las demás.

| Tarea | Prioridad | Pila, palabras | Trabajo y espera normal |
| --- | ---: | ---: | --- |
| Botón | 3 | 384 | Espera pulsación hasta 1000 ms, con antirrebote de 30 ms; llama a adquisición. |
| Periódica | 2 | 384 | Adquiere al comenzar y usa vTaskDelayUntil con período de 3000 ms. |
| LED | 2 | 256 | Espera orden o vencimiento de semiperíodo; si está apagado espera indefinidamente una orden. |
| Control | 1 | 384 | Espera indefinidamente q_eventos; actualiza estado y publica LED/TX. |
| UART RX | 1 | 384 | Activa/rearma RX, espera bytes hasta 20 ms, encuadra, parsea y publica comandos. |
| UART TX | 1 | 256 | Espera trama hasta 1000 ms; si hay una, espera fin IT hasta 250 ms adicionales. |

Las pilas reservan 2048 palabras de 4 bytes: 8192 bytes, sin contar TCBs,
defaultTask ni Idle. defaultTask es transitoria, prioridad nativa 3 y
128 palabras; no es una séptima función de la aplicación. Los márgenes
reales de pila necesitan medición bajo carga.

Las ISR de sensor, botón y UART permanecen en prioridad NVIC 5. El proyecto
usa 3 bits efectivos de prioridad, tick del kernel en 7 y límite FromISR 5.
En NVIC un número menor tiene mayor urgencia; esta escala es distinta de la
de tareas. Se conserva configASSERT y no se usan prioridades 0–4 en ISR que
llaman FreeRTOS.

## 4. Flujo de datos y sincronización

~~~mermaid
flowchart LR
  P[Periódica] --> A[Adquisición común]
  B[Botón] --> A
  A --> S[Driver sensor: mutex y espera de captura]
  S --> A
  A --> E[q_eventos: resultados y comandos]
  R[UART RX: encuadre y parser] --> E
  E --> C[Control: estado y umbrales]
  C --> L[q_led: orden vigente]
  L --> T[Tarea LED]
  C --> X[Cola TX: tramas copiadas]
  R --> X
  X --> U[Tarea UART TX]
~~~

La ISR del sensor entrega un resultado mínimo por su cola interna de fin;
el lector despertado convierte y valida. EXTI despierta al driver del botón,
que confirma estabilidad en tarea. La ISR UART encola bytes/secuencias RX
y señala fin TX; no interpreta comandos ni modifica el estado de Control.

| Canal | Capacidad | Elemento del ELF ARM | Política |
| --- | ---: | ---: | --- |
| q_eventos | 4 | 32 bytes | FIFO compartida, copia de resultado/comando, espera de publicación hasta 20 ms. |
| q_led | 1 | 4 bytes | Sobrescritura de la orden actual; no historial. |
| TX del driver | 4 | 98 bytes | Longitud y hasta 96 bytes útiles; productores con espera 0. |
| RX del driver | 64 | 8 bytes | Byte más secuencia; ISR sin espera. |
| Fin de captura del sensor | 1 | sizeof(port_eco_t) | ISR → lector; sólo una transacción armada por el mutex. |

Los tamaños dependen del ABI y se verificaron en el ELF; no se deducen del
tamaño supuesto de un enum. Cada cola añade estructura FreeRTOS y sobrecarga
del asignador: el producto capacidad × elemento sólo mide almacenamiento.

### Por qué estas capacidades

q_eventos conserva cuatro lugares para absorber una ráfaga corta. El usuario
ensayó uno sin problemas observados, pero decidió mantener cuatro por margen
conservador. No reserva lugares por productor. La espera de 20 ms permite que Control
libere espacio sin una espera indefinida; si vence, se pierde el evento y
el productor cuenta el fallo. Se define en APP_EVENTOS_ESPERA_PUBLICAR_MS.

q_led sólo necesita la orden vigente: reproducir órdenes antiguas atrasaría
la indicación. TX conserva cuatro tramas completas para desacoplar productores
del enlace lento y evitar compartir sus buffers locales. RX conserva 64 bytes
con secuencia para absorber retrasos cortos de la tarea y detectar huecos.
Estas capacidades requieren validación de saturación con la carga real;
no constituyen una prueba matemática de ausencia de pérdidas.

Si se pierde un resultado, Control no lo conoce y no produce su telemetría.
Si un comando no entra, no se aplica y RX intenta enviar ERR,EVENT_QUEUE.
Si TX se llena, también puede perderse ese error, un STATUS o un ACK.
Una transmisión fallida se consume sin reintento; no revierte la configuración.

## 5. Adquisición y orden de actualidad

Periódica y Botón llaman app_adquisicion_ejecutar. La sección crítica sólo
asigna ID; no envuelve la lectura. El único mutex del sensor protege lectura,
separación mínima, disparo, captura y limpieza. App permite un presupuesto
de 200 ms; después de retornar el driver, publica con hasta 20 ms adicionales.
Mientras espera espacio de eventos ya liberó el sensor.

Periódica conserva una referencia absoluta con vTaskDelayUntil: el tiempo
de lectura no se suma deliberadamente a cada período. Botón agrega lecturas
sin reiniciar esa referencia y sin guardar una cola de solicitudes. Una tarea
retrasada puede ejecutar tarde o recuperar calendario; no se promete TRIG
físico cada 3 s exactos bajo cualquier carga.

Los IDs son uint32 por orden de solicitud, compartidos P/B, incluyendo fallos
sin TRIG. Control compara con resta modular y separación menor a 2^31
solicitudes. Último intento y última válida tienen ID/origen separados.
Una válida atrasada puede completar el estado sin borrar un error posterior;
una válida anterior a la conservada no la reemplaza.

El error mantiene distancia y semiperíodo válidos. Sin válida, LED apagado.
SET_THRESH valida 20 <= U1 < U2 <= 4000 y recalcula con la válida previa,
sin medir ni persistir. GET_STATUS consulta ese estado. La tarea LED recibe
cambios de semiperíodo y administra el tiempo; Control no hace parpadeos.

El tick de inicio publicado para diagnóstico fue retirado a pedido del usuario
tras su comprobación del período. Se conservan fin_tick interno y el tick de
la válida para calcular antigüedad. MEAS/ERR,SENSOR terminan con origen P/B.

## 6. Sensor y plataforma

El sensor físico actual es **HC-SR04**. El usuario reportó mejora respecto
al US-015 y decidió conservar driver/API/port us015 tras la
[auditoría de compatibilidad](pruebas/18-hc-sr04-compatibilidad.md).

| Función | Implementación vigente |
| --- | --- |
| TRIG | PA6/TIM3_CH1, PWM2 y un pulso OPM nominal de 50 µs. |
| ECHO | PA10/TIM1_CH3, 1 MHz, 16 bits, filtro 4, subida y luego bajada con cambio de polaridad. |
| Separación y espera | Mínimo 100 ms entre disparos; aviso ECHO hasta 100 ms limitado por presupuesto restante. |
| Overflow | Ventana de 65,536 ms desde armado; sin subida SIN_ECO, con subida RANGO. |
| Conversión | (pulso_us × 17 + 50) / 100; admite distancia convertida de 20–4000 mm. |
| Cierre | Cancela captura/TRIG, limpia flags/avisos y libera mutex en las salidas de la transacción. |
| LED | PB12 activo alto; driver sin temporización de parpadeo. |
| Botón | PB13 activo bajo, pull-up, EXTI13 ambos flancos, antirrebote de 30 ms. |

ECHO usa divisor 10 kΩ en serie y 18 kΩ a GND hacia PA10. No se introducen
resets RCC, captura dual ni conmutación GPIO/AF por intento. ECHO alto previo
impide disparar; el software no fuerza la señal ni identifica presencia física.

STM32F103C8T6, CubeIDE 1.19.0, CubeF1 V1.8.7, HSI de 8 MHz sin PLL.
Linker de 64 KiB Flash/20 KiB RAM, heap FreeRTOS de 12288 bytes y tick de
1000 Hz. TIM4 es timebase HAL; SysTick pertenece al kernel.

## 7. Compilación y evidencia

En CubeIDE: guardar, refrescar F5 y hacer Clean Project/Build Project tras
la retirada de fuentes de ensayo. No hay selector ni necesidad de regenerar
IOC para compilar la aplicación final. El build aislado se ejecuta desde raíz:

~~~powershell
python tests/app/build.py
~~~

Genera build/verificacion-final/Obligatorio.elf, comprueba App con
Wall/Wextra/Werror y ausencia de HAL/main.h transitivos. No carga firmware.
Ver [comandos de pruebas](../tests/app/README.md).

La [etapa22](pruebas/22-retiro-ticks-periodica.md) registra 1067 comprobaciones
App y 20 de init correctas; text 38976, data 96 y bss 15936 bytes.
El banco con kernel/heap reales y ports simulados dejó 992 bytes libres
antes del scheduler. No mide pila ni mínimo de heap bajo ejecución real.
Esta revisión sólo actualiza documentación, sin repetir aquellos ensayos.

El usuario confirmó en placa medición, respuesta al botón y periódica,
comandos, recuperación de errores del sensor y detección de comandos inválidos.
Se conserva también su observación de mejora cualitativa del HC-SR04.
La [etapa23](pruebas/23-memoria-bajo-carga.md) registra una primera captura
física aportada por el usuario tras unos5minutos: mínimo libre de pila entre
704 y1148bytes, más del50% de la reserva en cada tarea, y heap mínimo copiado
de1000bytes. Se mantienen pilas y heap. No mide MSP ni cobertura exhaustiva
de saturación, precisión o todos los caminos; no se infieren valores no aportados.
