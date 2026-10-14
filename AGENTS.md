# Obligatorio de Sistemas Embebidos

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
| Pulsador | PB13 a GND, pull-up interno, EXTI13 descendente |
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

Protocolo: texto 9600 bit/s 8N1, LF, hasta 96 bytes. MEAS, GET_STATUS, SET_THRESH, ACK y ERR. Completar campos STATUS, validaciones y ausencia de primera lectura. Segunda placa pendiente. Prioridades, tamaños de colas y timeouts 200 ms sensor/500 ms trama deben validarse.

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

La prueba LED está seleccionada como aplicación actual. No usar HAL_Delay tras iniciar scheduler. El contrato y la lógica de LED se mantienen libres de HAL; solo port_led.c la incluye a través de main.h. app_led_prueba y app_led_task_handle son diagnóstico del ensayo, no un canal principal entre tareas. Mantener anotadas pruebas físicas pendientes; no confundir compilación con validación en placa. TIM4 ahora queda reservado para HAL y no debe reutilizarse para el sensor. La PC con PuTTY es el extremo remoto que el usuario desea usar; aún hay que confirmar cómo se conecta a PA2/PA3 y si el docente acepta esa variante. ST-LINK/V2 estándar no tiene VCP: no afirmar que UART pasa por SWD.

La placa usada reporto 3 bits NVIC (0xE0) al iniciar FreeRTOS. Se adapto CMSIS/HAL y FreeRTOS con OBLIGATORIO_NVIC_PRIO_BITS=3U en Debug/Release, prioridad minima y tick 7, limite FromISR 5. Mantener configASSERT. Revisar la adaptacion de stm32f103xb.h tras regenerar bibliotecas. Ver docs/pruebas/01-led.md; patrón visual confirmado por el usuario después de compilar y cargar la corrección.
