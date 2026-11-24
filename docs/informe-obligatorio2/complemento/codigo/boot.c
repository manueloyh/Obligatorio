        if (s_rx_lista && !s_configurada && vencido(ahora_boot, s_boot_proximo)) {
            enviar_control("BOOT,2\n", sizeof("BOOT,2\n") - 1U);
            /* TX llena tambien espera 2 s; no acumular anuncios atrasados. */
            s_boot_proximo = ahora_boot + pdMS_TO_TICKS(2000U);
