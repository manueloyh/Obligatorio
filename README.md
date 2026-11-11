# Obligatorio de Sistemas Embebidos

Aplicación STM32 con FreeRTOS, sensor HC-SR04, LED por rangos, pulsador para
lectura adicional y UART de consulta/configuración. Leer primero
[CONTINUAR.md](CONTINUAR.md) y [AGENTS.md](AGENTS.md) para continuar el trabajo.

El [cierre final del desarrollo](docs/cierre-final-desarrollo.md) reúne cómo
trabajamos, el producto, las decisiones y la validación. Incluye un flujo
breve y un recorrido por los fuentes ahora comentados, desde las tareas
hasta los cuatro drivers y sus ports.

El flujo principal es: Periódica/Botón → adquisición exclusiva → eventos →
Control → orden LED y telemetría. Los comandos recorren ISR UART → RX/parser
→ Control → cola TX → tarea transmisora. Las esperas liberan CPU y las colas
transportan copias; los diagnósticos se usan sólo para observar.

## Trabajo en equipo

`main` integra la base del obligatorio 1. Para el obligatorio 2, los tres
integrantes usan ramas cortas por tarea y PR con revisión de otro integrante.
Ver [flujo de equipo y sincronización](SINCRONIZAR.md),
[reglas comunes para Codex](AGENTS.md) y [estado integrado](CONTINUAR.md).

## Obligatorio 2

Todo el trabajo se mantiene en **manueloyh/Obligatorio**. El panel está en
[raspberry/web](raspberry/web/README.md); el repositorio obligatorio-2 es un
antecedente y no se usa para nuevos cambios. Ver [contexto de consolidación](docs/tareas/web-obl2.md).
Para ver la demo en Windows, abrir `raspberry/web/ver_demo.bat`.

Ver [reparto de trabajo](docs/obligatorio2-equipo.md),
[contratos entre módulos](docs/obligatorio2-contratos.md) y
[primera prueba Python y MariaDB](raspberry/README.md).
El protocolo puro del gestor y la web con demo están implementados en sus ramas;
el servicio real, las extensiones del firmware y la integración siguen pendientes.

## Estado vigente — 19/10/2026

**q_eventos conserva cuatro lugares**, con espera máxima de publicación de20ms.
El usuario probó longitud1 sin problemas observados y decidió restaurar4
por margen conservador ante ráfagas. Ver [resultado del ensayo](docs/pruebas/24-eventos-cola-uno.md).
Primera medición de memoria en placa recibida: unos5minutos de uso informados,
69pulsaciones y mínimos libres de pila de704 a1148bytes; heap mínimo copiado
por Control de1000bytes, sin hook RTOS registrado.
Ver [captura, cálculos y alcance](docs/pruebas/23-memoria-bajo-carga.md).

El equipo reemplazó físicamente el US-015 por un **HC-SR04** y reportó una
mejora notable. Se auditó compatibilidad y el usuario decidió conservar
**el driver `us015` sin cambios**, incluidos API, tiempos y errores.
Ver [auditoría del reemplazo](docs/pruebas/18-hc-sr04-compatibilidad.md).
La observación es cualitativa; no acredita una matriz completa ni una precisión
o duración no medidas.

Para comprender lo que ejecuta hoy el proyecto:
[arquitectura implementada](docs/arquitectura-actual.md),
[funcionamiento y comprobación manual](docs/funcionamiento-actual.md).

La arquitectura de [seis tareas](docs/arquitectura-actual.md)
está implementada. **Se ejecuta siempre la version final; no hay selector de modos.**
Las prioridades nativas son Botón3, Periódica/LED2, Control/RX/TX1. El sensor
tiene su mutex privado; Control posee medida/configuración, recibe eventos
copiados y entrega la orden vigente a LED mediante buzón de longitud1.
UART usa colas e interrupciones; todas las tareas se crean en App.

