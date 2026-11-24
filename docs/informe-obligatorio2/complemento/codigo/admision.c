            } else if (evento.tipo == APP_CMD_MEDIR) {
                app_integracion_diag.comandos_procesados++;
                if (s_w_id != 0U) {
                    enviar_control(texto, app_protocolo_error(evento.request_id, "BUSY", texto, sizeof(texto)));
                } else {
                    /* Periodica ejecuta la adquisicion; Control conserva el ID
                     * para responder sin esperar el sensor dentro de esta tarea. */
                    s_w_id = evento.request_id;
                    if (xTaskNotify(s_periodica_handle, s_w_id, eSetValueWithoutOverwrite) != pdPASS) {
                        s_w_id = 0;
                        enviar_control(texto, app_protocolo_error(evento.request_id, "INTERNAL", texto, sizeof(texto)));
                    }
                }
            } else app_integracion_diag.fallos_control++;
