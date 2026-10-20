# Obligatorio de Sistemas Embebidos

Leer primero CONTINUAR.md y SINCRONIZAR.md. Estado vigente19/10/2026:
**sólo existe la aplicación final de seis tareas; no hay selector de modos**.
La instrucción actual del usuario sustituyó la conservación de ensayos.
El contexto anterior está archivado en
[docs/historico/instrucciones-antes-limpieza-19-oct.md](docs/historico/instrucciones-antes-limpieza-19-oct.md).
Es historia, no una orden para restaurar código retirado.

## Forma de trabajo

- Trabajar en español y explicar quién ejecuta, qué espera y qué entrega cada
  módulo. El equipo necesita comprender y defender el código.
- VS Code y CubeIDE abren la misma carpeta. Tras retirar fuentes: guardar,
  refrescar F5 y Clean Project/Build Project; no editar makefiles generados.
- No cargar firmware ni controlar placas/depuración sin pedido explícito.
  No atribuir compilación, emulación o tests a validación física.
- No versionar Debug/, Release/, build/, metadata, perfiles/rutas personales.
  Conservar .settings/stm32cubeide.project.prefs fuera del cambio de firmware.
- Fuentes de referencia académica: docs/referencias/consigna.docx y
  arquitectura_freertos_completa.md. Para el código actual mandan
  docs/arquitectura-actual.md, funcionamiento-actual.md y protocolo-uart.md.
- Entrega académica20/10/2026 hasta21:00; defensa21/10. No resolver por
  inferencia la contradicción de cantidad de integrantes de la consigna.

## Aplicación actual

App sólo contiene arranque, adquisición, Control, integración de tareas,
protocolo, encuadre serial y bucle TX. Se retiraron app_prueba_*, el selector
app_pruebas_config.h, comandos temporales y el ensayo directo del sensor ESP.
No reintroducirlos para ejecutar la versión final. Las pruebas automatizadas
de tests/ siguen fuera del firmware y se conservan.

- Tareas: Botón3, Periódica2, LED2, Control1, RX1 y TX1.
- Pilas: Botón/Periódica/Control/RX384palabras; LED/TX256.
- Periódica lee al comenzar y luego usa vTaskDelayUntil cada3000ticks.
  Botón usa la misma adquisición sin reiniciar calendario ni guardar backlog.
- Único mutex de sensor privado del driver; no agregar otro en App.
- q_eventos4, elemento32bytes. Envío con espera máxima20ms mediante
  APP_EVENTOS_ESPERA_PUBLICAR_MS. Vencimiento: descarte contado; no reintento.
  El mutex del sensor ya está libre; publicación suma hasta20ms a lectura200ms.
- Control es único dueño operativo del estado, inicializado antes del scheduler.
  Última válida y último intento con orígenes separados, IDs por admisión,
  comparación modular con separación menor a2^31 solicitudes.
- q_led1 con overwrite; error conserva última válida/frecuencia, sin válida OFF.
- GET_STATUS consulta cache. SET_THRESH valida20<=U1<U2<=4000 y recalcula LED.
  Defaults200/600mm, semiperíodos100/250/1000ms; sin persistencia.
- Diagnóstico de inicio_tick retirado tras la comprobación del usuario.
  MEAS y ERR,SENSOR terminan con el origen P/B; STATUS conserva antigüedad.
- serial_linea.c: ASCII imprimible,63caracteres, CR/LF/CRLF, plazo200ms;
  descarta hasta terminador tras daño. No hay PING/ECO/ESTADO/CONFIG.
- UART: RX64 elementos con secuencia; TX4 tramas copiadas de hasta96bytes;
  productores TX con espera0. Tarea TX creada en App, IT y fin hasta250ms.
  uart_procesar_tx consume una trama; driver no crea tareas ni aborta RX al cancelar TX.
- Diagnósticos son fotos para debugger, no canales entre tareas.

## Sensor y hardware

El usuario reemplazó físicamente US-015 por HC-SR04 y reportó mejora notable.
La auditoría está en docs/pruebas/18-hc-sr04-compatibilidad.md. Decidió conservar
driver/API/rutas us015 sin cambios. No aplicar guardas, reclasificación de
errores ni recuperación especulativa por leer esa auditoría.

Conservar mutex, cola de fin1, timeout total, limpieza en todas las salidas,
rechazo de wrap y captura CH3 secuencial. TRIG50µs, mínimo100ms entre disparos,
TIM1 a1MHz/16bits, ventana65,536ms desde armado. Overflow sin subida SIN_ECO,
con subida RANGO; timeout software con subida ECO_INCOMPLETO. ECHO alto previo
impide disparo. No reintroducir reset RCC, captura dual ni conmutación GPIO/AF
por intento. Las etapas12–14 son historia sustituida por sensor simplificado.
La mejora del HC-SR04 es cualitativa: no inventar precisión, duración o matriz
completa. Las confirmaciones físicas previas del US-015 se conservan como historia.