La publicación de resultados/comandos en q_eventos tiene espera máxima de
**20ms sólo si está llena**. Con espacio es inmediata; al vencer conserva
descarte y diagnóstico. El sensor ya liberó mutex antes de publicar.
Ver [justificación de la espera acotada](docs/pruebas/19-eventos-espera-acotada.md).

Periódica lee al arrancar y luego cada3s sin que el botón reinicie calendario.
LED permanece apagado hasta la primera válida. Defaults200/600mm y frecuencias
5/2/0,5Hz. Un error conserva la última válida y su frecuencia. GET_STATUS
consulta cache; SET_THRESH cambia ambos umbrales y recalcula LED sin medir.
Ver [protocolo serial completo](docs/protocolo-uart.md).

Las tramas periódicas vuelven a `MEAS,12,350,P` o `ERR,SENSOR,14,4,P`.
El diagnóstico temporal de tick se retiró tras la comprobación del usuario;
el calendario de3s se conserva. Ver [registro](docs/pruebas/22-retiro-ticks-periodica.md).

Compilación y pruebas de software pasaron. **El usuario confirmó la aplicación
en placa**: mide, responde al botón y periódicamente, responde a comandos,
se recupera de errores del sensor y detecta comandos inválidos.
La [primera captura de memoria bajo carga](docs/pruebas/23-memoria-bajo-carga.md)
registra los valores reales y sus límites. El banco aislado dejó992bytes
de heap libres; con el ELF local de CubeIDE el mismo banco dejó1000bytes,
coincidiendo con la captura de arranque. Ambos bancos usan ports simulados;
se distinguen de los valores físicos aportados por el usuario.

El [informe para el chat de arquitectura](docs/referencias/informe_codex_contraste_arquitectura.md)
detalla implementación, decisiones y límites. [Índice de referencias](docs/referencias/README.md)
identifica documentos actuales e históricos. La [limpieza de la aplicación](docs/pruebas/21-limpieza-version-final.md)
detalla los fuentes finales y sus pruebas. La simplificación del sensor
confirmada por el usuario sigue vigente; no restaurar los diagnósticos/resets
retirados de etapas12–14.

## Organización

| Ruta | Contenido |
| --- | --- |
| Proyecto/App/Inc y Src | Arranque, tareas, eventos, Control y protocolo final; sin HAL. |
| Proyecto/Drivers/{led,us015,boton,uart} | API pública y lógica privada; cada port conoce hardware/HAL. |
| Core | Inicialización generada, handlers y hooks; modificaciones dentro de USER CODE. |
| Drivers / Middlewares | Bibliotecas ST/CMSIS y FreeRTOS; separadas del código propio. |
| Obligatorio.ioc / .cproject | Configuración CubeMX y compilación CubeIDE. |
| tests | Bancos ARM con dobles, checks de capas y builds aislados. |
| tools/openocd | Configuración/plantilla para depuración externa SWD. |
| tools/esp8266 | Puente transparente PC↔ESP↔STM32. |
| docs | Protocolo, pruebas por etapa, decisiones y referencias académicas. |

La aplicación llama APIs públicas; los ports acceden a HAL. No usar variables
de diagnóstico como canal entre tareas. Los archivos generados se conservan
para compilar sin regenerar CubeMX.

## Compilar en STM32CubeIDE

Base: STM32CubeIDE1.19.0, STM32CubeF1V1.8.7, STM32F103C8T6. HSI8MHz sin PLL,
linker64KiB Flash/20KiB RAM, tick1000Hz, heap RTOS12288bytes. HAL usa TIM4;
SysTick es del kernel. NVIC efectivo3bits, límite FromISR5, prioridades IRQ5.

1. Importar esta misma carpeta con **Existing Projects into Workspace**, sin
   copiarla a otro workspace. VS Code y CubeIDE deben abrir el mismo clon.
2. Guardar archivos, refrescar F5 y seleccionar configuración **Debug**.
3. Ejecutar **Build Project**. Si faltan fuentes nuevos, Clean Project y
   reconstruir; `Proyecto` ya es source entry en Debug y Release.
4. Revisar consola: sin errores/warnings y con app_protocolo.c, app_uart_tx.c
   y app_integracion.c entre los fuentes compilados.

