# Registro de lectura de documentación — 19/10/2026

Pedido: reunir contexto del repositorio antes de completar la arquitectura e
informar al chat original. Se revisaron los documentos propios existentes,
incluyendo sus estados históricos, sin modificar los originales de arquitectura.

## Material revisado

- Raíz: AGENTS.md, CONTINUAR.md, SINCRONIZAR.md y README.md.
- docs/pruebas: documentos01 a16, desde LED y sensor hasta cierre15/10,
  diagnóstico, simplificación y primera integración. Se distingue evidencia
  física informada por el usuario de comprobaciones software del agente.
- docs/referencias: README y los tres Markdown de arquitectura nueva,
  arquitectura-revisada-v2.md e informe de contraste anterior.
- tests: README de app, uart, us015, boton, ports y arranque, y requisitos de
  los bancos. Los resultados antiguos se interpretaron en su versión.
- tools: README de openocd y esp8266 y LEEME del ensayo directo US-015 del ESP.
- consigna.docx: contenido textual extraído de OOXML, incluidos requisitos,
  entregables y fechas. Conserva contradicción de cantidad máxima de integrantes;
  no se resolvió una decisión administrativa por inferencia.
- PDF: arquitectura-revisada-v2, arquitectura-base marcada DEPRECATED,
  original histórico v1 y guia-openocd. Se extrajo texto con pdftotext;
  el plan base marcado y su original tienen el mismo contenido histórico,
  con la marca de obsolescencia añadida. Se inspeccionaron visualmente además
  la página3 del plan v2 y la página15 de la guía. Esto no es una auditoría
  visual exhaustiva de todos los diagramas/páginas.
- Licencias presentes: CMSIS Apache, notas BSD de STM32 HAL y CMSIS Device,
  y MIT de FreeRTOS. No se alteraron bibliotecas/licencias.

Las extracciones y las imágenes de inspección se guardaron localmente bajo
build/contexto, ignorado por Git. No se generó una nueva versión de DOCX/PDF.
Este registro comprende documentación del repositorio; no afirma haber leído
cada comentario/documento interno de distribuciones externas o builds generados.

## Criterio de vigencia aplicado

1. Solicitud actual del usuario y autorización expresa de concretar el protocolo.
2. arquitectura_freertos_completa.md como diseño más reciente de aplicación.
3. Sensor simplificado de etapa15, con funcionamiento físico confirmado por
   el usuario el18/10; sin restaurar resets/DIAG retirados.
4. Mapeo vigente, restricciones hardware y aclaración docente sobre ports.
5. Históricos conservados como trazabilidad, sin reactivar decisiones sustituidas.

La etapa17, protocolo e informe actualizados se redactaron a partir de esta
lectura y del código comprobado. La documentación previa no se usó para
atribuir resultados físicos nuevos ni para autorizar cargas/depuración.
