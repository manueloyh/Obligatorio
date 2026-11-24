# Complemento: cambios STM32 y casos de uso

Codigo comparado: Obligatorio 1 99f67c9 frente a bd0dda2 integrado.
Los fragmentos se extrajeron literalmente de las fuentes; fragmentos.json
indica origen, lineas y hash. cambios-stm32.patch conserva la diferencia completa.

Las cinco imagenes se obtuvieron al operar la web en modo demo sin hardware,
con base SQLite separada, no MariaDB. No se presentan como evidencia fisica.
Los resultados fisicos citados proceden de los registros previos del repo.

Compilar dos veces desde esta carpeta:

```powershell
pdflatex -interaction=nonstopmode -halt-on-error complemento.tex
```

Conservar ../imagenes/ortlogo.png para compilar la portada.
No se modificaron fuentes del firmware ni se ejecutaron nuevas pruebas de placa.
