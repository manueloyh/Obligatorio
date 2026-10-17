# Referencias y plan vigente

Plan vigente: [arquitectura-revisada-v2.pdf](arquitectura-revisada-v2.pdf), revisión2 del 17/10/2026. Fuente editable: [arquitectura-revisada-v2.md](arquitectura-revisada-v2.md).

[arquitectura-base.pdf](arquitectura-base.pdf) está DEPRECATED, marcado en todas sus páginas. Original sin marcas: [histórico v1](historico/arquitectura-base-v1-2026-10-13.pdf). No usar el pinout o las prioridades del documento antiguo como configuración actual.

La revisión incorpora la aclaración de Nacho sobre pines UART administrados por IOC/main.h y definiciones privadas para LED/otros dispositivos. Propone prioridades para dar preferencia al sensor, separando tareas FreeRTOS y NVIC. Es una revisión documental: las prioridades propuestas no se aplicaron al firmware.

consigna.docx es la letra académica; guia-openocd.pdf es referencia docente. Ante diferencias de conexión, seguir el perfil actual 127.0.0.1:3333 y tools/openocd/README.md.
