> Registro historico anterior a la limpieza. Consultar README y CONTINUAR actuales para continuar.

# Obligatorio de Sistemas Embebidos

Leer primero el bloque «Estado vigente» de CONTINUAR.md y SINCRONIZAR.md. El historial de abajo contiene etapas ya sustituidas.

## Sensor físico y documentación actual — cierre19/10/2026

El usuario informó reemplazo físico US-015→HC-SR04 y mejora notable. Se auditó
compatibilidad con el código real y decidió expresamente no modificar el driver.
Conservar nombres/API us015, tiempos, errores, captura secuencial y limpieza.
No implementar las mejoras opcionales expuestas en la auditoría como si fueran
pendientes autorizados. Ver docs/pruebas/18-hc-sr04-compatibilidad.md.
La mejora es cualitativa del equipo: no inventar precisión, duración, pruebas
de reconexión ni validación completa de seis tareas/memoria. El agente no probó
hardware. Las confirmaciones históricas del US-015 siguen siendo históricas.

Leer docs/arquitectura-actual.md y docs/funcionamiento-actual.md para el estado
implementado. arquitectura_freertos_completa.md conserva la especificación base
con una nota de cierre; sus preguntas abiertas se concretaron en el protocolo
y el informe. El usuario autorizó documentar, hacer commit y push de este cierre
en feature/arquitectura-freertos, incluyendo la integración ya realizada.

## Arquitectura de aplicación vigente - 19/10/2026

Leer docs/referencias/arquitectura_freertos_completa.md, el informe de contraste
actualizado, docs/protocolo-uart.md y docs/pruebas/17-integracion-uart-final.md.
La implementación sigue las prioridades Botón3, Periódica2, LED2, Control1,
RX1 y TX1. IRQ siguen5; no aplicar la propuesta UART/EXTI6. No crear otro mutex
de sensor en App ni bloquear indefinidamente los encolados.

El usuario pidió implementar las brechas del contraste y autorizó concretar
GET_STATUS/SET_THRESH con MEAS/STATUS/ACK/ERR. Default APP_APLICACION_COMPLETA=9:
seis tareas creadas en App; UART driver no crea tareas y expone procesamiento
de una trama. Modo8 conserva cuatro tareas sin UART;1..7 ensayos excluyentes.
Estado privado inicializado antes del scheduler, único escritor operativo Control;
origen de válida separado del último intento. ID por admisión de solicitud,
orden modular; q_eventos4 con espera máxima20ms/descarte contado y q_led1 overwrite.
Defaults200/600mm, semiperíodos100/250/1000ms; SET_THRESH valida20<=U1<U2<=4000
y recalcula LED. RX63caracteres/200ms, respuestas<=96bytes. No persistencia.

Actualización posterior al cierre62094f2: el usuario pidió esperar al publicar.
APP_EVENTOS_ESPERA_PUBLICAR_MS=20 en app_eventos.h gobierna sensor y comandos.
Sólo bloquea con cola llena, sin retener mutex del sensor; es adicional a
los200ms de adquisición. TX conserva espera0 y LED overwrite. Ver etapa19.

Actualización siguiente: el usuario pidió publicar ticks de Periódica. El
evento sensor agrega inicio_tick antes del driver, transmitido como último
campo sólo en tramas P (MEAS y ERR,SENSOR); B conserva formato. A1000Hz,
comparar3000ticks entre solicitudes; no es timestamp del TRIG ni de UART.
Evento tipado36bytes y cola4 ocupa16bytes adicionales; ver etapa20.

Pilas modo9: Botón/Periódica/Control/RX384palabras y LED/TX256. Heap12288 y
linker64K/20K conservados. Banco init con kernel real, sin scheduler y ports
simulados: modo9 actualizado con ticks heap libre/mínimo976bytes; falta medir high-water y carga
en placa. Build7/8/9, nueve modos sintácticos y pruebas C pasaron. No se cargó
firmware ni operó hardware; la aplicación final aún no tiene prueba física.
Sensor simplificado conserva su confirmación física previa. Ports, IOC, Core,
timers y prioridades IRQ sin cambios en esta integración.

