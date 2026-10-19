# Reemplazo físico por HC-SR04 y auditoría de compatibilidad

19/10/2026. El equipo informó: «Sustituimos físicamente el sensor US-015 por
un HC-SR04 y observamos una mejora notable en el funcionamiento».
Se auditó código y documentación antes de modificar el driver. Tras conocer
los resultados, el usuario decidió **conservar el código sin cambios** y
documentar el estado para commit/push.

El sensor físico actual es HC-SR04. Los nombres `us015`, sus rutas, API,
macros, diagnósticos y códigos se conservan. El nombre del módulo software
no exige que el componente conectado siga siendo US-015.

## Alcance de la evidencia

- Observación física: reemplazo y mejora cualitativa reportados por el usuario.
- Auditoría: lectura de driver, port, configuración Core, adquisición/control,
  protocolo y tests existentes, más fichas de HC-SR04 y documentación ST.
- Sin archivos modificados durante la auditoría; sin build, tests nuevos,
  carga de firmware ni control de placa desde el agente.
- No se aportaron duración, precisión contra referencia, modelo/lote concreto,
  valores de contadores o matriz exhaustiva. No se infiere una causa definitiva
  del comportamiento anterior del US-015 a partir del reemplazo.

La mejora observada no se presenta como aceptación integral de las seis tareas,
colas, protocolos y márgenes de memoria. Las verificaciones software de la
[etapa17](17-integracion-uart-final.md) siguen vigentes en su alcance simulado.

## Código revisado

- [us015.c](../../Proyecto/Drivers/us015/Src/us015.c): mutex, presupuesto,
  separación entre disparos, conversión, rango, errores y limpieza de cola.
- [port_us015.c](../../Proyecto/Drivers/us015/Src/port_us015.c): TIM3/TRIG,
  TIM1/ECHO, polaridad, overflow, cancelación y diagnóstico.
- [us015.h](../../Proyecto/Drivers/us015/Inc/us015.h) y
  [port_us015.h](../../Proyecto/Drivers/us015/Inc/port_us015.h): contratos y estados.
- Core/Src/main.c, stm32f1xx_hal_msp.c y stm32f1xx_it.c: relojes,
  inicialización, PA6/PA10 y handlers que delegan ambos vectores TIM1 al port.
- App: app_adquisicion.c, app_integracion.c, app_control.c y app_protocolo.c.
- tests/us015/test_driver.c y test_port.c: cobertura existente con dobles.

## Tabla de compatibilidad

| Aspecto | Código actual | Resultado de auditoría |
| --- | --- | --- |
| TRIG | TIM3 a1MHz, PWM2/OPM, ARR51/CCR1=2:2µs bajos y50µs altos. | Cumple mínimo10µs de la ficha de referencia; conservar. |
| Ciclo | Mínimo100ms entre disparos reales, protegido por mutex. | Supera recomendación de más de60ms; aplica a ambos lectores. |
| ECHO | PA10/TIM1_CH3, captura subida y luego bajada, filtro4. | Compatible con duración HIGH; depende de atención oportuna de ISR para cambiar polaridad. |
| Base temporal | Prescaler según reloj APB, contador1MHz. | 1cuenta=1µs nominal; reloj no representable como MHz entero hace fallar init. |
| Overflow | ARR65535; ventana65,536ms desde armado de TIM1. | Se rechaza wrap; no convierte una resta modular en distancia corta. |
| Presupuesto | App200ms total; espera eco hasta100ms o remanente. | Incluye mutex y separación. Con IRQ operativa, TIM1 normalmente termina primero. |
| Pulso completo fuera de rango | Convierte y acepta20–4000mm. | Rechaza con RANGO, sin sobrescribir salida ni cache válida. |
| ECHO HIGH previo | ECHO_ALTO, sin TRIG. | Protege transacción; no puede bajar una señal físicamente alta. |
| Sin subida capturada | SIN_ECO por overflow o espera vencida sin subida. | No distingue desconexión de otras causas de ausencia. |
| Sin bajada capturada | RANGO por overflow con subida; ECO_INCOMPLETO si vence antes la espera software. | Seguro frente a bloqueo, con dos clasificaciones según límite vencido. |
| Captura inválida | CC3OF, pulso ya bajo al atender subida o timestamp final no posterior al inicial. | CAPTURA; no se publica ancho dudoso. |
| Limpieza | Desarma, deshabilita captura/IRQ, limpia SR/pending, fuerza TRIG bajo y vacía cola. | Permite otro intento; mutex liberado en salidas posteriores a adquirirlo. |
| Reconexión | Nuevo intento puede funcionar sin otro init si señales/alimentación vuelven a estado válido. | Recuperación lógica, sin detección de presencia ni demora específica de estabilización del módulo. |

La ventana de65,536ms comienza antes de TRIG; no garantiza esa duración
completa desde la subida. Un ECHO de4m equivale aproximadamente a23,53ms,
por lo que el límite es suficiente para una respuesta normal del rango elegido.
Los plazos presupuestan esperas; la latencia del scheduler puede retrasar el
retorno efectivo de la tarea.

