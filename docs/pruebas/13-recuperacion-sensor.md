# Recuperación del sensor y reproducción - 17/10/2026

**HISTORICO, SUSTITUIDO:** [sensor simple](15-sensor-simple.md). Se retiraron del firmware los resets RCC y la ampliacion DIAG; consultar el estado vigente antes de aplicar estas instrucciones.
**Revisión posterior:** [ECHO alto y reposo de TRIG](14-echo-alto-y-trig.md). El rearme por todos los errores de la versión anterior no resolvió el fallo; ahora es selectivo y el formato PIN/CNT amplió observación. Este documento conserva la etapa histórica.
## Qué está demostrado

Sin pausar la CPU, el usuario obtuvo subida900..902us, sin captura final, ECHO alto enIRQ y en la foto posterior, y desbordes repetidos. Al abrir slider obtuvo SIN_ECO con ECHO bajo; al cerrar volvió DESBORDE. No recuperó en esa prueba. Objeto aproximadamente10cm, con leve inclinación, según usuario. En muestras anteriores hubo123capturas válidas y luego28+9intentos consecutivos con desborde; en el arranque posterior solo1correcta.

Esto demuestra reintentos y cambio de señal al abrir/cerrar. No demuestra que el error físico sea de software, que el eco dure exactamente65,536ms, ni que el sensor necesite reinicio eléctrico. ECHO alto al atender el desborde desaconseja atribuir todo a una bajada antigua que el software no atendió: hay que contrastar tiempo y señal. La inclinación puede afectar la reflexión; no se la declara causa confirmada.

## Análisis y cambio aplicado

La ruta previa ya cancelaba captura, detenía timers, limpiabaSR/IRQ y descartaba la cola. Las pruebas anteriores recuperaban tras desborde simulado; por ello no se encontró evidencia de mutex retenido ni de un contador acumulándose sin volver a intentar.

La recuperación era parcial: no reconstruía el estado/configuración de los periféricos. Se reforzó ese contrato. Después de una lectura fallida, la próxima llamada bajo mutex y protección de IRQ detiene y resetea por RCC exclusivamente TIM1/TIM3, y vuelve a configurar prescalers, captura CH3 y TRIG PWM2/OPM. No reinicia STM32, RTOS ni el móduloUS-015. Acumulados se conservan. No dispara si el rearme falla ni si se agotó el presupuesto. La marca queda pendiente y permite otro intento posterior. No se resetean timers tras lecturas exitosas. No cambia pinout, baudios, período3s, prioridades ni presupuesto200ms.

Es una corrección de robustez ante estado persistente del periférico, NO una causa física demostrada del registro actual. Si el módulo sigue produciendo un pulso alto largo con configuración correcta, seguirá devolviendo error; no se fabrica una distancia ni se amplía el rango para ocultarlo.

## Diagnóstico actualizado

```text
DIAG ECO r=DESBORDE sub=901 baj=0 us=0 ms=66
DIAG PIN irq=1 ahora=1 flags=0x17
DIAG CNT ok=1 desb=18 sin=0 rear=17
```

Ejemplo, no medición nueva. ms mide la llamada con tickRTOS e incluye acceso, rearme, recuperación temporal y planificación. Con un solo lector y período3s, desborde debería caer alrededor de65..67ms más retrasos de servicio; no tratar67ms como un límite rígido. Diferencias grandes o sistemáticas requieren revisar relojes, PSC/ARR y latencia. Tick y timer no son instrumentos independientes del oscilador: el osciloscopio sigue siendo la referencia física.

rear cuenta reconstrucciones exitosas, no capturas correctas ni recuperaciones físicas del sensor. alto sigue disponible en el diagnóstico del debugger, pero esa columna serial se reemplazó por rear para mantener3líneas y4tramas por intento. fallos_rearme está disponible en port_us015_diag y en la APIfoto; r=ERROR_INIT permite advertir un rearme fallido por serial. La API es observacional y su foto no está ligada atómicamente a una lectura con múltiples lectores.

No cambiar a USART/EXTI6 ni sensor3 durante esta comparación: serían otras variables. No alargar la ventana para convertir un pulso de ausencia de retorno en medida válida. Un pulso correcto a10cm está en torno a588us, más el tiempo de arranque del módulo;50us deTRIG coincide con la rutina del fabricante.