Los bloques inferiores conservan historia; referencias a modo7 default,
comandos sólo temporales o UART creando tareas ya no describen modo9.

## Revisión docente vigente del plan - 17/10/2026

Leer docs/referencias/arquitectura-revisada-v2.pdf. arquitectura-base.pdf está DEPRECATED y el original se conserva en docs/referencias/historico/.

La aclaración aportada por Nacho permite que IOC/CubeMX administre los pines UART en main.h y que LED/otros dispositivos tengan macros privados en port.c. No imponer una prohibición universal de main.h a todos los ports; los headers públicos y la aplicación siguen sin operar hardware mediante HAL. Actualmente UART ya usa sus macros en MSP generado y no necesita main.h en su port. Las instrucciones históricas sobre prohibir main.h en los cuatro ports describen el pedido anterior, no esta regla docente actualizada. Si se cambia esa dependencia, revisar tests/ports/run.py por módulo.

Prioridades documentadas como PROPUESTA, todavía NO aplicadas: ensayo sensor3, UARTTX2, pruebaUART2, LED1 y botón1; aplicación final Periódica/Botón que adquiere3, Control/RX/TX2, LED1. IRQ sensor5; evaluar UART/EXTI6 en una etapa independiente, respetando NVIC3bits y límite FromISR5. No poner ISR que llama FreeRTOS en0..4. No cambiar firmware solo por leer el plan.

## Sensor simplificado vigente - 17/10/2026

Leer docs/pruebas/15-sensor-simple.md antes de seguir documentos de las etapas 12-14. Por pedido del usuario se quitaron resets RCC, API/fotos DIAG, ampliacion de eventos UART y conmutacion GPIO/AF en cada disparo. Conservar mutex, cola de fin de captura, timeout, limpieza y rechazo de wrap. La limpieza de diagnostico previa a comprobar ECHO alto se conserva. No reintroducir recuperaciones especulativas como arreglo de una señal fisica. El usuario busca codigo simple que pueda comprender y defender. Build y pruebas de software pasaron. El 18/10 el usuario aclaro que el problema era la superficie apuntada y que el sensor siguio funcionando correctamente: la revision simplificada tiene confirmacion en placa del usuario. No seguir marcandola sin probar; no atribuirle exactitud o duracion no informadas. El agente no carga firmware ni controla hardware sin pedido.

## Forma de trabajo

Trabajar en español, por etapas pequeñas, explicando quién ejecuta, qué espera y qué información entrega cada módulo. El equipo quiere comprender el código para defenderlo. No implementar todo de una sola vez. Las consignas son referencia académica; las solicitudes actuales del usuario determinan el trabajo autorizado.

VS Code y CubeIDE abren la misma carpeta local. Codex edita; CubeIDE compila, programa y depura. Git guarda versiones y GitHub las comparte. Guardar y refrescar CubeIDE antes del build. No versionar Debug/, Release/ ni metadata del workspace.

## Estado actual

Base STM32CubeIDE 1.19.0, STM32F103C8T6 y STM32CubeF1 V1.8.7. HSI 8 MHz, sin PLL. Linker: 64 KB Flash y 20 KB RAM. Mapeo aplicado en Obligatorio.ioc y comprobado con carga/exportación de CubeMX. Los fuentes Core ya se regeneraron con las inicializaciones GPIO, TIM1, TIM3 y USART2, y el ejecutable se actualizó a las 11:55 del 14/10/2026 tras el build informado por el usuario. Falta verificar este nuevo mapeo en hardware. FreeRTOS CMSIS_V1 y Proyecto/ están incorporados para la prueba del LED. Tick 1000 Hz, heap 8192 bytes, pila de prueba 256 palabras. HAL timebase en TIM4; SysTick para el kernel. El driver de LED y su port operan PB12; app_prueba_led.c prueba nueve retornos de API al inicio y luego una secuencia visual. app_init() se llama en RTOS_THREADS y defaultTask se elimina. Build Debug del agente sin errores ni warnings; el usuario confirmó que la placa ejecuta el patrón visual de la prueba tras el ajuste NVIC; informó brillo tenue. No se inspeccionaron todavía los contadores ni el margen de pila. Ver docs/pruebas/01-led.md.

