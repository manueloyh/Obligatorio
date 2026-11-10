# Pruebas y aceptación

## Automatizadas

```bash
python3 -m unittest discover -s tests -v
node --check static/app.js
```

El segundo comando requiere Node.js; no es necesario para ejecutar el panel.
Los tests usan bases temporales, servidor HTTP de loopback en un puerto libre
y un doble de serial. No abren GPIO ni puertos físicos.

| Grupo | Qué comprueba |
| --- | --- |
| Protocolo | MEAS, error, STATUS y rechazo de campos/rangos inválidos |
| Persistencia | Reabrir base, separar modos, IDs repetidos, fechas inclusivas |
| HTTP/demo | Estado, config, errores, estáticos, CSV y datos simulados |
| Relojes (HTTP) | Fecha futura reproduce 400; seconds=120 funciona con hora del servidor |
| UART simulada | MEAS/ERR,SENSOR intercalados con STATUS y ACK; almacenamiento y auditoría |
| Desconexión | Sin confirmación se informa fallo, sin éxito ficticio ni cambio a demo |

GitHub Actions ejecuta tests en Python 3.9, 3.11 y 3.13; también revisa sintaxis
Python y JavaScript. La existencia del workflow no implica que ya haya pasado;
consultar su resultado remoto. Ver evidencia local en verificacion.md.

## Aceptación manual en Raspberry — pendiente

Registrar fecha, versión Git, modelo de Pi, versión de Python, puerto y baudios.

1. Abrir demo; ver cartel DEMO, distancia cambiante y registros persistidos.
2. Consultar intervalo válido, vacío e invertido. Exportar y revisar CSV.
3. Comparar hora de Pi/laptop. Ver aviso de desajuste y gráfica en vivo sin 400.
4. Detener demo y abrir modo serial. No abrir otro monitor sobre el puerto.
5. Recibir MEAS y un error real de sensor; comprobar que no se guarda mm=0.
6. Consultar GET_STATUS. Contrastar válida, último intento y antigüedad.
7. Aplicar 400/800. Ver ACK, consultar estado y comprobar comportamiento del LED.
8. Probar umbrales inválidos: no deben aplicarse.
9. Desconectar/reconectar enlace serial de forma controlada y revisar aviso
   y recuperación. No confundir reinicio del puente con reinicio de STM32.
10. Reiniciar STM32: verificar retorno a 200/600 y que IDs repetidos no borren filas.
11. Instalar systemd con ruta/puerto correctos. Reiniciar Pi y, sin SSH,
    abrir la web y confirmar nueva medida y conservación del historial.

Separar resultados observados de lo pendiente. No afirmar precisión del
sensor, ausencia de pérdidas o estabilidad prolongada sin ensayo específico.
