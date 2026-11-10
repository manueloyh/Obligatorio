export const SENSOR_ERRORS = ['Correcto','Parámetro inválido','Sin inicializar','Sensor ocupado','Sin eco','Eco incompleto','ECHO alto','Fuera de rango','Captura inválida'];
export const originName = value => ({P:'Periódica',B:'Pulsador',W:'Web'}[value] || 'Sin origen');
export const resultName = value => SENSOR_ERRORS[value] || 'Resultado desconocido';
export const formatTime = value => value ? new Intl.DateTimeFormat('es-UY',{timeZone:'America/Montevideo',year:'numeric',month:'2-digit',day:'2-digit',hour:'2-digit',minute:'2-digit',second:'2-digit',hourCycle:'h23'}).format(new Date(value)) : 'Sin confirmar';
export function montevideoInput(date) {
  const p = Object.fromEntries(new Intl.DateTimeFormat('en-CA',{timeZone:'America/Montevideo',year:'numeric',month:'2-digit',day:'2-digit',hour:'2-digit',minute:'2-digit',second:'2-digit',hourCycle:'h23'}).formatToParts(date).map(v=>[v.type,v.value]));
  return `${p.year}-${p.month}-${p.day}T${p.hour}:${p.minute}:${p.second}`;
}
export function inputToUTC(value) {
  if (!/^\d{4}-\d{2}-\d{2}T\d{2}:\d{2}(:\d{2})?$/.test(value)) throw new Error('Indicá una fecha y hora válidas.');
  const full = value.length === 16 ? value+':00' : value;
  const target = Date.parse(full+'Z');
  let guess = target;
  // Resolver la zona indicada, independientemente de la zona de la laptop.
  for(let i=0;i<3;i++) guess += target-Date.parse(montevideoInput(new Date(guess))+'Z');
  const result = new Date(guess);
  if (!Number.isFinite(result.getTime()) || montevideoInput(result)!==full) throw new Error('La fecha u hora no existe.');
  return result.toISOString().slice(0,19)+'Z';
}
export function thresholdsValid(a,b) { return Number.isInteger(a)&&Number.isInteger(b)&&20<=a&&a<b&&b<=4000; }
export function rangeName(mm,config) {
  if (!config) return 'Umbrales sin confirmar';
  return mm<config.u1_mm ? 'Banda cercana' : mm<config.u2_mm ? 'Banda intermedia' : 'Banda lejana';
}