El usuario confirmó compilación sin errores ni warnings y depuración con OpenOCD externo por SWD. No atribuir esta confirmación a una prueba nueva del agente. OpenOCD reportó 256 KiB y device id 0x10010414; no inferir solo de ello el modelo físico ni ampliar el linker sin verificarlo.

## Mapeo definitivo

| Función | Pin y configuración prevista |
| --- | --- |
| US-015 TRIG | PA6 / TIM3_CH1, pulso por hardware |
| US-015 ECHO | PA10 / TIM1_CH3, captura de entrada |
| LED externo | PB12, activo en alto, inicialmente apagado |
| Pulsador | PB13 a GND, pull-up interno, EXTI13 ambos flancos para antirrebote |
| UART | USART2: PA2 TX y PA3 RX |
| ST-Link | PA13 SWDIO, PA14 SWCLK, GND común |

ECHO -> slider -> 10 kOhm -> nodo PA10; nodo -> 18 kOhm -> GND. Común del slider hacia 10 kOhm, un contacto a ECHO y el otro libre. Abierto simula ausencia de eco y la entrada permanece baja. LED: PB12 -> 330 Ohm -> ánodo, cátodo a GND.

Montaje reportado: STM32 a 3,3 V desde ST-Link; US-015 a salida marcada 5 V del mismo programador hacia protoboard; GND común. Confirmar los 5 V reales y que el sensor reconoce TRIG a 3,3 V. El pin 5 V de la STM no genera 5 V al alimentarla solo con 3,3 V. No unir otra fuente sin revisar el montaje.

## Configuración inicial del mapeo

El .ioc asigna LED en bajo, botón pull-up con flanco descendente, USART2 9600/8N1, captura TIM1_CH3 directa y PWM TIM3_CH1. Timers PSC=7, ARR=65535 a 8 MHz: cuentas de 1 microsegundo. TIM3 tiene pulso cero hasta implementar el disparo; completar modo de un pulso y duración con el driver, no arrancar PWM continuo para medir. Las IRQ NVIC de EXTI/captura/UART se activarán con sus handlers y sincronización. SYS está en JTAG_5_pins, manteniendo SWD y reservando PA15/PB3/PB4 para evitar generar NOJTAG. Comprobar fuentes tras regenerar.

## Arquitectura y requisitos

Leer docs/referencias/consigna.docx y arquitectura-base.pdf. Los pines de este archivo sustituyen los antiguos del PDF.

