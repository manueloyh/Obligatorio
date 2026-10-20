# Informe de memoria para la aplicacion final (seis tareas).
# Desde una sesion GDB existente, con CPU detenida y ELF Debug coincidente:
#   source C:/Dev/Obligatorio/tools/openocd/memoria.gdb
#   memoria
# No conecta, carga, reinicia, reanuda ni escribe memoria del target.
# No llama funciones del firmware: consulta estado y muestra valores con printf.

define memoria
  if app_integracion_diag.inicializada == 0
    printf "Sin diagnostico inicializado. Revisar target, ELF y arranque; estos datos no son una medicion valida de carga.\n"
  else
  printf "\n=== MEMORIA: valores leidos del target detenido ===\n"
  printf "Heap RTOS reservado:             12288 bytes\n"
  printf "Heap libre al finalizar init:    %u bytes\n", (unsigned int)app_heap_libre_tras_init_bytes
  printf "Heap libre actual (heap_4):      %u bytes\n", (unsigned int)'heap_4.c'::xFreeBytesRemaining
  printf "Heap minimo desde boot (heap_4): %u bytes\n", (unsigned int)'heap_4.c'::xMinimumEverFreeBytesRemaining
  printf "Foto de minimo desde Control:    %u bytes\n", (unsigned int)app_integracion_diag.heap_minimo_bytes
  printf "\nTarea        Reserva palabras | Minimo libre palabras | Minimo libre bytes\n"
  printf "Periodica       384           | %5u                  | %5u\n", (unsigned int)app_integracion_diag.pila_periodica, (unsigned int)(4U * app_integracion_diag.pila_periodica)
  printf "Boton           384           | %5u                  | %5u\n", (unsigned int)app_integracion_diag.pila_boton, (unsigned int)(4U * app_integracion_diag.pila_boton)
  printf "Control         384           | %5u                  | %5u\n", (unsigned int)app_integracion_diag.pila_control, (unsigned int)(4U * app_integracion_diag.pila_control)
  printf "LED             256           | %5u                  | %5u\n", (unsigned int)app_integracion_diag.pila_led, (unsigned int)(4U * app_integracion_diag.pila_led)
  printf "UART RX         384           | %5u                  | %5u\n", (unsigned int)app_integracion_diag.pila_uart_rx, (unsigned int)(4U * app_integracion_diag.pila_uart_rx)
  printf "UART TX         256           | %5u                  | %5u\n", (unsigned int)uart_diag.pila_tx_libre_min_palabras, (unsigned int)(4U * uart_diag.pila_tx_libre_min_palabras)
  printf "\nHook RTOS: %u (0=ninguno, 1=memoria, 2=pila)\n", (unsigned int)app_rtos_error
  printf "Fallos Periodica/Boton; eventos RX descartados: %u / %u / %u\n", (unsigned int)app_integracion_diag.fallos_periodica, (unsigned int)app_integracion_diag.fallos_boton, (unsigned int)app_integracion_diag.eventos_descartados_rx
  printf "TX cola llena / fallos TX / perdidas RX: %u / %u / %u\n", (unsigned int)uart_diag.cola_llena, (unsigned int)uart_diag.fallos_tx, (unsigned int)uart_diag.descartados_rx
  printf "\nPilas: fotos del minimo historico, actualizadas al pasar por sus puntos de muestreo.\n"
  printf "Cero puede ser una foto no tomada: verificar actividad de esa tarea.\n"
  printf "Reservas fijas de esta version; revisar el script si cambian pilas o heap.\n"
  end
end

document memoria
Lee heap actual/minimo y fotos existentes de pila de las seis tareas.
No ejecuta funciones ni escribe en el target. Ejecutar con CPU detenida
y simbolos Debug que coincidan con el firmware cargado. Las pilas se
expresan en palabras de 4 bytes; cero no distingue falta de muestreo.
Ver docs/pruebas/23-memoria-bajo-carga.md para el procedimiento y limites.
end