## Conversión y clasificación exacta

```c
distancia_mm = (pulso_us * 17U + 50U) / 100U;
```

Corresponde a340m/s y viaje de ida/vuelta, redondeado al milímetro. Ejemplo:
1000µs→170mm. Con ancho máximo65535µs, el numerador no supera1114145,
dentro de uint32. Como el rango se comprueba después del redondeo, acepta
115–23532µs. Esto no certifica exactitud física de medio milímetro.

| Código público | Significado implementado |
| ---: | --- |
| 0 OK | Pulso completo, captura aceptada y distancia redondeada dentro del rango. |
| 1 PARAM | Argumento, salida o timeout inválidos. |
| 2 STATE | Driver no listo o llamada fuera de scheduler funcionando. |
| 3 OCUPADO | No se obtuvo mutex o no alcanza presupuesto para admitir el disparo. |
| 4 SIN_ECO | No se registró subida antes del límite. |
| 5 ECO_INCOMPLETO | Se registró subida, sin resultado antes de vencer espera software. |
| 6 ECHO_ALTO | Pin alto antes del disparo; no se emitió TRIG. |
| 7 RANGO | Pulso completo fuera del rango, o overflow con subida registrada. |
| 8 CAPTURA | Preparación/captura inválida según driver/port. |

Una variante documentada por Elecrow genera38ms HIGH cuando no detecta
obstáculo. Ese pulso completo daría6460mm y se rechaza como RANGO. No se
asume que todas las unidades HC-SR04 tengan ese comportamiento.

## Riesgos conocidos y decisión de conservar

1. **Captura secuencial:** la ISR lee ECHO antes de cambiar polaridad. Una
   bajada entre la lectura y el rearme puede perderse; el intento termina
   por timeout/overflow. El control actual detecta un pulso ya bajo antes de
   esa lectura. No se midió la ventana ni se observó ese caso con el HC-SR04.
2. **Diagnóstico no unívoco:** RANGO no prueba por sí solo un objeto lejano;
   puede corresponder a falta de bajada o al comportamiento sin objeto del módulo.
3. **Recuperación física:** limpiar timers no cambia ECHO permanentemente HIGH.
   Tras reconectar VCC, LOW no certifica que el módulo ya esté listo; un primer
   intento puede fallar y los siguientes recuperarse.
4. **Condiciones eléctricas:** la ficha de referencia indica alimentación5V.
   Mantener GND y adaptación de ECHO. Con divisor10kΩ/18kΩ,5V se reducen
   nominalmente a3,21V. La ficha genérica no fija márgenes VIH/VIL de TRIG;
   el reconocimiento de3,3V depende de la unidad y su montaje.

La auditoría expuso como posibilidades una guarda local de captura, uniformar
overflow con subida como ECO_INCOMPLETO y ampliar pruebas específicas. **El
usuario decidió no aplicar cambios. No son tareas pendientes autorizadas.**
No se añadieron esas guardas, nuevos errores, resets RCC, captura dual ni
reinicialización/power-cycle automático. Tampoco se cambiaron colas,
prioridades, timeouts, rango o conversión.

## Pruebas existentes y caracterización posterior

Los fuentes de tests existentes cubren salida intacta, timeout total,
rechazo HIGH, avisos tardíos, overflow/orden inválido, errores repetidos y
éxito posterior. La prueba comentada como reconexión sustituye la respuesta
del port por un doble normal: no desconecta físicamente el sensor.
No modelan transitorios, latencia de IRQ ni un flanco durante el cambio de polaridad.
Sus resultados anteriores son72checks del driver y62 del port; no se repitieron
por esta auditoría ni se atribuyen a un ensayo HC-SR04.

Si el equipo registra más evidencia, comparar contra una distancia conocida,
observar TRIG/ECHO y los códigos al perder/restablecer señal, y medir memoria
bajo las seis tareas. No se ejecutaron esos pasos desde Codex en este cierre.

## Fuentes técnicas consultadas

- [HC-SR04, Elecfreaks, ficha distribuida por SparkFun](https://cdn.sparkfun.com/datasheets/Sensors/Proximity/HCSR04.pdf):
  disparo mínimo, ciclo recomendado, rango de referencia y principio de medida.
- [HC-SR04, ficha de Elecrow](https://www.elecrow.com/download/HC_SR04%20Datasheet.pdf):
  comportamiento sin obstáculo de la variante documentada; sus cifras no se
  extrapolan como identificación del módulo instalado.
- [ST AN4776, temporizadores](https://www.st.com.cn/resource/en/application_note/an4776-generalpurpose-timer-cookbook-for-stm32-microcontrollers-stmicroelectronics.pdf):
  captura, filtro y PWM2/OPM; ancho de pulso ARR−CCR+1.

## Cierre y trazabilidad

Se documenta el reemplazo en README, arquitectura/funcionamiento actual,
informe y contexto de continuación. El commit de cierre también incorpora
la integración de seis tareas y protocolo ya implementada y probada antes de
esta auditoría, que aún estaba sin versionar. **La actualización documental
del HC-SR04 no introduce modificaciones adicionales en firmware.**
