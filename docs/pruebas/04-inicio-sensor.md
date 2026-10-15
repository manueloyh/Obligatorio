# Inicialización del sensor y diagnóstico ECHO alto — 15/10/2026

## Hallazgo confirmado en la placa

Lectura por OpenOCD con CPU corriendo, sin halt/reset/escrituras:

- app_sensor_prueba.comprobaciones_ok=6 y fallos_contrato=0: el init pasó.
- Primera muestra: intentos=181, validas=0, otros_errores=181 y
  ultimo_estado=US015_ERR_ECHO_ALTO. Segunda: 190 intentos, mismo estado.
- GPIOA_IDR=0xDF1F: PA10 (máscara 0x400) alto. GPIOA_CRH=0x88844444:
  PA10 configurado como entrada flotante, con el divisor externo previsto.
- port_us015_diag.razon=INACTIVO y TIM1 detenido: el driver rechazaba ECHO
  alto antes de invocar al port y por eso nunca actualizaba el diagnóstico.

No era evidencia de un fallo de inicialización ni de desbordes en esos
intentos: no se emitía TRIG. No se determinó aún por qué ECHO permanece alto.
Las direcciones RAM se obtuvieron del ELF vigente ANTES de recompilar;
no reutilizarlas con el ELF nuevo. No se modificó la ejecución de la placa.

## Corrección

La comprobación ECHO alto se centraliza en port_us015_iniciar. Devuelve un
resultado interno explícito: OK, ECHO_ALTO o NO_LISTO. El driver conserva su
API pública, el mutex, la limpieza y el presupuesto total de espera.
Un rechazo no emite TRIG ni actualiza el instante del último disparo real.

El port marca inicializado y LISTO al terminar su init, o ERROR_INIT si falla.
La tarea de ensayo publica resultado_init, sensor_inicializado,
uart_inicializada y tarea_iniciada. ultimo_estado comienza en ERR_STATE,
para que un cero de arranque no parezca una lectura OK.

Se acumulan capturas_ok, sin_eco, desbordes_con_subida, capturas_invalidas y
rechazos_echo_alto. Estos acumulados no se borran al comenzar otra lectura.
El algoritmo de captura no cambió: la ventana del cambio de polaridad sigue
siendo una limitación por estudiar si se observan capturas perdidas reales.
No se fuerza otro TRIG con ECHO alto ni se inventa una distancia válida.

## Cómo comprobarlo

1. Terminar el debug anterior y refrescar/compilar en CubeIDE sin Generate Code.
   Cargar el ELF Y sus símbolos nuevos, reiniciar y continuar con F8.
2. Dejar correr varios periodos. Al consultar Expressions:
   resultado_init=US015_OK, sensor_inicializado=true, uart_inicializada=true,
   tarea_iniciada=true y port_us015_diag.inicializado=true son los valores
   esperados de arranque correcto. En ausencia de una captura todavía,
   LISTO es correcto; INACTIVO deja de ser el diagnóstico de un init exitoso.
3. Si ECHO sigue alto, ultimo_estado y razon deben indicar ECHO_ALTO y
   rechazos_echo_alto aumentar. Eso requiere revisar señal/montaje; la
   corrección de diagnóstico no hace bajar físicamente PA10.
4. Con el slider abierto, PA10 debe quedar bajo por la resistencia a GND.
   Tras el siguiente intento se espera SIN_ECO. Si sigue alto, verificar
   terminal común del slider, resistencia a GND y conexión efectiva a PA10.
5. Cerrar slider con objeto delante: debe recuperar cuando ECHO vuelva a
   reposo bajo y se complete un eco válido. Si PA10 baja al abrir pero
   queda permanentemente alto al cerrar, revisar sensor/señal/alimentación.
   El LED debe mantener su secuencia en todos los casos.

Live Expressions mostró Feature not available en la configuración genérica
actual. Eso es independiente del init del sensor. Las lecturas del agente
por TCL/OpenOCD funcionaron sin detener la CPU; no se configuró aún un visor
continuo para el usuario. El ensayo UART TX continúa preparado, con conexión
USB-UART pendiente.

## Verificación

Pruebas ARM del C real: 52 comprobaciones de driver/cola y 57 del port,
todas pasaron. Los casos nuevos cubren init fallido por reloj/configuración,
inicio sin preparar, estado LISTO, ECHO alto sin TRIG, recuperación sin
reiniciar init y acumulados. Rechazar ECHO alto tampoco reinicia el intervalo
de recuperación. Son pruebas con dependencias simuladas, no una validación
eléctrica. Build y estado de carga se registran al finalizar la revisión.

Build Debug final: 0 errores y 0 warnings; text=33624, data=164, bss=11548 bytes. Git diff --check sin errores. Se conservan ambas tareas. La revisión está compilada localmente; no se cargó ni reinició la placa. La señal ECHO alta continúa pendiente de verificación física.

Confirmación posterior del usuario, 15/10: tras una desconexión accidental, reconexión y nueva carga, informó que medía bien y no pudo reproducir el error. Eso no identifica la causa física del ECHO alto ni demuestra que la corrección del diagnóstico lo resolviera.
