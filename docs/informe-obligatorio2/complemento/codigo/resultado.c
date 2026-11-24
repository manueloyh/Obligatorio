    bool disponible = xQueueReceive(s_w_mailbox, &resultado, 0) == pdTRUE;
    if (disponible && s_w_id != 0U && resultado.request_id == s_w_id && s_w_longitud == 0U) {
        /* El resultado activo tiene prioridad, pero un aviso simultaneo
         * (del mismo ID o antiguo) sigue siendo una anomalia de coordinacion. */
        if (fallo != 0U) app_integracion_diag.fallos_control++;
        bool cambio = app_control_procesar(&s_control, &resultado.datos.sensor);
        if (cambio) (void)xQueueOverwrite(s_led_orden, &s_control.led);
        size_t n = app_protocolo_medicion(&resultado.datos.sensor,
                                         s_w_respuesta, sizeof(s_w_respuesta));
        cerrar_w(app_protocolo_respuesta(s_w_id, s_w_respuesta, sizeof(s_w_respuesta), n));
        app_integracion_diag.control = s_control;
