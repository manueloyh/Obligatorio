# Limpieza: una sola aplicación final

La limpieza sigue vigente. El diagnóstico temporal de tick y las cifras de
esta etapa fueron sustituidos por el [retiro de la etapa22](22-retiro-ticks-periodica.md).

19/10/2026. Pedido del usuario: quedarse únicamente con la versión final para
visualizar mejor el código. Se retiran variantes ejecutables y ensayo externo
obsoleto, conservando drivers, pruebas automatizadas actuales y evidencia histórica.

## Arranque y archivos actuales

main generado → app_init → app_integracion_init → seis tareas.
No hay selector, símbolo APP_PRUEBA_ACTIVA ni combinaciones de compilación.
app.c sólo inicia la aplicación y registra la foto de heap al terminar.

```text
Proyecto/App/
  Inc/                     Src/
    app.h                    app.c
    app_integracion.h        app_integracion.c
    app_adquisicion.h        app_adquisicion.c
    app_control.h            app_control.c
    app_eventos.h
    app_protocolo.h          app_protocolo.c
    app_uart_tx.h            app_uart_tx.c
    serial_linea.h           serial_linea.c
```

app_integracion contiene creación de colas y las tareas Periódica, Botón,
Control, LED y RX; app_uart_tx contiene el bucle TX. app_control es lógica
de estado y rangos. serial_linea encuadra, app_protocolo interpreta/formatea.
Los drivers siguen en Proyecto/Drivers y no crean tareas.

## Retirado

- app_pruebas_config.h y sus nueve modos.
- app_prueba_led/sensor/boton/uart, fuentes y headers, junto con sus handles
  globales de ensayo en app.c.
- Condicionales APP_MODO_* y ramas de arranque de ensayos.
- serial_prueba_responder, estado temporal y PING/ECO/ESTADO/CONFIG.
- serial_prueba.c/h: sustituidos por serial_linea.c/h, sólo encuadre final.
- Banco tests/uart/test_parser.c del protocolo temporal. El framing sigue
  cubierto en tests/app con límites, descarte, timeout/wrap y recuperación.
- Sketch tools/esp8266/prueba_us015_esp y su guía; permanece puente_uart.

No se guardan copias ejecutables alternativas dentro del firmware. El historial
Git permite recuperar ensayos antiguos. Los registros académicos/pruebas se
conservan como historia, con [índice explícito](README.md). AGENTS y CONTINUAR
quedaron reducidos a contexto actual; sus versiones extensas anteriores se
archivaron en docs/historico. La especificación original de arquitectura conserva
su cuerpo y una nota que deriva al inventario actual.

## Comportamiento conservado

| Aspecto | Versión final |
| --- | --- |
| Tareas | Botón3; Periódica/LED2; Control/RX/TX1 |
| Pilas | Botón/Periódica/Control/RX384palabras; LED/TX256 |
| Periódica / botón | Primera lectura inmediata y calendario3000ticks; botón no lo reinicia |
| Eventos | FIFO4x36bytes; espera máxima20ms, descarte contado al vencer |
| LED | Buzón1 overwrite; última válida conservada ante error |
| RX | 64 elementos; encuadre63caracteres, CR/LF/CRLF,200ms |
| TX | 4 tramas copiadas de hasta96bytes, productores con espera0, IT/fin250ms |
| Comandos | GET_STATUS y SET_THRESH |
| Telemetría | P agrega inicio_tick, también en error; B conserva su formato |
| Sensor | HC-SR04 físico, driver/API us015 sin cambios |
| Plataforma | HSI8MHz, tick1000Hz, IRQ5, heap12288, linker64K/20K |

Se eliminó el wrapper de timeout1000ms de ensayos; serial_linea_expirar usa
directamente SERIAL_ENTRE_BYTES_MS=200. Se conserva exactamente el plazo de
la aplicación final. Se simplificaron nombres/comentarios que describían modos.

## Verificación realizada

GCC ARM13.3, build Debug aislado, sin errores/warnings; App pasa
Wall/Wextra/Werror y control de dependencias sin HAL/main.h transitivos.

| text | data | bss | ELF |
| ---: | ---: | ---: | --- |
| 39124 | 96 | 15936 | build/verificacion-final/Obligatorio.elf |

No depende de objetos Debug, no regenera IOC ni carga firmware.
El script de build ya no acepta --modes. Se conserva --compiler para otra PC.

| Banco C real en ARM emulado | Checks aprobados |
| --- | ---: |
| App Control | 114 |
| Adquisición | 51 |
| Tareas | 112 |
| Protocolo/encuadre final | 249 |
| Aplicación final | 557 |
| UART driver / port | 141 / 45 |

Total1269checks. Los tests de tareas se adaptaron al arranque de seis tareas,
conservando calendario, botón, temporización LED y fallo de LED. El encuadre
conserva pruebas de máximo63, exceso, vacías, NUL, pérdidas y100 líneas seguidas.
Se ejecutan C real y dobles RTOS/HAL, no preempción ni electricidad reales.

Banco init del ELF final:20checks con kernel/heap reales, CMSIS real y ports
simulados, sin scheduler. Seis tareas App más defaultTask transitoria, prioridades
y colas comprobadas; heap libre/mínimo976/976bytes. No mide pilas ni carga física.
Core, drivers, IOC, linker y preferencias personales conservan su contenido.

```powershell
python tests/app/build.py
python tests/app/check_init.py --deps build/test-deps --elf build/verificacion-final/Obligatorio.elf
```

No se repitieron suites de drivers que no cambiaron; UART sí se verificó con
su runner simplificado. El puente sólo actualiza el texto del banner para
quitar la referencia a modo9; su lógica y cableado se conservan. Compiló para
NodeMCU1.0/core3.1.2: RAM28604bytes, IRAM61895 y Flash242376. Sin carga.

## Uso en CubeIDE y estado

Guardar, F5 y **Clean Project / Build Project** para retirar referencias a los
fuentes eliminados en los makefiles generados. No regenerar IOC ni editar esos
makefiles. La compilación siempre produce la aplicación final; programar placa
es un paso distinto a cargo del usuario salvo pedido explícito.

Limpieza local posterior a62094f2, junto con espera20ms y ticks aún sin un nuevo
commit/push. No se cargó firmware ni se operó hardware. Se preservan cambios
personales de CubeIDE fuera del cambio. Falta prueba integral en placa y medir
heap/pilas bajo carga; la observación de mejora del HC-SR04 no la reemplaza.
