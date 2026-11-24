            } else if (evento.tipo == APP_CMD_UMBRALES) {
                app_integracion_diag.comandos_procesados++;
                if (app_control_configurar(&s_control, evento.datos.umbrales.u1_mm,
                                           evento.datos.umbrales.u2_mm, &cambio_led)) {
                    /* Aplicado en RAM: detener BOOT aun si se pierde el ACK.
                     * Raspberry verifica con GET_STATUS o repite SET_THRESH. */
                    s_configurada = true;
