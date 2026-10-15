# OpenOCD externo y perfil de CubeIDE

El servidor del BAT debe ser el que usa CubeIDE: 127.0.0.1:3333. Evitar
localhost, porque en la sesión revisada resolvía a un servicio IPv6 de VS Code
con un estado distinto al OpenOCD local. No iniciar otro servidor sobre el ST-Link.

1. Ejecutar find_cubeide_tools.bat y luego start_openocd.bat. El archivo
   tool_paths.txt queda local, con las rutas de cada instalación.
2. Copiar Obligatorio_OpenOCD.launch.example a la raíz del proyecto como
   Obligatorio OpenOCD local.launch. Refrescar Obligatorio con F5 en CubeIDE.
3. Run -> Debug Configurations -> GDB Hardware Debugging ->
   Obligatorio OpenOCD local. En Debugger, seleccionar la ruta de
   arm-none-eabi-gdb.exe de esa PC (GDB_EXE en tool_paths.txt). La plantilla
   usa solo el nombre del ejecutable y no asume que esté en el PATH.
4. Revisar que imagen y símbolos sean Debug/Obligatorio.elf y el destino
   127.0.0.1:3333. Iniciar Debug cuando se quiera programar y probar la placa.
5. El perfil ejecuta monitor reset halt antes y después de cargar. Compara
   .isr_vector y .text con el ELF; deben coincidir (matched).
6. Queda detenido después del reset: pulsar F8 y comprobar Running.

El perfil .launch y las rutas concretas de cada PC no se versionan. La
plantilla .example sí se comparte. Copiar/importar la plantilla no carga
firmware; iniciar Debug con Load image sí programa la placa.

El usuario confirmó funcionamiento en placa tras corregir el perfil el
15/10/2026. UART externa con Arduino Uno queda pendiente. Ver
../../docs/pruebas/10-revision-depuracion.md y 11-cierre-15-oct.md.
