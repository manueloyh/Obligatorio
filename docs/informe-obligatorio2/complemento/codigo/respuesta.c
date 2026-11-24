size_t app_protocolo_respuesta(uint32_t id, char *texto, size_t capacidad, size_t n)
{
    if (n == 0U || n >= capacidad || n > UART_TX_MAX) return 0U;
    if (id == 0U) return n;
    char prefijo[16]; /* RSP, + uint32 decimal + coma + NUL. */
    int p = snprintf(prefijo, sizeof(prefijo), "RSP,%lu,", (unsigned long)id);
    if (p <= 0 || (size_t)p >= sizeof(prefijo) ||
        n + (size_t)p >= capacidad || n + (size_t)p > UART_TX_MAX) return 0U;
    memmove(texto + p, texto, n + 1U);
    memcpy(texto, prefijo, (size_t)p);
    return n + (size_t)p;