- Nuestro código: Proyecto/App/Inc y Src; Proyecto/Drivers/{led,us015,boton,uart}/Inc y Src. Drivers/ de ST permanece separado. Configurar include paths y comprobar participación de nuevos .c en el build.
- Aplicación -> API pública del driver -> port -> HAL. No incluir HAL ni exponer handles en tareas o headers públicos. Estado privado, tipos opacos cuando corresponda.
- Archivos generados: editar dentro de USER CODE y revisar regeneración. HAL_MspInit actual no contiene __HAL_AFIO_REMAP_SWJ_NOJTAG(). No añadirla como arreglo preventivo: SmartHouse tuvo problemas reportados con ella. Reservar PA15/PB3/PB4 y revisar errores antes de modificar depuración.
- Seis tareas propuestas: Periódica, Botón, Control, LED, UART RX y UART TX. El número es una decisión de diseño, no una exigencia literal.
- Periódica cada 3 s con vTaskDelayUntil; botón agrega lectura sin reiniciar calendario. Usar la misma rutina de adquisición desde ambos contextos.
- Driver US-015: mutex privado durante transacción completa, evento/semáforo de eco distinto, espera bloqueante con presupuesto total de timeout. Timer mide pulso; tick de FreeRTOS no mide microsegundos. Liberar mutex, cerrar captura y descartar avisos tardíos en éxito/error. Resolver desborde del timer.
- Control es dueño del estado/configuración; resultados y comandos llegan por q_eventos. q_led de longitud 1 conserva la orden vigente mediante sobreescritura.
- UART RX por ISR entrega bytes a cola; parser fuera de ISR. Todas las transmisiones usan cola TX de tramas completas copiadas y una tarea transmisora. UART asíncrona con espera FreeRTOS; sondeo HAL no equivale a bloquear la tarea.
- ISR breve, APIs FromISR, prioridades NVIC compatibles con FreeRTOS. Sin HAL_Delay tras scheduler para temporizar tareas, sin busy waiting ni globales compartidas como canal principal.
- LED driver enciende/apaga/alterna; la tarea administra el tiempo. Adaptar port de práctica 4: PC13 era activo en bajo; PB12 externo es activo en alto.
- Verificar antirrebote y pulsación mantenida, coincidencia de lectores, timeout, reconexión, tramas inválidas y colas llenas. Comprobar RAM, heap y margen de stacks.

## Parámetros aún propuestos

Distancias en mm: <200 a 5 Hz (semiperíodo 100 ms); 200 a <600 a 2 Hz (250 ms); >=600 a 0,5 Hz (1000 ms). LED apagado hasta primera medida válida. Ante fallo conservar última medida y frecuencia válidas e informar error/antigüedad.

El usuario autorizó UART RX/TX con comandos temporales de prueba. El protocolo final y los parámetros del sistema siguen pendientes del equipo; CONFIG de ensayo no los modifica. El mapeo base conserva USART2 9600/8N1 y PA2/PA3 reservados. Validar prioridades, colas y tiempos cuando se retome.

## Etapas y verificación

1. Tarea de prueba con driver del LED y esperas FreeRTOS.
2. US-015 y medición cada 3 s.
3. Control, eventos y LED por cola.
4. Botón EXTI, antirrebote y acceso concurrente.
5. UART TX y segunda placa.
6. UART RX, parser y comandos.
7. Errores, recuperación, documentación y defensa.

Entregables: fuentes, diagrama, protocolo y decisiones. Registrar uso real de IA y pruebas; no inventar resultados. Consigna: entrega 20/10/2026 hasta 21:00 y defensa 21/10/2026. Consultar contradicción de máximo de integrantes si afecta al equipo.

## Pruebas por etapas

La prueba LED_SENSOR_BOTON está seleccionada mediante app_pruebas_config.h: crea las tareas independientes LED, sensor y pulsador. Ver docs/pruebas/05-boton.md. Se conservan APP_PRUEBA_LED y APP_PRUEBA_SENSOR para aislar ensayos. Ver docs/pruebas/03-led-sensor.md. No usar HAL_Delay tras iniciar scheduler. El contrato y la lógica de LED se mantienen libres de HAL; solo port_led.c incluye STM32 HAL directamente y define su mapeo privado. app_led_prueba y app_led_task_handle son diagnóstico del ensayo, no un canal principal entre tareas. Mantener anotadas pruebas físicas pendientes; no confundir compilación con validación en placa. TIM4 ahora queda reservado para HAL y no debe reutilizarse para el sensor. La PC con PuTTY es el extremo remoto que el usuario desea usar; aún hay que confirmar cómo se conecta a PA2/PA3 y si el docente acepta esa variante. ST-LINK/V2 estándar no tiene VCP: no afirmar que UART pasa por SWD.

La placa usada reporto 3 bits NVIC (0xE0) al iniciar FreeRTOS. Se adapto CMSIS/HAL y FreeRTOS con OBLIGATORIO_NVIC_PRIO_BITS=3U en Debug/Release, prioridad minima y tick 7, limite FromISR 5. Mantener configASSERT. Revisar la adaptacion de stm32f103xb.h tras regenerar bibliotecas. Ver docs/pruebas/01-led.md; patrón visual confirmado por el usuario después de compilar y cargar la corrección.

