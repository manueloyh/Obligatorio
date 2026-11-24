# Informe del Obligatorio 2

24/11/2026. Rama codex/informe-obligatorio2 desde main bd0dda2.
El usuario pidio retirar el esquema generado por Codex y continuar documentacion.
Se elimino exclusivamente hardware/esquematico-obl2, que no estaba versionado,
tras comprobar su ruta y contenido. Se conserva hardware/esquematico del equipo.

Se preparo docs/informe-obligatorio2/main.tex, portada y recursos copiados de
anteproyecto_fixed con materia y docentes actualizados. El PDF publicado como Obligatorio 2 Sistemas Embebidos.pdf tiene siete
paginas: portada, cinco de contenido y esquema del equipo como anexo.
Se leyeron la consigna del obligatorio 2 del repo, registros 25/26, guias de
integracion y arranque, y fuentes de UART, gestor, SQL y panel.

Compilacion pdfLaTeX doble pasada y revision visual de las siete paginas.
Sin errores ni desbordes reportados. No se ejecutaron pruebas fisicas nuevas.
Pendiente revision personal del equipo, alimentacion real del sensor y cotejo
con el montaje final. La documentacion contiene declaracion de uso de IA.

No se hizo commit ni push de este borrador. Preferencias locales preservadas.

## Complemento solicitado por el docente

Se agrego complemento/complemento.tex con comparacion 99f67c9..bd0dda2,
nueve fragmentos literales con archivo/lineas y hash, y diff STM32 completo.
Cinco capturas operando modo demo: medida W, sensor sin eco, desconexion,
configuracion 300/600 y consulta historica. Descarga CSV demo verificada.
Base demo separada en workspace temporal; no se uso UART ni MariaDB.
Imagenes identificadas como ilustrativas, sin atribuir nuevas pruebas fisicas.
Compilacion doble y revision visual de las 12 paginas, sin desbordes.
El paquete actualizado conserva el informe principal y agrega complemento
con codigo y fuentes para revision. Sin commit ni push nuevos.

## Publicacion autorizada

El usuario autorizo commit del informe y complemento, integracion de la rama
al main y push a GitHub. Se incluyen PDF, LaTeX, fotos de portada aportadas,
capturas demo, fragmentos de codigo y diff STM32. Se excluyen auxiliares LaTeX
y preferencias locales de CubeIDE. Los resultados de publicacion se verifican
con Git; este registro no implica nuevas pruebas fisicas ni firmware cambiado.