No editar makefiles de Debug ni regenerar IOC para sincronizar fuentes. El
build no programa la placa. Depuración/carga son pasos separados, descritos
en [tools/openocd/README.md](tools/openocd/README.md); usar127.0.0.1 según ese
perfil. No versionar Debug/, Release/ ni metadata personal del workspace.

## Recorrer el codigo final

1. Core/Src/main.c prepara la plataforma y llama app_init.
2. Proyecto/App/Src/app.c inicia la aplicacion y registra heap libre.
3. app_integracion.c crea las colas, drivers y seis tareas; alli estan sus prioridades.
4. app_adquisicion.c comparte la lectura entre Periodica y Boton.
5. app_control.c conserva estado/configuracion y calcula LED.
6. serial_linea.c encuadra RX, app_protocolo.c interpreta/formatea y app_uart_tx.c transmite.

Los ensayos anteriores se retiraron del firmware. Los registros de desarrollo
permanecen en docs/pruebas como historia; el indice distingue la version actual.
Tras esta limpieza, guardar, refrescar F5 y hacer **Clean Project / Build Project**
en CubeIDE para regenerar la lista de fuentes. No editar makefiles generados.

## Compilar y verificar desde terminal

Con Python y GCC ARM de CubeIDE instalado en C:/ST:

```powershell
python tests/app/build.py
python -m pip install --target build/test-deps -r tests/us015/requirements.txt
python tests/app/run.py --deps build/test-deps --suite protocolo
python tests/app/run.py --deps build/test-deps --suite final
python tests/app/check_init.py --deps build/test-deps --elf build/verificacion-final/Obligatorio.elf
```

`build.py` acepta `--compiler ruta/al/arm-none-eabi-gcc.exe`, compila
la unica aplicacion en build/verificacion-final. No depende
de objetos de Debug, no necesita instalar dependencias Python para compilar
y no accede a placas. [tests/app/README.md](tests/app/README.md) explica los
bancos restantes y sus límites.

## Conexiones vigentes

| Función | Pin |
| --- | --- |
| HC-SR04 TRIG, driver us015 | PA6 / TIM3_CH1, pulso hardware |
| HC-SR04 ECHO, driver us015 | PA10 / TIM1_CH3, captura |
| LED externo activo alto | PB12 →330Ω→ánodo; cátodo a GND |
| Pulsador activo bajo | PB13 a GND, pull-up interno |
| USART2 | PA2 TX, PA3 RX, 4800/8N1 para el [enlace aislado](docs/pruebas/25-uart-optica-4800.md) |
| ST-Link SWD | PA13 SWDIO, PA14 SWCLK y GND |

ECHO→slider→10kΩ→PA10; PA10→18kΩ→GND. Slider abierto simula ausencia de eco.
El montaje previo reportado alimentaba STM32 a3,3V y el sensor desde salida
marcada5V del programador. Tras el reemplazo se conserva el mapeo documentado;
no se aportó una medición nueva de alimentación. HC-SR04 requiere5V según la
ficha de referencia; el pin5V de STM32 no genera5V al alimentarla a3,3V.

Puente NodeMCU: **D5/GPIO14 RX←PA2**, **D6/GPIO12 TX→PA3**, GND común. PC/USB
a 115200, enlace STM32 histórico a 9600. Ese sketch no coincide con el
firmware a 4800 sin ajustar su velocidad. Abrir `puente_uart/puente_uart.ino` siguiendo
[la guía ESP](tools/esp8266/README.md). ST-Link/V2 estándar no tiene VCP;
SWD no transporta esta UART. No unir alimentaciones entre placas por asumir
que es necesario para las señales.

Git guarda versiones; GitHub comparte commits. La implementación final se integró en main;
feature/arquitectura-freertos queda como antecedente histórico. Ver [SINCRONIZAR.md](SINCRONIZAR.md) antes
de cambiar de PC. El chat no se sincroniza: CONTINUAR.md conserva el contexto.
