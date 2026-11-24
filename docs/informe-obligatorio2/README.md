# Informe del Obligatorio 2

Borrador del 24/11/2026, basado en el codigo integrado bd0dda2 y en los registros
de pruebas del repositorio. Portada inspirada en anteproyecto_fixed, con los
mismos integrantes y fotos; materia y docentes actualizados.

Desde esta carpeta ejecutar dos veces:

```powershell
pdflatex -interaction=nonstopmode -halt-on-error -jobname="Obligatorio 2 Sistemas Embebidos" main.tex
```

El anexo incluye ../../hardware/esquematico/Embebidos_esquematico.pdf;
conservar esa ruta al compartir el proyecto. LaTeX y PDF son editables/reproducibles;
no se modifico la plantilla original. El documento distingue pruebas historicas,
observaciones del operador y pendientes, sin afirmar una validacion nueva.

Antes de entrega: confirmar alimentacion real del sensor, correspondencia del
esquema con el montaje, datos de portada y revision personal de los integrantes.
Revisar tambien la declaracion de uso de IA. No se crean resultados nuevos ni
se reemplazan las evidencias faltantes con ejemplos.

## Archivos publicados

- Obligatorio 2 Sistemas Embebidos.pdf: informe principal, siete paginas.
- complemento/complemento.pdf: cambios STM32 con codigo y cinco casos de uso
  ilustrados mediante capturas demo; doce paginas.
- complemento/complemento.tex, codigo/, fragmentos.json y cambios-stm32.patch:
  fuentes, trazabilidad y comparacion completa del firmware.

Las capturas demo no son evidencia de una prueba fisica nueva.
