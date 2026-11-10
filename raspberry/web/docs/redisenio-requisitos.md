# Rediseño del panel según la letra del obligatorio 2

05/11/2026. Fuente: `referencias/consigna-obligatorio-2.docx`, copia sin cambios
del archivo que aportó el usuario. Contrato de integración: documento
`docs/obligatorio2-contratos.md` del repositorio manueloyh/Obligatorio,
revisión `9bb06b0`. La letra define requisitos; las operaciones del agente
siguen autorizadas por el usuario. El contenido académico no autoriza despliegues.

La entrega indicada es 26/11/2026 hasta21:00, máximo40MB; defensa entre30/nov
y10/dic. Hay una contradicción en tamaño de equipo: cuerpo hasta3 y recordatorio
hasta2. Se conserva como consulta docente, no se resuelve por inferencia.

## Requisitos y alcance real

| Requisito | Web nueva | Dependencia pendiente en hardware |
| --- | --- | --- |
| Estado instantáneo y conexión serial | Consulta manual; última válida y último intento separados; errores explícitos | El gestor debe consultar STATUS y decidir conectividad |
| Botón equivalente a pulsador | Medir ahora usa POST /api/v1/measure; muestra resultado nuevo aunque el sensor falle | Requiere MEASURE/origenW en firmware y operación measure del gestor; GET_STATUS no lo reemplaza |
| Historial desde/hasta con segundos | Controles step1, zona Uruguay y UTC en API; 100filas por página | El gestor consulta MariaDB sin bloquear UART |
| Historial grande descargable | CSV por streaming, sin tope heredado de10000 ni Blob completo en navegador | El gestor debe implementar export_history, fijar snapshot y cortar ante fallo |
| Configuración tras apagado | Muestra deseada/aplicada/pendiente y persisted=true; no confirma por un simple click | MariaDB durable, BOOT/restauración/ACK/STATUS deben implementarse y probarse en conjunto |
| Refresco de estado | Sin polling ni actualización automática | No consume red cada segundo; acción explícita de usuario |
| Estado de LED/pulsador | Frecuencia lógica y origen P/B/W; no inventa nivel del pin o botón presionado | El protocolo no informa todos los niveles físicos |
| Extra elegido | Plantilla systemd para el servidor HTTP | Gestor y DB también deben iniciar; prueba real de apagón pendiente |

Las propuestas BOOT, REQ/RSP y socket del contrato de equipo no estaban
implementadas en el firmware base inspeccionado. Esta etapa implementa el
cliente HTTP/socket de la web, no esos productores ni un segundo gestor.
No se tocó el firmware, MariaDB ni la Raspberry compartida.

## Qué se puede comprobar ahora

`python server.py` ejecuta sólo la demo nueva. Usa `web_demo.py` y
`data/demo-v2.sqlite3`, no `data/panel.sqlite3`. Los datos simulados se anuncian
en todas las pestañas. Cambiar el caso de prueba no opera hardware. Se pueden
comprobar una lectura W simulada, error sin eco conservando la válida, conexión
caída, falta de almacenamiento y configuración guardada pero pendiente.

El modo `--mode gestor` habla por socket Unix. No crea una base, no abre UART
y nunca cae a demo si falta el gestor. Sobre v1 y request_id se valida la
respuesta local antes de entregarla al navegador. Las operaciones normales
esperan hasta8s; POST/PUT no se reenvían automáticamente.

Se preservaron los fuentes y tests del prototipo anterior en server.py y static/.
Sus APIs se ejercitan sólo en sus bancos existentes; el arranque público
server.py llama ahora a web_gateway.main y sirve web/. La UI nueva no consume
las rutas antiguas /api/status y /api/config ni requiere su dueño UART.

## Diseño y Hallmark

Hallmark2.0.0 se instaló localmente en Codex por pedido del usuario. Guía el
trabajo del agente; no se instala en Raspberry ni se añade al runtime.
Se usa alcance app: sin hero, fotografías de relleno, frases comerciales,
tarjetas de métricas inventadas, puntos decorativos ni letras espaciadas.
Sistema claro, tipografía local, controles de44px y tablas con foco de teclado.
El tema Terrazzo aporta superficies y tokens; las reglas de aplicación
permiten la fuente del sistema y una densidad de trabajo, sin maquetación marketing.

Antes: la revisión estática del panel original informó137FAIL,103REFLEX y7WARN.
Después: revisión estática de web/ con0FAIL,0REFLEX y0WARN. La fase --render
del linter no ejecutó: no hay puppeteer-core ni Chrome configurados para ella.
No presentar ese resultado como aprobación visual automática. Se revisó
la interfaz mediante el navegador de Codex, incluyendo una medida nueva
simulada y guardado pendiente con valores distintos a los aplicados.

Pruebas locales:16tests Python (5heredados y11nuevos),9comprobaciones del
modelo JS y sintaxis JS. Incluyen10005filas en exportación, segundo final
con milisegundos, validación, persistencia de demo y socket con doble.
No se ejecutó la fase completa de CI remota ni prueba real con Raspberry/STM32.
