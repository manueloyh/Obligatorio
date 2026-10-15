# Preparación de HSI antes del reloj

```powershell
python tests/arranque/run.py --deps RUTA_A_UNICORN_Y_PYELFTOOLS
```

Compila para ARM e incluye el main.c real para llamar a su helper estático.
Las funciones de firmware restantes se descartan al enlazar; no se ejecuta
main ni se llama a la HAL de hardware. GCC de CubeIDE se localiza en C:/ST.

Unicorn simula los registros: al habilitar HSION, el banco puede activar HSIRDY
o dejarlo en cero. Hay 15 comprobaciones: estado inicial informado por el
usuario, HSI ya listo, bits ajenos conservados, divisores/Flash sin modificar
y oscilador que no responde con salida tras 100000 comprobaciones.

No valida osciladores físicos ni tiempos reales. No accede al ST-Link.