| Función | Mapeo |
| --- | --- |
| TRIG | PA6 / TIM3_CH1, PWM2/OPM |
| ECHO | PA10 / TIM1_CH3 |
| LED activo alto | PB12 →330Ω→ánodo; cátodo GND |
| Botón activo bajo | PB13 a GND, pull-up, EXTI13 ambos flancos, antirrebote30ms |
| UART | USART2 PA2TX / PA3RX,9600/8N1 |
| SWD | PA13 SWDIO, PA14 SWCLK, GND |

ECHO→slider→10kΩ→PA10; PA10→18kΩ→GND. Montaje previo: STM32 a3,3V desde
ST-Link y sensor desde salida marcada5V. No inferir5V reales ni que el pin5V
de STM32 genere5V al alimentarla sólo a3,3V. No unir otras fuentes sin revisar.
NodeMCU D5/GPIO14 RX←PA2, D6/GPIO12 TX→PA3, GND común; USB115200.
ST-Link/V2 estándar no tiene VCP; no afirmar UART por SWD.

## Plataforma y capas

STM32CubeIDE1.19.0, STM32F103C8T6, CubeF1V1.8.7, HSI8MHz sin PLL.
Linker64KiB Flash/20KiB RAM, heap12288, tick1000Hz. TIM4 para HAL y SysTick
para kernel. OpenOCD externo usa127.0.0.1; ver tools/openocd/README.md.
No ampliar linker por el reporte de256KiB/device id del depurador.

App → API pública → port → HAL. Sin HAL/handles públicos en App. Los ports
conocen pines y handles; macros LED/botón/ECHO privados, UART generado en MSP.
La aclaración docente permite main.h por módulo; no imponer una prohibición
universal nueva. Hoy los ports no lo necesitan y tests/ports verifica eso.
Actualizar test e IOC al mover pines. Generados: editar sólo USER CODE.
No agregar __HAL_AFIO_REMAP_SWJ_NOJTAG preventivamente; reservar PA15/PB3/PB4.

NVIC efectivo3bits, mínimo/tick7 y límite FromISR5. IRQ sensor/UART/botón5;
no usar0..4 en ISR que llama FreeRTOS ni aplicar propuesta UART/EXTI6 por leer
el plan antiguo. Mantener configASSERT y adaptación del header CMSIS al regenerar.
Sin HAL_Delay después del scheduler, espera activa ni globales como canal principal.

## Verificación y Git

El usuario pidió código explicado y cierre final: docs/cierre-final-desarrollo.md
incluye producto, trabajo/IA, flujo, lectura de fuentes y validación. Se
comentaron los31fuentes/headers propios de App/drivers/ports sin cambiar tokens
de código ni imagen binaria.1452checks C +20de init y capas/ports pasaron.

python tests/app/build.py compila la única versión en build/verificacion-final.
tests/app conserva Control/adquisición/tareas/protocolo/final y banco init del
ELF con kernel real/ports simulados, sin scheduler. Drivers tienen bancos separados.
Ensayo cerrado en docs/pruebas/24-eventos-cola-uno.md: longitud4 restaurada.
Heap init992bytes en build aislado; el banco con ELF local de CubeIDE dio1000bytes.

Confirmación posterior del usuario: la aplicación mide en placa, responde
al botón y periódicamente, responde comandos, se recupera de errores del
sensor y detecta comandos inválidos. No seguir marcando esas funciones sin
probar. No inferir duración, precisión ni valores de memoria no aportados.
Primera captura física de memoria en etapa23: usuario informó unos5minutos,
botón repetido, Periódica, comandos erróneos y GET_STATUS. Mínimos de pila
P287/B286/C214/LED204/RX277/TX176palabras; reserva384 salvo LED/TX256.
Heap init1000 y mínimo copiado1000bytes; app_rtos_error ninguno.69pulsaciones,
3errores_comando,1comando procesado,114tramas encoladas/enviadas; descartes
y fallos mostrados en cero. No confundir heap mínimo copiado con heap actual
ni atribuir cobertura a SET_THRESH/saturación/encuadre no informados en esta corrida.
tools/openocd/memoria.gdb usa diagnósticos existentes sin cambiar firmware.
El usuario pospuso memoria y confirmó que cola1 funcionó sin problemas
observados. Pidió restaurar4 por conservadurismo: no reabrir el ensayo ni
marcarlo pendiente de prueba. No inferir contadores, duración o carga no aportados.

Rama de trabajo docs/arquitectura-funcionamiento-protocolo. La anterior
feature/arquitectura-freertos volvió a62094f2 por pedido del usuario; la
rama documental conserva la versión limpia. Base previa publicada6a05a74;
el usuario pidió publicar el cierre de comentarios/memoria/LaTeX en esta
rama. Consultar git log y la rama remota para identificar el commit final.
No asumir autorización de futuras publicaciones por este pedido ya completado.
No descartar cambios locales por sincronizar. Git guarda versiones, GitHub las
comparte; el chat no viaja, CONTINUAR.md conserva el estado de trabajo.
