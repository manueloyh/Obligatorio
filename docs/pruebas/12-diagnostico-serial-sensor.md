# Diagnóstico serial del sensor sin pausar - 17/10/2026

**HISTORICO, SUSTITUIDO:** [sensor simple](15-sensor-simple.md). Se retiraron del firmware los resets RCC y la ampliacion DIAG; consultar el estado vigente antes de aplicar estas instrucciones.
**Revisión posterior:** [ECHO alto y reposo de TRIG](14-echo-alto-y-trig.md). El rearme por todos los errores de la versión anterior no resolvió el fallo; ahora es selectivo y el formato PIN/CNT amplió observación. Este documento conserva la etapa histórica.
**Actualización posterior:** ver [recuperación y reproducción](13-recuperacion-sensor.md). DIAG ECO ahora agrega ms y DIAG CNT reemplaza alto por rear. Los ejemplos de abajo documentan el formato inicial338a302.

## Evidencia que motivó el cambio

El usuario registró 238 -> 266 intentos, capturas_ok fijo en123 y desbordes71 ->99: los28 intentos nuevos fallaron. Luego266 ->275, capturas123 y desbordes99 ->108: otros9 desbordes. Subida en900..901us, sin captura final, ECHO alto al atender IRQ y PA10 bajo al consultar después con CPU pausada. No identifica aún si el pulso dura demasiado o se pierde su bajada; tampoco demuestra tarea bloqueada. Mover el slider de ECHO recupera a veces, según el usuario. No es un reinicio de alimentación del sensor.

## Salida agregada

Después del mensaje habitual de cada intento (incluidos éxitos), se publican:

```text
TEST SENSOR ERROR RANGO
DIAG ECO r=DESBORDE sub=900 baj=0 us=0
DIAG PIN irq=1 ahora=1 flags=0x17
DIAG CNT ok=123 desb=108 sin=44 alto=0
```

Valores solo ilustrativos. r es la razón del port; sub/baj son timestamps del timer y us es el ancho completo si existe. baj=0/us=0 no son una medida nula: en desborde no se capturó una bajada válida. flags conserva la foto de SR en IRQ.

irq es el nivel de ECHO al atender la interrupción. ahora se muestrea al tomar la foto diagnóstica después de regresar de us015_leer, no en el momento de imprimir y no varios segundos después. ok/desb/sin/alto son acumulados del port. SIN_ECO no identifica causa física. RANGO con r=OK puede corresponder a un pulso completo fuera del rango del driver. ECHO_ALTO es rechazo previo a TRIG; los timestamps anteriores pueden conservarse y no deben interpretarse como una captura de ese rechazo. Lo mismo vale para llamadas que no pudieron iniciar una transacción.

## Arquitectura

API us015_obtener_diagnostico devuelve una foto bajo mutex de espera0 y sección crítica; no inicia ni cancela el sensor. Tiene texto estático inmutable para motivo y datos copiados sin HAL público. App sensor la solicita tras su lectura y copia todo a la cola existente de eventos UART. La tarea UART no lee los globales del sensor ni headers del port. La foto no es una API de resultado asociada atómicamente a lecturas concurrentes: el ensayo actual tiene un solo lector; revisar ese contrato al integrar el segundo.

Las tres líneas usan uart_enviar y el límite de96bytes. Longitudes máximas calculadas con uint32 de10dígitos:70,59,71bytes, más terminador NUL dentro del buffer96. No aumenta UART_TX_MAX ni el período3s. Cada intento produce4tramas contando el mensaje anterior. Productores no esperan cola llena; puede haber líneas perdidas bajo carga y fallos_envio lo cuenta. Se conserva RX y no se promete entrega garantizada. La cola de eventos ocupa más heap por las fotos; registrar el margen real después de cargar.

## Prueba del usuario

Terminar sesión anterior, guardar/refrescar CubeIDE, cargar ELF y símbolos nuevos mediante el perfil OpenOCD actual y continuar con F8. No Generate Code. Monitor del ESP a115200/Nueva línea; STM32 a9600/8N1. Dejar correr al menos10intentos sin pausar ni tocar el slider. Copiar grupos completos antes, durante y después del fallo; luego indicar el instante de mover el slider si se prueba recuperación. Los pulsos requieren osciloscopio/analizador lógico para determinar duración y flancos reales.

## Verificación del agente

Build Debug0errores/0warnings; text39916,data192,bss15776. No se ejecutó ni programó hardware. Pruebas ARM con dobles: sensor driver51checks (incluye13nuevos de diagnóstico), port57, parser UART214; límites de los4ports y pinout pasaron. El doble de mutex se corrigió para permitir adquirir un mutex libre con espera0; se agregó NOT_STARTED=1 como en FreeRTOS real. Las pruebas no modelan formas de onda ni planificación concurrente real. Captura, tiempos, prioridades, baudios y protocolo de comandos no cambiaron.
