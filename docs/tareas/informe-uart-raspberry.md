# Informe de diagnóstico UART Raspberry Pi–STM32

**11 de noviembre de 2026.** Rama `codex/informe-uart-raspberry`.
Responsable del ensayo físico: el integrante que opera el banco. Informe y
revisión local del firmware: Codex. Revisor pendiente de asignar.

El [registro de pruebas](../pruebas/25-uart-raspberry.md) conserva los comandos,
resultados de terminal, capturas y contadores de la sesión. La dirección
STM32 → Raspberry entrega telemetría. La dirección Raspberry → STM32
reprodujo un error de trama con `ST` y no devolvió `STATUS` en las consultas
registradas. Se revisaron el firmware fuente y el ELF local. El informe es
documental y las verificaciones en placa quedan descritas para retomarlas.

La tarea conserva el protocolo y el cableado del ensayo. El próximo paso
es comprobar modo de PA3, remapeo y divisor USART2 en CubeIDE. Con esas
lecturas se puede correlacionar el próximo error con una captura breve.
