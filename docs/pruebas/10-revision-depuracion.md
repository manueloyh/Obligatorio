# Revisión del arranque y de la conexión de depuración

**Actualización 15/10/2026:** el usuario confirmó funcionamiento en placa tras
corregir el perfil OpenOCD. RX UART desde Arduino Uno/monitor serial queda
pendiente para el16/10. Ver [cierre de etapa](11-cierre-15-oct.md). Las menciones
de verificación física pendiente más abajo describen el estado al escribir
la revisión; no equivalen a validar el enlace serial externo.


## Hallazgo principal

La sesión GDB de CubeIDE estaba conectada a ::1:3333, atendido por Code.exe
(PID1504 durante la revisión). El OpenOCD lanzado por el BAT escuchaba en
127.0.0.1:3333/6666 (PID14832 durante esa lectura). Los PID son evidencia de
esa sesión, no identificadores permanentes. localhost podía seleccionar el
servicio IPv6 de VS Code en lugar del OpenOCD local del ST-Link.

No se cerró VS Code ni se modificaron sus reenvíos. Se preparó una conexión
explícita IPv4 para el OpenOCD que indica el BAT.

| Dato | Captura de la sesión CubeIDE | OpenOCD local por IPv4 |
| --- | --- | --- |
| PC detenido | Reset_Handler, 0x08000A70 | 0x080009C0 |
| RCC_CR | 0x00020000 | 0x00003183 |
| RCC_CFGR | 0x00003F00 | 0x00000000 |
| FLASH_ACR | 0 | 0 |

La tabla no representa dos lecturas sucesivas de una ejecución demostrada:
corresponden a conexiones distintas. En OpenOCD local HSI figura encendido y
listo (bits0/1=1), a diferencia de las expresiones de CubeIDE.

El vector de reset de la Flash leída por ese OpenOCD era 0x080009C1; el ELF
actual tiene Reset_Handler en 0x08000A70, vector Thumb 0x08000A71. Ese target
todavía no contenía el ELF actual. No se infiere el estado de la otra conexión
a partir de esta lectura. La dirección0x08000A70 en la captura coincide con
el símbolo local, pero eso por sí solo no prueba que el código de la Flash
coincida: hay que comparar las secciones.

La inferencia anterior de falla física de HSI fue prematura. El helper HSI
actual sigue en el firmware; no se añadió otro cambio al reloj en esta revisión.
Su necesidad física no quedó demostrada por la sesión localhost. Primero
validar la conexión correcta antes de mantener o retirar ajustes de arranque.

## Segundo problema del perfil anterior

Obligatorio Debug usaba carga de imagen/símbolos, pero doReset=false,
doHalt=false, initCommands vacío y runCommands vacío. El BAT hace reset halt
solo al arrancar su servidor. Una carga posterior del ELF no sustituye una
secuencia explícita de reset: se puede conservar PC/RAM/periféricos de una
ejecución previa. No se atribuye cada síntoma exclusivamente a esto, pero
es una carencia concreta del procedimiento que se corrigió en el perfil nuevo.

## Perfil preparado

Archivo local: Obligatorio OpenOCD local.launch, en la raíz del proyecto.
Es una configuración GDB Hardware Debugging derivada de la existente, sin
modificar el perfil viejo que CubeIDE podía tener abierto en memoria.
El .gitignore excluye *.launch, por lo que este archivo permanece local.

- Conexión gdb:127.0.0.1:3333#; IP y puerto explícitos.
- El mismo Debug/Obligatorio.elf para imagen y símbolos.
- Inicialización: monitor reset halt, antes de la descarga.
- Comandos posteriores a la carga:

```text
monitor reset halt
compare-sections .isr_vector
compare-sections .text
```

Se comparan secciones de Flash; no .bss ni .data de RAM que todavía debe
inicializar el startup. El GDB instalado admite compare-sections. El perfil
queda detenido; el usuario decide cuándo continuar con F8.
Crear este archivo no ejecutó esos comandos ni programó la placa.

## Cómo probar con una sola sesión correcta

1. Terminar la sesión de debug vieja (cuadrado rojo). Dejar un solo BAT/OpenOCD.
2. En Project Explorer, refrescar Obligatorio con F5.
3. Run -> Debug Configurations -> GDB Hardware Debugging ->
   Obligatorio OpenOCD local. Verificar 127.0.0.1,3333 y Debug/Obligatorio.elf.
   Usar ese perfil, no el antiguo que dice localhost ni el perfil ST-Link original.
4. Iniciar Debug. En Debugger Console las dos comparaciones deben indicar
   que las secciones coinciden (matched). Si muestran diferencia, detenerse
   y copiar la salida: no interpretar variables como si el binario fuera correcto.
5. Al conectar puede estar detenido en Reset_Handler: es normal porque el perfil
   hizo reset halt. Pulsar F8 y comprobar que Thread #1 indique Running.
6. Dejar correr unos10segundos. El LED debe ejecutar su secuencia. Suspender
   y revisar app_sensor_prueba.intentos, app_boton_prueba.comprobaciones_ok,
   app_rtos_error y arranque_reloj_diag.estado. Esperar intentos del sensor>0,
   checks de botón8 y error RTOS0. No hacen falta Arduino ni terminal serial
   conectados para arrancar estas tareas.

Si vuelve a quedar en Reset_Handler después de correr realmente:

```text
info registers pc lr xpsr msp psp
x/1wx 0x40021024
info breakpoints
```

Copiar esas salidas de la MISMA Debugger Console y el log del BAT. RCC_CSR
contiene causas de reset; no escribir RMVF antes de registrar los bits.
Antes de concluir reinicio espontáneo comprobar Running y matched. Un SIGINT
solo indica pausa pedida por el debugger, no la causa del problema.

## Repaso del firmware

- El ELF local tiene Reset_Handler0x08000A70, main0x08000280 y
  Error_Handler0x08000670. Las direcciones pueden cambiar en builds futuros.
- Startup estándar: SystemInit, copia .data, limpia .bss, constructores y main.
  Si se pausa al principio, los diagnósticos C pueden ser anteriores o no estar
  inicializados todavía. Ceros no demuestran un fallo de los drivers.
- No hay llamadas de reinicio en Proyecto/Core ni watchdog habilitado por ese
  código. No se verificaron option bytes ni se excluyen causas eléctricas.
- El código de sensor retorna errores y libera recursos; no reinicia MCU.
- App_init con kernel/heap FreeRTOS reales y ports simulados volvió a pasar:
  8checks, seis tareas,2224bytes libres. No inicia scheduler ni prueba relojes
  eléctricos. Flash/RAM configuradas64KB/20KB; último build0/0.
- Priorización solicitada del sensor sigue pendiente: sensor1/UARTTX2 en el
  código actual. No explica una detención previa a main y no se cambió aquí.
- Se corrigió únicamente el doble de prueba UART: NOT_STARTED era0 y en
  FreeRTOS real es1. El driver usa el nombre simbólico correcto. Pasaron otra
  vez sus126checks. Esa diferencia del banco no era una modificación al firmware.

La confirmación física del perfil nuevo y del arranque sigue pendiente del
usuario. En esta revisión solo hubo lecturas pasivas del OpenOCD identificado;
no se pausó, reanudó, reinició ni programó el target desde herramientas del agente.
