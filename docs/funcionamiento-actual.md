# Funcionamiento actual y comprobación manual

19/10/2026. Modo predeterminado **APP_APLICACION_COMPLETA=9**. Hardware de
sensor actual: **HC-SR04**, con driver/API `us015` conservados tras auditoría.
El usuario reportó mejora notable y decidió no modificar el código del sensor.
Esta guía describe lo implementado; los pasos de comprobación no son resultados
físicos nuevos. Ver [arquitectura actual](arquitectura-actual.md) y
[auditoría del reemplazo](pruebas/18-hc-sr04-compatibilidad.md).

## Al arrancar

Core prepara reloj y periféricos, crea la defaultTask transitoria y llama
app_init antes del scheduler. App inicializa estado, drivers, colas y seis
tareas. Si init falla, main entra en Error_Handler. No hay reinicio parcial.

El LED comienza apagado. Periódica solicita la primera lectura al ejecutarse
y luego cada3s. Una pulsación estable agrega otra lectura; mantener pulsado
no genera autorrepetición. El botón no cambia la referencia temporal periódica.
Si está ocupado midiendo, no guarda un historial de pulsaciones breves.

## Distancia y LED

Con valores de arranque U1=200mm y U2=600mm:

| Última distancia válida | Semiperíodo nominal | Frecuencia de ciclo completo |
| --- | ---: | ---: |
| d <200mm | 100ms | 5Hz |
| 200<=d<600mm | 250ms | 2Hz |
| d>=600mm | 1000ms | 0,5Hz |

Ante error se conserva la última válida y su frecuencia. Si nunca hubo una,
permanece apagado. Una medida en la misma banda no reinicia la fase. Un cambio
de banda enciende LED e inicia nueva fase. Las latencias de ejecución pueden
introducir jitter; las frecuencias son nominales.

Las dos lectoras comparten el mutex del driver. El mínimo100ms entre TRIG se
respeta también si botón y adquisición periódica coinciden. No se necesita
otro mutex en App ni reinicializar después de cada intento fallido.

## Serial mediante el puente ESP8266

Abrir `tools/esp8266/puente_uart/puente_uart.ino` para el puente; el sketch
`prueba_us015_esp` es un ensayo distinto y requiere otro cableado. La guía
[tools/esp8266/README.md](../tools/esp8266/README.md) detalla preparación y puertos.

| Enlace | Configuración |
| --- | --- |
| PC/Monitor Serial ↔ USB NodeMCU | 115200 baudios; final Nueva línea |
| NodeMCU ↔ USART2 STM32 | 9600/8N1; D5 RX←PA2 TX, D6 TX→PA3 RX; GND común |

ST-Link/SWD es depuración, no este enlace UART. Para comprobar respuestas,
la STM32 debe estar ejecutando; una CPU pausada no consume comandos.
El banner `[ESP] ...` indica actividad del puente, no respuesta de STM32.

Enviar una orden por vez; las medidas espontáneas pueden intercalarse:

| Entrada | Efecto / respuesta |
| --- | --- |
| GET_STATUS | STATUS con cache, edad, último intento, umbrales y semiperíodo; no mide. |
| SET_THRESH,400,800 | Valida/aplica ambos umbrales, recalcula LED y responde ACK,SET_THRESH,400,800. |
| SET_THRESH,800,400 | ERR,THRESH; no cambia configuración. |
| PING | ERR,COMMAND en modo9; PING pertenece a ensayos6/7. |

Se aceptan20<=U1<U2<=4000mm; sin espacios ni signos. Reiniciar restablece
200/600. SET_THRESH no cambia período de adquisición ni las tres frecuencias.
Un ACK perdido por cola TX llena no deshace un cambio ya aplicado: consultar
GET_STATUS para conocer el estado. No hay confirmación del receptor remoto.

Ejemplo ilustrativo de tráfico, no captura real de esta placa:

```text
MEAS,12,350,P
ERR,SENSOR,13,4,B
STATUS,1,12,350,P,1800,13,4,B,200,600,250
ACK,SET_THRESH,400,800
```

P significa Periódica y B Botón. El ejemplo conserva una medida válida
periódica pese a un intento fallido posterior por botón. Los IDs representan
orden de solicitud; pueden llegar fuera de orden. La edad corresponde a la
válida conservada. STATUS distingue ausencia con flag y resultado N; ID0 no
es necesariamente ausencia, porque puede aparecer después del wrap uint32.
Ver [todos los campos y errores](protocolo-uart.md).

## Fallos y recuperación del sensor

| Situación detectada | Resultado actual |
| --- | --- |
| ECHO alto antes del disparo | ECHO_ALTO; sin nuevo TRIG. |
| No se captura subida | SIN_ECO al límite de captura/espera. |
| Subida sin bajada al vencer espera software | ECO_INCOMPLETO. |
| Subida sin bajada al desbordar TIM1 | RANGO. |
| Pulso completo fuera de20–4000mm | RANGO. |
| Sobre captura, orden inválido o pulso ya bajo al atender subida | CAPTURA. |

No interpretar RANGO exclusivamente como objeto lejano ni SIN_ECO como
diagnóstico de sensor desconectado. El código expresa la información capturada,
no la causa física. Algunas variantes HC-SR04 generan un pulso largo sin
obstáculo: también será rechazado como RANGO.

Cada salida limpia captura/avisos y libera el recurso. Si el sensor vuelve
a responder, un intento posterior puede ser correcto sin otra llamada a init.
Si ECHO sigue físicamente HIGH, seguirá ECHO_ALTO: limpiar el timer no cambia
esa señal. El software no detecta presencia ni impone estabilización específica
tras reconectar alimentación. No se agregó recuperación especulativa.

## Límites de transporte y diagnóstico

RX:63caracteres por línea, CR/LF/CRLF,200ms entre bytes consumidos por tarea.
Una línea inválida/incompleta o con pérdidas se descarta hasta terminador;
la siguiente puede recuperarse. TX:4 tramas de hasta96bytes. q_eventos:4
resultados/comandos. Las publicaciones no esperan: saturación implica
descarte contado, no entrega garantizada. No pegar ráfagas para asumir
que el enlace a9600 tendrá la misma capacidad que USB a115200.

Para observar en debugger después de ejercitar las rutas:

- app_rtos_error: hooks de memoria/pila.
- app_heap_libre_tras_init_bytes: foto al terminar init, no valor en vivo.
- app_integracion_diag: estado copiado, fallos, descartes, mínimo de heap
  observado y high-water de Periódica/Botón/Control/LED/RX.
- uart_diag: fallos/descartes seriales y high-water de TX.
- port_us015_diag: razón del intento y contadores acumulados de captura.

High-water se expresa en palabras. Los992bytes de heap libre del banco init
no son una medición física ni un margen de pila. Pausar el debugger altera
la observación temporal: registrar qué se estaba ejecutando al medir.

## Compilación y evidencia pendiente

Guardar y F5 en CubeIDE; compilar Debug. El selector está en
`Proyecto/App/Inc/app_pruebas_config.h`. Modo8 conserva integración sin UART;
1..7 conservan ensayos excluyentes. Compilar no carga la placa y un cambio de
selector no modifica el firmware ya cargado.

Build aislado y bancos: [README](../README.md) y [tests/app](../tests/app/README.md).
Los resultados de software ya realizados están en la [etapa17](pruebas/17-integracion-uart-final.md).
La mejora del sensor fue reportada por el usuario; siguen por registrar
matriz completa, distancias de referencia, tiempos reales, concurrencia,
comandos/reconexión y márgenes de memoria de la aplicación final.