## Reproducción en placa por el usuario

1. Guardar/refrescar, terminar el debug anterior y cargar ELF/símbolos nuevos. Iniciar Running conF8. Sin Generate Code ni pausas durante el ensayo. Fijar una superficie plana perpendicular a20..50cm; mantener alimentación y cableado. Registrar versión/commit y elCOM.
2. Línea base: slider cerrado,20intentos (~60s). Guardar todo el texto. Se espera que ok avance si el montaje produce ecos válidos; rear no debe crecer durante una racha de éxitos.
3. Ausencia controlada: abrir slider antes de la siguiente medición y dejar5intentos (~15s). EsperarSIN_ECO; sin y rear aumentan. Cerrar con la misma superficie sin reiniciar nada. Registrar10intentos. Recuperación física: vuelve TEST MEDICION y ok avanza. Una vez recuperado, rear deja de crecer. Si no hay retorno válido no existe plazo garantizado de recuperación física.
4. Desborde/acústica: con slider cerrado, retirar el objetivo o inclinarlo para perder el retorno. La salida puede serSIN_ECO oDESBORDE según el módulo; no forzar una etiqueta específica. Después restaurar el objetivo perpendicular y registrar10intentos. Repetir el ciclo5veces, sin apagar la placa.
5. Tras probar sensor aislado de tráfico manual, repetir conPING ocasional y pulsaciones. El botón actual solo cuenta; no pide lecturas. Comparar deltas deok/desb/sin/rear, comandos y fallosUART.

No usar el slider para fabricar flancos a mitad de un pulso y luego afirmar que su distancia es real. Si se prueba un corte en vuelo como ensayo de error, descartar ese intento y evaluar los posteriores. No conducirPA10 como salida ni realimentar un pinECHO del sensor para simular un reset.

## Si sigue fallando

Copiar mínimo10grupos conms yrear, antes/después de restaurar el objetivo. Si ms≈66, irq=ahora=1 y rear aumenta en cada intento, el software sí reconstruye los timers pero no recibe un pulso válido: comprobarTRIG/ECHO y alimentación reales. No afirmar que el sensor físico está averiado solo con esos datos. Con instrumento: medirTRIG enPA6 (50us), ECHO del módulo yPA10 después del divisor; comprobar5V/GND bajo carga. Un nivel alto sostenido o pulso tardío en ambos puntos apunta al módulo/retorno/alimentación; bajada válida enPA10 sin captura apunta al camino timer/IRQ/configuración. Si ms es anómalo, revisar temporización antes de variar prioridades.

## Reproducción automatizada y límites

python tests/us015/run.py:67checks, incluidos fallo de rearme sinTRIG, reintento posterior, salida válida conservada, estado periférico persistente INYECTADO que solo se libera al reconstruir, repetición de ecos largos que siguen siendo errores y duración de espera. La misma prueba aplicada al driver anterior338a302 en una copia temporal falla en el primer pedido de lectura tras el estado persistente inyectado (línea216); con el driver nuevo pasa. Esta inyección demuestra el contrato nuevo; no prueba que ese estado sea la causa física observada.

python tests/us015/run.py --port:75checks, incluidos reinicio/reconfiguración y conservación de acumulados/ausencia de avisos fabricados, fallo de configuración y recuperación posterior. Hardware/RTOS son dobles; no simula las formas de onda ni el efecto eléctrico real del resetRCC.

CompilaciónDebug:0errores/0warnings; text40196,data192,bss15784. Siete modos pasan sintaxis-Wall-Wextra-Werror; cuatro ports y coherencia de pines pasan. Longitud máxima DIAG ECO84bytes y CNT71bytes para uint32máximo, por debajo de96. Se conserva envío no bloqueante con conteo de pérdidas y un únicoTX. No se ejecutó hardware desde el agente; carga y resultado en placa pendientes del usuario.

## Fuentes

Ficha US-015V2.0: https://www.dbuelectronics.cr/img/cms/PDF/US-015%20Ultrasonic.pdf (TRIG>10us, rutina50us, medición por anchoECHO; no especifica aquí una garantía de recuperación del módulo para cada condición acústica). Implementación HAL STM32F1 y macros RCC incluidas en el proyecto. Registros seriales del usuario de esta sesión. No se usa información de otro modelo de sensor como garantía delUS-015.
