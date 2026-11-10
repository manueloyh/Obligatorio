# Web del obligatorio 2

Contexto histórico del repositorio de origen. Desde el 10/11/2026 esta web se
mantiene sólo en manueloyh/Obligatorio, dentro de raspberry/web. Ver el contexto
vigente `docs/tareas/web-obl2.md` en la raíz de ese repositorio; no publicar
nuevos cambios en obligatorio-2. El resto registra la etapa anterior al traslado.

Rama local: codex/web-letra-obl2. Fecha05/11/2026.
Pedido: leer letra nueva, cumplir funciones sin afirmar integración inexistente
y rediseñar el prototipo Nodo con un aspecto sobrio. Hallmark incorporado
por pedido explícito como skill local, no como dependencia de ejecución.

La web se encontró en este repositorio, independiente del firmware. Se añadió
web/ con tres pantallas y HTTP/socket v1 en web_gateway.py. web_demo.py permite
revisar los mismos estados sin hardware, en archivo separado del SQLite viejo.
No se borra la base previa ni se migra a MariaDB desde esta tarea.

No se modifican contratos compartidos, firmware, UART real ni DB del equipo.
La letra se copia como referencia; sus funciones se cruzan con el contrato
del firmware repo9bb06b0 en docs/redisenio-requisitos.md.

Validación:16tests Python,9checks JS y análisis estático Hallmark limpios.
Browser: lectura W simulada y configuración pendiente muestran lo esperado.
Pendiente de integración real: gestor del equipo, firmware extendido y prueba
conjunta de configuración durable/reinicio. Plantilla systemd preparada, sin instalar.

Pedido posterior: commit local de todos los cambios del rediseño y preparar
vista previa en esta PC. Se agregó ver_demo.bat para abrirla sin Raspberry.
Consultar git log para el commit. No se solicitó push ni se hizo PR, despliegue
o control de hardware. Coordinar con quien implementa el gestor antes de integrar.

10/11/2026: el usuario pidió el push; eea16a5 quedó publicado en la rama de tarea.
El primer CI falló en setup-python 3.9 porque ubuntu-latest usa Ubuntu 26.04.
Se fija Ubuntu 22.04 para Python y fail-fast=false; se conserva toda la matriz
3.9/3.11/3.13. Los 16 tests Python y 9 checks JS volvieron a pasar localmente.
Consultar Actions del commit correctivo para el resultado remoto, no inferirlo.