## Etapa US-015 implementada

Ver docs/pruebas/02-us015.md. Driver us015 con mutex privado y cola de fin de
captura; API us015_leer modifica resultado solo en exito y su presupuesto
incluye mutex/recuperacion. Ensayo cada 3 s, presupuesto 200 ms. Port TIM1 a
1 MHz: CH3/TI3/PA10 captura subida y luego bajada, cambiando CC3P en ISR. CH4 esta deshabilitado en la revision del 15/10 tras observar CCR3=CCR4 en hardware. TIM1_UP
rechaza wrap; no convertir eco largo a distancia corta por resta modulo.
Sin subida al wrap: SIN_ECO; con subida: RANGO. Timeout sin bajada:
ECO_INCOMPLETO. Intervalo entre disparos 100 ms, espera de aviso max100 ms.
TIM3 OPM/PWM2, ARR51 CCR1=2, genera 50 us alto; cancelar fuerza fase baja.
La configuracion fina del sensor se aplica en el port tras MX_TIM_Init.

Estado UART archivado en experimental/uart-tx (no vigente en main): API que copia tramas a cola4x96; tarea unica priority2/stack256,
HAL_UART_Transmit_IT y semaforo de fin con timeout250ms. Solo port incluye
HAL; sin DMA, AbortTransmit no sondea. IRQ sensor y UART priority5, handler
propio en USER CODE y GenerateHandler=false en ioc. RX no implementado.
La tarea sensor priority1/stack512 mantiene diagnostico app_sensor_prueba,
con ultimo dato valido separado del estado del intento. Formato TEST es
temporal. PuTTY y adaptador USB-UART se posponen por pedido del usuario.
No asumir UART a traves del ST-Link/SWD. No cargar firmware sin solicitud.

Hooks RTOS ya informan app_rtos_error, independientes de las pruebas. Se
conservan ambos ensayos y el modo LED_SENSOR crea ambos concurrentemente. Las pruebas ARM
del C real en tests/us015 tienen RTOS/ports o registros/HAL simulados: 50+41
comprobaciones pasaron. No atribuirlas a hardware. Sensor con lectura y recuperación mostradas por el usuario; estabilidad,
matriz completa del slider y serial pendientes; no inventar resultados ni confundir SIN_ECO con una
causa fisica identificada. El ensayo del LED si fue confirmado por el usuario.

Revision 15/10: pruebas de hardware con CPU pausada y pulsos TRIG temporales registraron ambas capturas duales iguales. CH3 en ensayos separados detecto subida y bajada en instantes distintos. Se cambio el port a CH3 secuencial, IC3F4 y diagnostico port_us015_diag. El usuario mostró luego US015_OK, 135 mm / 792 us y recuperaciones=1 tras un desborde; no afirmar estabilidad continua ni causa física del fallo aislado. El agente restauro registros y dejo la CPU pausada; no flasheo.

Modo combinado 15/10: tareas LED y sensor prioridad1, UART TX prioridad2;
se mantienen secuencia visual fija, período sensor3s y heap8192. El LED no
depende aún de la distancia. app_heap_libre_tras_init_bytes es una foto del
heap al finalizar app_init. Prueba simultánea física pendiente; no cargar
firmware sin solicitud.

Diagnóstico confirmado 15/10: CPU corriendo, seis checks de init correctos,
181 y luego 190 intentos todos ECHO_ALTO, PA10 alto (IDR=0xDF1F), diag INACTIVO.
La precomprobación del driver evitaba llegar al port y actualizar razon.
Corregida: resultado interno de inicio explícito, LISTO/ERROR_INIT y bool de
init en port; resultado_init/sensor_inicializado/tarea_iniciada
en app. Contadores persistentes de capturas, ausencia, desbordes y rechazos.
Ver docs/pruebas/04-inicio-sensor.md. No afirmar que la señal física alta se
resolvió por esta corrección. Captura por cambio de polaridad sin cambios.
Pruebas ARM: 52+57; hardware de la revisión nuevo pendiente de carga del usuario.

