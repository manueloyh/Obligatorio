# Verificación del prototipo

Comprobaciones realizadas localmente el 27/10/2026:

- Sintaxis Python y JavaScript correctas.
- Cinco tests automatizados pasaron en la preparación del repositorio:
  parser del protocolo; persistencia,
  filtros y separación demo/serial en SQLite; API HTTP y validaciones; UART
  simulada con telemetría intercalada durante GET_STATUS y SET_THRESH; y
  falta de respuesta sin confirmación ficticia ni cambio silencioso a demo.
- El banco HTTP comprobó rechazo de umbrales invertidos, decimales,
  booleanos y valores fuera de rango; fechas inválidas e invertidas;
  rechazo de POST con origen ajeno; respuesta CSV y rutas estáticas.
- Navegador: vista general y gráfica; aplicar 400/800 en demo y recibir la
  confirmación; consultar historial y ver registros; revisión a 390 px.
- Sin errores JavaScript registrados durante esas comprobaciones.

No se conectó hardware, no se instaló el servicio en la Raspberry, no se
reinició la Raspberry y no se comprobó entrega serial física. El ensayo de
UART usa un doble de software. La aceptación en placa sigue pendiente.

Corrección de actualización automática: se reprodujo HTTP 400 al consultar
desde una hora futura (laptop adelantada). La nueva consulta relativa
`seconds=120` pasó y devolvió datos y hora del servidor. Se mantienen el
rechazo de intervalos explícitos invertidos y la validación del parámetro.
