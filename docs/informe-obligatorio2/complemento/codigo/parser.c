bool app_protocolo_parsear(const char *linea, app_evento_t *comando)
{
    app_evento_t nuevo = {0};
    if (strncmp(linea, "REQ,", 4U) == 0) {
        nuevo.request_id = app_protocolo_request_id(linea);
        if (nuevo.request_id == 0U) return false;
        linea = strchr(linea + 4U, ',') + 1;
    }
    if (strcmp(linea, "GET_STATUS") == 0) nuevo.tipo = APP_CMD_ESTADO;
    else if (nuevo.request_id != 0U && strcmp(linea, "MEASURE") == 0) nuevo.tipo = APP_CMD_MEDIR;
    else if (strncmp(linea, "SET_THRESH,", 11U) == 0) {
        nuevo.tipo = APP_CMD_UMBRALES;
        const char *p = linea + 11U;
        if (!numero(&p, &nuevo.datos.umbrales.u1_mm) || *p != ',') return false;
        ++p;
        if (!numero(&p, &nuevo.datos.umbrales.u2_mm) || *p != '\0') return false;
    } else return false;
    *comando = nuevo;
    return true;
