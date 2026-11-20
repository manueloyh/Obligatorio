# Esquematico del Obligatorio 2

Proyecto KiCad 10 aportado por el equipo el 19/11/2026. Abrir
`Embebidos_esquematico.kicad_pro`; el PDF permite consultar el dibujo sin KiCad.
El esquema, proyecto y PDF se copiaron sin modificar los originales.

`sym-lib-table` registra la biblioteca local mediante `${KIPRJMOD}` para que
no dependa de rutas personales. Conservar la carpeta `bibliotecas` al compartir.
El simbolo Blue Pill proviene de la biblioteca YAAJ conservada en:
https://github.com/erichelgeson/Kicad-STM32/tree/master/Symbols
Se incluyen los archivos .lib y .dcm aportados con el proyecto.

## Alcance y revision

Esquema de interconexion de modulos, no un diseno de PCB. Los conectores de
alimentacion son representativos, no el pinout fisico del ST-Link o micro-USB.
La alimentacion de 5 V del sensor desde ST-Link procede del registro anterior
del montaje y queda por confirmar fisicamente. Mantener separados los dominios
de alimentacion y tierra STM32/Raspberry conforme al montaje aislado.

ERC ejecutado sobre una copia guardada con KiCad CLI 10 el 19/11/2026:
1 error por etiqueta vacia sin conexion en (104.14 mm, 81.28 mm) y 12 advertencias
de huellas. Ver `ERC-actual.rpt`. No se excluyeron comprobaciones ni se modifico
el esquema para ocultar avisos. El informe anterior del usuario era previo al
ultimo guardado y no se incluye. Pendiente resolver la etiqueta vacia antes del
cierre de entrega; las huellas corresponden a un eventual trabajo de PCB.
ERC no acredita correspondencia con el montaje fisico ni verifica valores reales.

Se excluyen PCB vacia, preferencias .kicad_prl, historiales, respaldos y bloqueos.
