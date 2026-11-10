# Consolidación de web y gestor en Obligatorio

10/11/2026. Por pedido explícito del usuario, el único repositorio de trabajo
es https://github.com/manueloyh/Obligatorio. Ubicación del panel: raspberry/web,
como prevé el reparto del equipo. Rama: codex/raspi-web-gestor.
Responsable: usuario de este chat, asistido por Codex. Revisor pendiente de asignar.

Se conservó el trabajo local de protocolo del gestor en un commit separado.
Se importó la web del commit 548f31c de manueloyh/obligatorio-2: código, recursos,
pruebas, licencia Hallmark, demo y referencias académicas. Sólo archivos
versionados seleccionados: no .git, bases, credenciales, cachés ni registros.
No se borró ni archivó el repositorio anterior; queda como antecedente histórico.
Esta copia en Obligatorio es la única a editar y publicar de ahora en adelante.

Entrada: raspberry/web/server.py; demo por defecto. En Windows, doble clic en
raspberry/web/ver_demo.bat y abrir http://127.0.0.1:8080. La simulación no opera
hardware. Modo gestor usa /run/obligatorio2/gestor.sock y nunca abre UART o DB.
El protocolo en raspberry/servicio todavía no constituye un servicio ejecutable.
Faltan receptor UART, trabajador DB, coordinación/restauración y socket real.
El firmware base no incorpora aún REQ/RSP, MEASURE/W ni BOOT.

La plantilla raspberry/web/raspi-panel.service apunta a una instalación unificada
/home/pi/Obligatorio/raspberry/web; adaptar usuario y ruta antes de instalar.
No se instaló ni reinició nada, no se aplicó SQL y no se tocó firmware.

CI en .github/workflows/raspberry.yml: gestor y web con Python 3.9/3.11/3.13,
Ubuntu 22.04 y fail-fast=false; sintaxis y modelo JS con Node 22.
El workflow del repositorio anterior pasó tras fijar el runner compatible.
La ejecución de este repositorio debe consultarse por su propio commit.

Verificación local completada en las rutas nuevas: 19 tests Raspberry y 16 tests
web correctos, 9 comprobaciones JS correctas, sintaxis Python/JS y diff revisados.
No se acredita hardware ni despliegue por copiar archivos. Consultar Actions
del commit publicado para el resultado remoto en este repositorio.

Próximo paso: revisión e integración por PR a main; continuar el receptor UART
en este repositorio y coordinar con los responsables de firmware y base.
