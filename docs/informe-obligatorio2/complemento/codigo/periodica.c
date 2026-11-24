        if (pedido != 0U && !pendiente && aviso == 0U) {
            resultado = (app_evento_t){.tipo=APP_EVENTO_SENSOR, .request_id=pedido};
            if (!app_adquisicion_leer(APP_ORIGEN_WEB, &resultado.datos.sensor))
                aviso = pedido;
            else if (xQueueSend(s_w_mailbox, &resultado, 0) != pdTRUE) {
                pendiente = true;
                reintento = xTaskGetTickCount() + pdMS_TO_TICKS(20U);
            }
            pedido = 0U;
        }
        ahora = xTaskGetTickCount();