Etapa botón 15/10: driver boton opaco, port PB13 activo bajo y EXTI15_10
prioridad5. Ambos flancos; semáforo binario + contador/tick ISR. Antirrebote
30 ms en la tarea, presión y liberación estables, sin autorrepetición ni
evento al iniciar apretado. API esperar 1..1000ms, presupuesto incluye mutex,
salida intacta ante timeout/error. Un consumidor habitual, sin historial.
Sin tarea interna: prueba_boton prioridad1/pila256. Solo cuenta; no agrega
lecturas todavía. Default LED_SENSOR_BOTON=5; BOTON=4 aísla el ensayo.
Guarda preScheduler para evitar FromISR antes de la validación NVIC;
scheduler suspendido después de arrancar sí registra cambios. Handler en
USER CODE y GenerateHandler=false en ioc. Configuración fina en port; no
editar generación de main ni regenerar para este ensayo. Build Debug0/0,
65 checks ARM con dobles pasaron; cinco modos verificados sintácticamente.
No se accedió a hardware durante esta etapa: usuario corría LED+sensor.
No afirmar todavía verificación física del pulsador ni márgenes de pila.

Estado confirmado por el usuario antes de publicar, 15/10: prueba simultánea LED/sensor funcionando; tras desconectar/reconectar y cargar no logró reproducir el episodio ECHO alto. Causa física pendiente. Confirmó también que la prueba del pulsador funcionó en placa. No inferir valores de contadores, matriz exhaustiva, exactitud ni márgenes de memoria a partir de esas confirmaciones. La siguiente lectura adicional por pulsación corresponde a aplicación, no al driver, y aún no se implementó.

## Historial: retirada de UART (sustituido por la etapa siguiente)

Pedido explícito del usuario 15/10: retirar UART por falta de comprensión
del código. Guardado en rama experimental/uart-tx desde 0f4dff1. No reintroducir
driver, tarea ni protocolo mientras esta decisión esté vigente. Explicar y
definir el diseño con el usuario/equipo antes de retomarlo. El código HAL y
el mapeo/inicialización base USART2 se conservan; no hay envíos ni IRQ UART
activada en main. La aplicación del sensor no depende de UART ni tiene
fallos_serial/uart_inicializada. Ver docs/pruebas/06-uart-aplazada.md.
Build limpio0/0 y 38+57 checks sensor pasaron. Botón y LED sin cambios.
Las menciones anteriores de UART implementada son historia de la rama
experimental, no describen la versión vigente de main. No flashear sin pedido.

## Estado vigente: UART RX/TX y diagnóstico temporal

El usuario pidió reintegrar UART y autorizó explícitamente PING, ECO texto,
ESTADO y CONFIG0..100 como comandos TEMPORALES. CONFIG solo es una variable
de ensayo en RAM. No implementar comandos de control finales por inferencia.
PC/PuTTY es el extremo remoto elegido; hace falta USB-UART TTL3,3V:
PA2TX->RX, PA3RX<-TX, GND común; no asumir UART sobre ST-Link/SWD.
Consulta de puertos COM no devolvió ninguno presente; enlace físico pendiente.

Ver docs/pruebas/07-uart-rx-tx.md y tests/uart. Driver propio opaco, TX cola4x96
copiada y tarea priority2/stack256, IT+semáforo250ms; RX IT1byte ->cola64 con
secuencia, presupuesto total incluyendo mutex. ISR sin parser. Pérdida o error
marca discontinuidad; app descarta hasta fin de línea. El port rearma RX tras
errores y no aborta TX por errores RX. Cancelar TX no debe borrar pending del
vector compartido con RX. Arranque RX desde tarea, después del scheduler.
Aplicación prueba_uart priority1/stack512, parser63chars CR/LF/CRLF con timeout
interbyte1000ms y descarte; PuTTY local line editing Force on. Tarea app posee
estado temporal y recibe copias de sensor/botón por cola4; no lee diagnósticos
globales de otras tareas. Envía sin esperar cola TX llena y cuenta descartes.

