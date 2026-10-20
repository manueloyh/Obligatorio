# Referencias y plan vigente

El [cierre final del desarrollo](../cierre-final-desarrollo.md) reúne producto,
trabajo con el equipo y herramientas, flujo, código explicado y validación.
Los documentos de diseño original deben contrastarse con ese estado final.

## Arquitectura de aplicación actual — 19/10/2026

Estado implementado: [arquitectura actual](../arquitectura-actual.md) y
[funcionamiento actual](../funcionamiento-actual.md). Sensor físico HC-SR04,
reemplazado por el equipo con mejora cualitativa reportada; driver us015
conservado tras [auditoría y decisión de no cambiar](../pruebas/18-hc-sr04-compatibilidad.md).

La especificación base más reciente es [arquitectura_freertos_completa.md](arquitectura_freertos_completa.md),
con nota de cierre que distingue el diseño original del código actual.
Se implementaron las seis tareas y las correcciones identificadas en el
[informe actualizado para el chat](informe_codex_contraste_arquitectura.md).
El usuario autorizó concretar [el protocolo simple](../protocolo-uart.md).
Ver [etapa17](../pruebas/17-integracion-uart-final.md) para la integración
original y [etapa23](../pruebas/23-memoria-bajo-carga.md) para la confirmación
funcional del usuario y primera captura física de memoria. Tras la limpieza sólo se conserva la aplicación final,
sin selector de modos: [registro21](../pruebas/21-limpieza-version-final.md).

Secuencia documental: [arquitectura-acordada.md](arquitectura-acordada.md) →
[Arquitectura_FreeRTOS_Obligatorio1.md](Arquitectura_FreeRTOS_Obligatorio1.md) →
documento completo. Las prioridades finales Botón3, Periódica/LED2 y Control/RX/TX1
sustituyen la propuesta de tareas del plan17/10. IRQ5 se conservan.
[Registro de lectura del repositorio](lectura-documentacion-19-oct.md).

## Referencias docentes e historia

Plan docente de referencia: [arquitectura-revisada-v2.pdf](arquitectura-revisada-v2.pdf), revisión2 del17/10/2026. Fuente editable: [arquitectura-revisada-v2.md](arquitectura-revisada-v2.md).

[arquitectura-base.pdf](arquitectura-base.pdf) está DEPRECATED, marcado en todas sus páginas. Original sin marcas: [histórico v1](historico/arquitectura-base-v1-2026-10-13.pdf). No usar el pinout o las prioridades del documento antiguo como configuración actual.

La revisión incorpora la aclaración de Nacho sobre pines UART administrados por IOC/main.h y definiciones privadas para LED/otros dispositivos. Sus prioridades eran una propuesta documental; las de tareas fueron sustituidas por la arquitectura posterior. No aplicar su propuesta UART/EXTI6 por leer este plan.

consigna.docx es la letra académica; guia-openocd.pdf es referencia docente. Ante diferencias de conexión, seguir el perfil actual 127.0.0.1:3333 y tools/openocd/README.md.
