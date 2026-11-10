'use strict';
const $ = id => document.getElementById(id);
const errors = ['Correcto', 'Parámetro inválido', 'Sin inicializar', 'Ocupado', 'Sin eco', 'Eco incompleto', 'Echo alto', 'Fuera de rango', 'Captura inválida'];
let state = null, chartRows = [], edited = false, toastTimer, polling = false, activeTab = 'overview', lastHistoryQuery = null;
let chartEnd = Date.now(), historyDefaultsSet = false;
const number = n => new Intl.NumberFormat('es-UY', {maximumFractionDigits: 1}).format(n);
const escapeHTML = s => String(s).replace(/[&<>"']/g, c => ({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));
const timeLabel = (s, full=false) => new Date(s).toLocaleString('es-UY', full ? {day:'2-digit',month:'2-digit',year:'numeric',hour:'2-digit',minute:'2-digit',second:'2-digit'} : {hour:'2-digit',minute:'2-digit',second:'2-digit'});

async function api(path, body) {
  const response = await fetch(path, body === undefined ? {cache:'no-store'} : {method:'POST', headers:{'Content-Type':'application/json'}, body:JSON.stringify(body)});
  const result = await response.json();
  if (!response.ok) throw new Error(result.error || 'No se pudo completar la solicitud');
  return result;
}
function toast(message, error=false) {
  $('toast').textContent = message;
  $('toast').className = error ? 'error' : '';
  $('toast').hidden = false;
  clearTimeout(toastTimer);
  toastTimer = setTimeout(() => $('toast').hidden = true, error ? 9000 : 5000);
}
function tab(name) {
  activeTab = name;
  window.scrollTo({top:0, behavior:'instant'});
  document.querySelectorAll('.page').forEach(el => el.hidden = el.id !== 'page-' + name);
  document.querySelectorAll('.nav').forEach(el => el.classList.toggle('active', el.dataset.tab === name));
  $('crumb').textContent = {overview:'Vista general',history:'Historial',config:'Configuración'}[name];
  if (name === 'overview') requestAnimationFrame(drawChart);
  if (name === 'history' && !lastHistoryQuery) searchHistory();
}
document.querySelectorAll('[data-tab]').forEach(el => el.addEventListener('click', () => tab(el.dataset.tab)));

function update(s) {
  state = s;
  $('demo-banner').hidden = s.mode !== 'demo';
  $('offline-banner').hidden = s.connected;
  $('offline-banner').textContent = s.connected ? '' : 'Sin comunicación reciente. ' + s.message + '. Los valores conservados pueden estar desactualizados.';
  $('connection').textContent = s.mode === 'demo' ? 'Simulación activa' : (s.connected ? 'Dispositivo en línea' : 'Dispositivo sin conexión');
  $('connection-dot').classList.toggle('online', s.connected);
  $('distance').textContent = s.valid ? number(s.mm) : '—';
  $('age').textContent = s.valid ? 'Hace ' + number(s.age_ms / 1000) + ' s' : 'Sin medida válida';
  $('range').textContent = !s.valid ? 'Sin lectura' : s.u1 === null ? 'Sin umbrales' : s.mm < s.u1 ? 'Banda cercana' : s.mm < s.u2 ? 'Banda intermedia' : 'Banda lejana';
  $('sensor-result').textContent = s.last_error === null ? 'Esperando' : (errors[s.last_error] || 'Desconocido');
  $('sensor-result').style.color = s.last_error ? '#b1844e' : '';
  $('attempt').textContent = s.last_error === null ? 'Sin intentos recibidos' : '#' + s.last_id + ' · ' + (s.last_origin === 'B' ? 'Pulsador' : 'Periódica');
  $('frequency').textContent = s.half_ms === null ? '—' : number(s.half_ms ? 500 / s.half_ms : 0);
  $('led-indicator').classList.toggle('on', s.connected && s.half_ms > 0);
  $('origin').textContent = !s.valid ? '—' : (s.valid_origin === 'B' ? 'Pulsador' : 'Periódica');
  $('threshold-summary').textContent = s.u1 === null ? 'Sin confirmar' : `${s.u1} / ${s.u2} mm`;
  $('channel').textContent = s.mode === 'demo' ? 'Simulador local' : `${s.baud} · 8N1`;
  $('chart-mode').textContent = s.mode === 'demo' ? 'Datos simulados' : 'Datos recibidos por UART';
  $('updated').textContent = 'Actualizado ' + timeLabel(s.server_time);
  const serverNow = new Date(s.server_time).getTime();
  $('clock-banner').hidden = Math.abs(serverNow - Date.now()) < 60000;
  $('clock-banner').textContent = 'Los relojes de la laptop y la Raspberry difieren. Las gráficas y fechas iniciales usan la hora de la Raspberry: ' + timeLabel(s.server_time, true) + '. Revisá su reloj para que el historial tenga la fecha correcta.';
  if (!historyDefaultsSet) {
    $('since').value = localInput(new Date(serverNow - 3600000));
    $('until').value = localInput(new Date(serverNow + 60000));
    historyDefaultsSet = true;
  }
  if (!edited && s.u1 !== null) { $('u1').value = s.u1; $('u2').value = s.u2; updateBands(); }
  $('config-state').textContent = edited ? 'Cambios pendientes de aplicar' : s.u1 === null ? 'Esperando GET_STATUS' : (s.mode === 'demo' ? 'Vigentes en el simulador' : 'Vigentes en el STM32');
}
function updateBands() {
  const a = $('u1').value, b = $('u2').value;
  $('near-label').textContent = a ? `< ${a} mm` : '—';
  $('mid-label').textContent = a && b ? `${a} a < ${b} mm` : '—';
  $('far-label').textContent = b ? `≥ ${b} mm` : '—';
}
['u1','u2'].forEach(id => $(id).addEventListener('input', () => { edited = true; $('config-state').textContent = 'Cambios pendientes de aplicar'; updateBands(); }));

function renderRows(rows, full=false) {
  if (!rows.length) return '<tr><td colspan="5" class="empty-cell">No hay registros en este período.</td></tr>';
  return rows.map(r => `<tr><td>${escapeHTML(timeLabel(r.received_at, full))}</td><td class="mono">#${r.device_id}</td><td><strong>${r.mm === null ? '—' : number(r.mm) + ' mm'}</strong></td><td><span class="origin-tag">${r.origin === 'B' ? '◦ Pulsador' : '↻ Periódica'}</span></td><td><span class="row-status ${r.error === null ? '' : 'error'}"><i></i>${escapeHTML(r.error === null ? 'Correcto' : errors[r.error] || 'Error')}</span></td></tr>`).join('');
}
async function poll() {
  if (polling) return;
  polling = true;
  try {
    const [statusResult, historyResult] = await Promise.allSettled([api('/api/status'), api('/api/history?seconds=120')]);
    if (statusResult.status === 'fulfilled') {
      update(statusResult.value);
    } else {
      console.error('Consulta de estado:', statusResult.reason);
      $('connection').textContent = 'Estado no disponible';
      $('connection-dot').classList.remove('online');
      $('offline-banner').hidden = false;
      $('offline-banner').textContent = 'No se pudo actualizar el estado: ' + statusResult.reason.message;
    }
    if (historyResult.status === 'fulfilled') {
      const h = historyResult.value;
      $('records').textContent = number(h.total);
      $('recent-rows').innerHTML = renderRows(h.rows.slice(0, 5));
      chartRows = h.rows.slice().reverse();
      chartEnd = new Date(h.server_time).getTime();
      $('data-banner').hidden = true;
      if (activeTab === 'overview') drawChart();
    } else {
      console.error('Consulta de historial:', historyResult.reason);
      $('data-banner').hidden = false;
      $('data-banner').textContent = 'No se pudo actualizar el historial: ' + historyResult.reason.message;
    }
  } catch (error) {
    console.error('Interfaz:', error);
    $('data-banner').hidden = false;
    $('data-banner').textContent = 'Error al mostrar los datos: ' + error.message;
  } finally { polling = false; }
}
$('refresh').addEventListener('click', async () => {
  const button = $('refresh'); button.disabled = true; button.textContent = 'Consultando…';
  try {
    update(await api('/api/status/refresh', {}));
    toast(state.mode === 'demo' ? 'Estado consultado en el simulador.' : 'Estado recibido del STM32. GET_STATUS no dispara una medición nueva.');
  } catch (error) { toast(error.message, true); }
  finally { button.disabled = false; button.textContent = '↻ Consultar estado'; }
});
$('config-form').addEventListener('submit', async event => {
  event.preventDefault();
  const u1 = Number($('u1').value), u2 = Number($('u2').value);
  if (!Number.isInteger(u1) || !Number.isInteger(u2) || !(20 <= u1 && u1 < u2 && u2 <= 4000)) return toast('Usá enteros que cumplan 20 ≤ U1 < U2 ≤ 4000 mm.', true);
  $('apply').disabled = true; $('u1').disabled = true; $('u2').disabled = true; $('apply').textContent = 'Esperando confirmación…';
  try {
    const result = await api('/api/config', {u1, u2});
    edited = false; update(result);
    toast(result.mode === 'demo' ? `Simulación: umbrales aplicados a ${u1} y ${u2} mm.` : `ACK recibido: umbrales aplicados a ${u1} y ${u2} mm.`);
  } catch (error) { toast(error.message, true); }
  finally { $('apply').disabled = false; $('u1').disabled = false; $('u2').disabled = false; $('apply').textContent = 'Aplicar umbrales →'; }
});

function localInput(date) { return new Date(date.getTime() - date.getTimezoneOffset() * 60000).toISOString().slice(0,16); }
$('since').value = localInput(new Date(Date.now() - 3600000));
$('until').value = localInput(new Date(Date.now() + 60000));
['since','until'].forEach(id => $(id).addEventListener('input', () => { historyDefaultsSet = true; }));
function historyQuery() {
  const since = new Date($('since').value), until = new Date($('until').value);
  if (isNaN(since) || isNaN(until) || since > until) throw new Error('Elegí un intervalo válido: desde debe ser anterior a hasta.');
  return new URLSearchParams({desde:since.toISOString(), hasta:until.toISOString()}).toString();
}
async function searchHistory() {
  const button = $('history-form').querySelector('[type=submit]'); button.disabled = true;
  try {
    const query = historyQuery();
    const result = await api('/api/history?' + query);
    lastHistoryQuery = query;
    $('history-rows').innerHTML = renderRows(result.rows, true);
    $('history-summary').textContent = `${number(result.count)} registros encontrados${result.count > result.limit ? ' · Mostrando los ' + result.limit + ' más recientes. Acotá el intervalo para ver los anteriores.' : ''}.`;
  } catch (error) { toast(error.message, true); }
  finally { button.disabled = false; }
}
$('history-form').addEventListener('submit', e => { e.preventDefault(); searchHistory(); });
$('export').addEventListener('click', async () => {
  try {
    const response = await fetch('/api/export?' + historyQuery());
    if (!response.ok) throw new Error((await response.json()).error);
    const url = URL.createObjectURL(await response.blob());
    const a = document.createElement('a'); a.href = url; a.download = 'nodo-historial.csv'; a.click();
    setTimeout(() => URL.revokeObjectURL(url), 2000);
    toast('CSV exportado: hasta 10.000 registros del intervalo seleccionado.');
  } catch (error) { toast(error.message, true); }
});

function drawChart() {
  const canvas = $('chart'), rect = canvas.getBoundingClientRect();
  if (!rect.width || !rect.height) return;
  const ratio = window.devicePixelRatio || 1;
  canvas.width = Math.round(rect.width * ratio); canvas.height = Math.round(rect.height * ratio);
  const ctx = canvas.getContext('2d'); ctx.scale(ratio, ratio);
  const w = rect.width, h = rect.height, left = 42, top = 15, right = 12, bottom = 32;
  const cw = w - left - right, ch = h - top - bottom;
  const samples = chartRows.filter(r => r.mm !== null);
  $('chart-empty').hidden = samples.length > 0;
  const max = Math.max(1000, Math.ceil(Math.max(0,...samples.map(r => r.mm)) / 250) * 250);
  ctx.font = '9px system-ui'; ctx.textBaseline = 'middle';
  for (let i=0;i<=4;i++) {
    const y = top + ch * i / 4;
    ctx.strokeStyle = '#edf0e9'; ctx.lineWidth=1; ctx.beginPath(); ctx.moveTo(left,y); ctx.lineTo(w-right,y); ctx.stroke();
    ctx.fillStyle = '#96a18f'; ctx.textAlign='right'; ctx.fillText(number(max * (1-i/4)), left-10,y);
  }
  const end = chartEnd, start = end - 120000;
  ctx.textAlign='center';
  for (let i=0;i<=4;i++) {
    const t = start + 120000*i/4;
    ctx.fillText(new Date(t).toLocaleTimeString('es-UY',{hour:'2-digit',minute:'2-digit'}),left+cw*i/4,h-12);
  }
  if (!samples.length) return;
  const x = r => left + Math.max(0,Math.min(1,(new Date(r.received_at).getTime()-start)/120000))*cw;
  const y = r => top + ch*(1-r.mm/max);
  // Un error interrumpe la curva: no dibujar una distancia inventada.
  const segments=[]; let segment=[];
  chartRows.forEach(r => { if(r.mm === null){ if(segment.length) segments.push(segment); segment=[]; } else segment.push(r); });
  if(segment.length) segments.push(segment);
  segments.forEach(rows => {
    const gradient=ctx.createLinearGradient(0,top,0,top+ch);gradient.addColorStop(0,'#78ad6a36');gradient.addColorStop(1,'#78ad6a03');
    ctx.beginPath(); ctx.moveTo(x(rows[0]),top+ch); rows.forEach(r => ctx.lineTo(x(r),y(r))); ctx.lineTo(x(rows[rows.length-1]),top+ch); ctx.closePath();ctx.fillStyle=gradient;ctx.fill();
    ctx.beginPath(); rows.forEach((r,i) => i ? ctx.lineTo(x(r),y(r)) : ctx.moveTo(x(r),y(r)));ctx.strokeStyle='#3d8063';ctx.lineWidth=2;ctx.lineJoin='round';ctx.stroke();
  });
  const last=samples[samples.length-1];ctx.beginPath();ctx.arc(x(last),y(last),3.5,0,Math.PI*2);ctx.fillStyle='#306b51';ctx.fill();ctx.strokeStyle='#fff';ctx.lineWidth=2;ctx.stroke();
}
window.addEventListener('resize', drawChart);
poll();setInterval(poll,3000);