Default APP_PRUEBA_TODO_UART=7; UART=6 aísla; cinco modos anteriores conservados.
Heap RTOS12288 en header y IOC (antes8192); linker64K/20K conservado. Registrar
heap/pilas reales mediante diagnósticos. No flashear sin pedido. En esta etapa
no se accedió a la placa ni se cambió el comportamiento LED/botón/sensor.
385checks UART (126driver/45port/214parser) y regresiones sensor38+57/botón50+15
pasaron con dependencias simuladas; siete modos pasan syntaxcheck con Werror.
No afirmar pruebas físicas ni scheduler concurrente validado por esos checks.
La retirada anterior y referencias a heap8192/UART sin RX son historia.

## Diagnóstico posterior: HSI al arrancar

El usuario mostró Error_Handler <- SystemClock_Config:184 <- main:93;
falla HAL_RCC_ClockConfig antes de periféricos/app_init. Leyó CR0x20000,
CFGR0x3f00, FLASH_ACR0. HSION/HSIRDY están en cero. HAL OscConfig asume HSI
activo si SWS lo indica y solo calibra; ClockConfig rechaza HSIRDY=0.
Agregado helper arranque_asegurar_hsi en main USER CODE: habilitar HSION,
esperar máximo100000 comprobaciones preScheduler sin depender de tick, guardar
arranque_reloj_diag y Error_Handler si no responde. Mantener reloj8MHz y HAL.
15checks ARM pasaron; carga y confirmación físicas pendientes del usuario.
Ver docs/pruebas/08-arranque-hsi.md. No asumir origen físico del registro anómalo.

La sesión GDB del usuario conectaba ::1:3333, PID de VS Code; el OpenOCD leído
directamente por el agente era 127.0.0.1:6666 y no coincidía. No inferir firmware
distinto ni leer/escribir ese target como si fuese la sesión del usuario.
No se modificó ejecución ni firmware físico. Banco adicional del agente con
kernel/heap FreeRTOS reales y ports simulados pasó app_init:6tareas,2224bytes
libres; no es medición en placa ni prueba del reloj HAL.

## Pedido vigente: hardware privado de los ports

Clase_6.pptx leída, slides31–36: los ports conocen plataforma, pines, handles
y HAL; slide36 usa STM32 HAL directo y handle extern. Por pedido del usuario,
los cuatro ports ya no incluyen main.h ni headers de App. LED PB12, botónPB13
y ECHO PA10 tienen macros PORT_* privados en sus .c. No volver a usar macros
*_Pin/*_GPIO_Port generados de main.h desde Proyecto/Drivers.
No ocultar esa dependencia detrás de un board.h que incluya main.h.
Core generado mantiene sus defines e inicializa periféricos, TIM3/PA6 y UART
PA2/PA3; los ports conservan extern htim1/htim3/huart2 como infraestructura
STM32. No se cambió propiedad/inicialización de handles ni comportamiento.
No afirmar independencia del boot de hardware ni OSAL implementada.
tests/ports/run.py compila los4ports con main.h prohibido, revisa dependencias
transitivas y compara pines privados con IOC. Actualizar ambos al mover pines.
Ports con HAL simulada: boton15/sensor57/UART45checks pasaron; ver doc09.

El usuario decidió usar Arduino Uno como extremo remoto/puente desde el monitor
serial de la PC, en lugar de PuTTY. Firmware de Arduino no implementado aquí.
Pidió tener al sensor como mayor prioridad; se propuso sensor3/UARTTX2/resto1,
pero ese ajuste aún NO se aplicó. Esta refactorización no cambia prioridades.
