# Límites de los ports

```powershell
python tests/ports/run.py
```

Opcional: --compiler RUTA_A_ARM_NONE_EABI_GCC. Busca GCC de CubeIDE en C:/ST.
No necesita Unicorn ni accede a la placa.

Compila por separado los cuatro ports reales con -Wall -Wextra -Werror y sin
include path de Proyecto/App. Un main.h con #error tiene prioridad frente al
generado por CubeMX: cualquier inclusión accidental hace fallar la compilación.
Además revisa las dependencias transitivas que entrega GCC. Core/Inc queda
disponible para stm32f1xx_hal_conf.h, que es configuración del fabricante.

Comprueba que las definiciones privadas GPIO de LED, botón y ECHO coincidan
con los labels del .ioc. Hay dos representaciones: la generación de CubeMX
y la adaptación privada del port. Si cambia el cableado, actualizar ambas;
esta comprobación detecta divergencias.

Las regresiones funcionales de ports siguen en tests/boton --port,
tests/us015 --port y tests/uart --suite port. Sus bancos incluyen HAL
directamente y también prohíben main.h.
