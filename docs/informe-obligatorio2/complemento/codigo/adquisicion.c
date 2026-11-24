    evento.resultado = us015_leer(s_sensor, &evento.medicion,
                                 PRESUPUESTO_SENSOR_MS);
    evento.fin_tick = (uint32_t)xTaskGetTickCount();
    /* El driver no modifica salida ante error. App deja explicito que no
     * hay medida util en este evento; Control se guia por resultado. */
    if (evento.resultado != US015_OK)
        evento.medicion = (us015_medicion_t){0};

    *salida = evento;
    return true;
