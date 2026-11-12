# Índice de pruebas y evidencia

La aplicación vigente es la **única versión final de seis tareas**. No hay
selector de modos. Para recorrerla: [arquitectura](../arquitectura-actual.md),
[funcionamiento](../funcionamiento-actual.md) y [protocolo](../protocolo-uart.md).

El [cierre final](../cierre-final-desarrollo.md) separa la evidencia software
de la confirmación en placa. Tras comentar los31fuentes/headers propios,
pasaron1452comprobaciones C,20de init y los checks de capas/ports; el binario
aislado resultó idéntico al anterior a los comentarios.

## Registro actual

- [26 — Aceptación del Obligatorio 2](26-aceptacion-obligatorio2.md).
  Evidencia de historial, medición web, persistencia y recuperación en banco.
- [25 — UART aislada a 4800](25-uart-optica-4800.md): retorno validado con consultas espaciadas.

- [24 — Ensayo de cola de eventos de longitud1](24-eventos-cola-uno.md):
  sin problemas observados por el usuario; restaura4 por conservadurismo, espera20ms.
- [23 — Validación funcional y memoria bajo carga](23-memoria-bajo-carga.md):
  primera captura física R1 de unos5minutos: seis mínimos de pila, heap y contadores; guía para repetir.
- [22 — Retiro del tick de diagnóstico](22-retiro-ticks-periodica.md): formato
  P/B sin campo extra, calendario conservado, build y bancos actualizados.
- [21 — Limpieza de la versión final](21-limpieza-version-final.md): archivos
  finales y elementos retirados; sus cifras corresponden al diagnóstico anterior.
- Los bancos automatizados vigentes están en tests/ y no se cargan como
  variantes del firmware. [Cómo ejecutarlos](../../tests/app/README.md).

## Registros históricos conservados

Los documentos01–21 describen lo que se implementó/probó en su etapa. Sus
modos, fuentes retirados, comandos temporales y cifras anteriores **no indican
cómo compilar la aplicación actual**. No restaurarlos por seguir esas guías.

| Etapas | Contenido y alcance |
| --- | --- |
| 01–05 | Ensayos aislados de LED/sensor/botón y primeras confirmaciones del usuario. |
| 06–11 | Retirada/reintegración UART, reloj, capas y depuración; cierre15/10. |
| 12–14 | Diagnóstico de sensor sustituido por la simplificación; no reintroducir resets/DIAG. |
| [15](15-sensor-simple.md) | Driver simplificado y confirmación previa del US-015. |
| [16](16-integracion-local.md) / [17](17-integracion-uart-final.md) | Integración de cuatro/seis tareas, anterior al retiro de modos. |
| [18](18-hc-sr04-compatibilidad.md) | Cambio físico a HC-SR04 y decisión de conservar driver. |
| [19](19-eventos-espera-acotada.md) | Cambio de espera de publicación a20ms; versiones anteriores del build. |
| [20](20-ticks-periodica.md) | Tick temporal en telemetría P, retirado en etapa22. |

Los resultados software no acreditan hardware. Las observaciones físicas se
atribuyen al usuario y conservan su alcance; no se inventan precisión,
duración, matriz completa ni margen de memoria en placa.
