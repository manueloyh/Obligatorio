import {originName,resultName,formatTime,montevideoInput,inputToUTC,thresholdsValid,rangeName} from './model.mjs';
const $ = id => document.getElementById(id);
const number = n => new Intl.NumberFormat('es-UY',{maximumFractionDigits:1}).format(n);
let current = null, config = null, editing = false, mode = null, tab = 'overview', offset = 0, historyQuery = null;
let requestSequence = 0, statusBusy = false, historySequence = 0;
let serverNow = null, datesSet = false, datesEdited = false;
const text = (id,value) => { $(id).textContent=value; };
function message(id,value,error=false) { const el=$(id); el.textContent=value; el.hidden=!value; el.classList.toggle('error',error); }
function tone(id,value,type) { text(id,value); $(id).dataset.tone=type; }
function busy(button,active,label) { button.disabled=active; button.setAttribute('aria-busy',String(active)); button.textContent=label; }
class APIError extends Error { constructor(error) { super(error.message||'No se pudo completar la operación.'); this.code=error.code; this.persisted=error.persisted; } }
async function api(path,method='GET',body) {
  const controller=new AbortController(), timer=setTimeout(()=>controller.abort(),8000);
  let response;
  try { response=await fetch(path,{method,cache:'no-store',signal:controller.signal,...(body===undefined?{}:{headers:{'Content-Type':'application/json'},body:JSON.stringify(body)})}); }
  catch(error) { throw new Error(error.name==='AbortError'?'No se recibió respuesta a tiempo. No se reenvió la operación; consultá el estado antes de repetir.':'No se pudo conectar con el servidor. Revisá la red y volvé a consultar.'); }
  finally { clearTimeout(timer); }
  let result;
  try { result=await response.json(); } catch { throw new Error('El servidor no devolvió una respuesta válida.'); }
  if (!response.ok || result.ok!==true) throw new APIError(result.error||{});
  if (result.server_time) {
    serverNow = new Date(result.server_time);
    if (!datesSet && !datesEdited && !new URL(location.href).searchParams.has('desde')) {
      $('since').value=montevideoInput(new Date(serverNow.getTime()-3600000));
      $('until').value=montevideoInput(serverNow); datesSet=true;
    }
    $('clock-message').hidden=Math.abs(serverNow.getTime()-Date.now())<60000;
    text('clock-message',`Los relojes de la laptop y la Raspberry difieren. Las fechas iniciales usan la hora del servidor: ${formatTime(result.server_time)} (Uruguay).`);
  }
  if (result.mode) {
    mode=result.mode;
    text('environment',mode==='demo'?'Demostración: datos simulados. No hay una placa conectada a esta vista.':'Conectado al gestor local de la Raspberry.');
    text('mode-label',mode==='demo'?'Modo demostración':'Modo gestor');
    $('demo-tools').hidden=mode!=='demo';
  }
  return result;
}
function showConfig(value) {
  config=value;
  const show=v=>v ? `${number(v.u1_mm)} / ${number(v.u2_mm)} mm` : 'Sin confirmar';
  text('desired',show(value.deseada)); text('applied',show(value.aplicada));
  tone('sync',value.sincronizada?'Confirmada':'Pendiente de aplicación',value.sincronizada?'success':'warning');
  tone('configuration-health',value.sincronizada?'Sincronizada':'Pendiente',value.sincronizada?'success':'warning');
  text('threshold-summary',show(value.aplicada));
  if (!editing && value.deseada) { $('u1').value=value.deseada.u1_mm; $('u2').value=value.deseada.u2_mm; updateBands(); }
}
function renderStatus(s) {
  current=s;
  tone('connection',s.conectado?'Conectada':'Sin conexión',s.conectado?'success':'error');
  tone('storage',s.almacenamiento_ok?'Disponible':'No disponible',s.almacenamiento_ok?'success':'error');
  text('observed',s.conectado&&s.observado_en?`Estado recibido el ${formatTime(s.observado_en)} (Uruguay).`:'Sin estado reciente de la STM32. Las observaciones conservadas pueden ser antiguas.');
  const valid=s.ultima_valida;
  $('distance').classList.toggle('is-empty',!valid);
  text('distance',valid?number(valid.distancia_mm):'Sin datos'); $('distance-unit').hidden=!valid;
  text('range',valid?rangeName(valid.distancia_mm,s.configuracion?.aplicada):'Sin banda calculada');
  text('age',valid?`Antigüedad al consultar: ${number(valid.edad_ms/1000)} s`:'Sin medida válida');
  text('valid-origin',valid?`ID ${valid.id_stm32}, origen ${originName(valid.origen).toLowerCase()}.`:'No se recibió una medida válida.');
  const last=s.ultimo_intento;
  tone('sensor-result',last?resultName(last.resultado):'Sin datos',last?(last.resultado?'error':'success'):'neutral');
  text('attempt',last?`ID ${last.id_stm32}, origen ${originName(last.origen).toLowerCase()}.`:'No se recibió un intento.');
  text('frequency',s.semiperiodo_ms===null||s.semiperiodo_ms===undefined?'Sin confirmar':s.semiperiodo_ms===0?'Apagado':`${number(500/s.semiperiodo_ms)} Hz`);
  if(s.configuracion) showConfig(s.configuracion);
}
async function refresh() {
  if(statusBusy) return;
  statusBusy=true; const seq=++requestSequence;
  busy($('refresh'),true,'Consultando…');
  try { const r=await api('/api/v1/status'); if(seq===requestSequence) { renderStatus(r.data); message('global-message',''); } }
  catch(error) { if(!mode)text('environment','Sin respuesta del gestor. No se activó una demostración.'); message('global-message',error.message,true); tone('connection','Estado no disponible','error'); text('observed','No se pudo actualizar. Los valores conservados no son una lectura reciente.'); }
  finally { statusBusy=false; busy($('refresh'),false,'Consultar estado'); }
}
function rowsInto(id,rows) {
  const target=$(id); target.replaceChildren();
  if(!rows.length) { const tr=target.insertRow(); const cell=tr.insertCell(); cell.colSpan=5; cell.textContent='No hay registros en este intervalo.'; return; }
  for(const r of rows) {
    const tr=target.insertRow();
    for(const value of [formatTime(r.recibido_en),String(r.id_stm32),r.distancia_mm===null?'Sin medida':`${number(r.distancia_mm)} mm`,originName(r.origen),resultName(r.resultado)]) tr.insertCell().textContent=value;
    tr.lastElementChild.dataset.tone=r.resultado?'error':'neutral';
  }
}
async function recent() {
  const now=serverNow||new Date(), since=new Date(now.getTime()-120000);
  const q=new URLSearchParams({desde:nowSecond(since),hasta:nowSecond(now),limit:6,offset:0,orden:'desc'});
  try { const r=await api('/api/v1/history?'+q); rowsInto('recent-rows',r.data.items); text('recent-message',r.data.hay_mas?'Hay más registros en el intervalo. Abrí el historial para recorrerlos.':''); }
  catch(error) { rowsInto('recent-rows',[]); text('recent-message',`No se pudo consultar el historial: ${error.message}`); }
}
function nowSecond(date) { return date.toISOString().slice(0,19)+'Z'; }
function chooseTab(value,save=true) {
  tab=['overview','history','config'].includes(value)?value:'overview';
  document.querySelectorAll('.page').forEach(el=>el.hidden=el.id!=='page-'+tab);
  document.querySelectorAll('.tabs [data-tab]').forEach(el=>{ if(el.dataset.tab===tab)el.setAttribute('aria-current','page');else el.removeAttribute('aria-current'); });
  if(save) { const url=new URL(location.href); url.searchParams.set('tab',tab); history.replaceState(null,'',url); }
}
document.querySelectorAll('[data-tab]').forEach(el=>el.addEventListener('click',()=>chooseTab(el.dataset.tab)));
$('refresh').addEventListener('click',async()=>{ await refresh(); await recent(); });
$('measure').addEventListener('click',async()=>{
  busy($('measure'),true,'Midiendo…'); message('measure-result','');
  try {
    const result=await api('/api/v1/measure','POST',{}), a=result.data.adquisicion;
    const description=a.resultado?`La adquisición nueva falló: ${resultName(a.resultado)}.`:`Adquisición nueva: ${number(a.distancia_mm)} mm.`;
    message('measure-result',`${description} ID ${a.id_stm32}, origen ${originName(a.origen).toLowerCase()}. ${result.data.persisted?'Registro guardado.':'El resultado no se guardó en el historial.'}`,a.resultado!==0||!result.data.persisted);
    await refresh(); await recent();
  } catch(error) { message('measure-result',error.message,true); }
  finally { busy($('measure'),false,'Medir ahora'); }
});
function updateBands() {
  const a=$('u1').value,b=$('u2').value;
  text('near-label',a?`Menos de ${a} mm`:'Ingresá U1');
  text('mid-label',a&&b?`${a} a menos de ${b} mm`:'Ingresá U1 y U2');
  text('far-label',b?`${b} mm o más`:'Ingresá U2');
}
for(const id of ['u1','u2']) $(id).addEventListener('input',()=>{ editing=true; updateBands(); text('config-state','Hay cambios sin guardar.'); });
async function getConfig() {
  try { const r=await api('/api/v1/config'); showConfig(r.data); }
  catch(error) { text('config-state',error.message); $('config-state').dataset.tone='error'; }
}
$('refresh-config').addEventListener('click',async()=>{ busy($('refresh-config'),true,'Consultando…'); try {await getConfig();}finally{busy($('refresh-config'),false,'Consultar configuración');} });
$('config-form').addEventListener('submit',async event=>{
  event.preventDefault(); const a=Number($('u1').value),b=Number($('u2').value);
  if(!thresholdsValid(a,b)) { text('config-state','Usá enteros: 20 ≤ U1 < U2 ≤ 4000 mm.'); $('u1').focus(); return; }
  busy($('apply'),true,'Guardando y comprobando…'); $('u1').disabled=$('u2').disabled=true;
  try { const r=await api('/api/v1/config','PUT',{u1_mm:a,u2_mm:b}); if(r.data.persisted!==true)throw new Error('El gestor no confirmó el guardado. Consultá la configuración antes de repetir.'); editing=false; showConfig(r.data); tone('config-state',r.data.sincronizada?'Guardados y aplicados.':'Guardados; falta confirmar su aplicación.',r.data.sincronizada?'success':'warning'); await refresh(); }
  catch(error) { tone('config-state',error.persisted?'Guardados en Raspberry. Aplicación pendiente; no hace falta volver a guardarlos.':error.message,error.persisted?'warning':'error'); if(error.persisted){editing=false;await getConfig();} }
  finally { $('u1').disabled=$('u2').disabled=false; busy($('apply'),false,'Guardar y aplicar'); }
});
function queryDates() {
  const desde=inputToUTC($('since').value),hasta=inputToUTC($('until').value);
  if(desde>hasta) throw new Error('Desde debe ser anterior o igual a hasta.');
  return {desde,hasta};
}
async function search(reset=false) {
  const seq=++historySequence;
  try {
    if(reset||!historyQuery) {historyQuery=queryDates(); offset=0;}
    busy($('search'),true,'Consultando…'); $('previous').disabled=$('next').disabled=true;
    const q=new URLSearchParams({...historyQuery,limit:100,offset,orden:'desc'});
    const r=await api('/api/v1/history?'+q); if(seq!==historySequence)return;
    rowsInto('history-rows',r.data.items);
    text('history-summary',r.data.items.length?`Mostrando ${offset+1} a ${offset+r.data.items.length}${r.data.hay_mas?'; hay más registros.':'.'}`:'No hay registros en este intervalo.');
    text('page-number',`Página ${offset/100+1}`); $('previous').disabled=offset===0; $('next').disabled=!r.data.hay_mas;
    const url=new URL(location.href); for(const [k,v] of Object.entries({...historyQuery,offset}))url.searchParams.set(k,String(v)); history.replaceState(null,'',url);
  }catch(error){ rowsInto('history-rows',[]); text('history-summary',error.message); $('history-summary').dataset.tone='error'; }
  finally{if(seq===historySequence)busy($('search'),false,'Buscar registros');}
}
$('history-form').addEventListener('submit',event=>{event.preventDefault();search(true);});
for(const id of ['since','until']) $(id).addEventListener('input',()=>{datesEdited=true;});
$('previous').addEventListener('click',()=>{offset=Math.max(0,offset-100);search();});
$('next').addEventListener('click',()=>{offset+=100;search();});
$('export').addEventListener('click',()=>{
  try { const q=new URLSearchParams(queryDates()); const link=document.createElement('a'); link.href='/api/v1/history.csv?'+q; link.download='mediciones.csv'; document.body.append(link); link.click(); link.remove(); text('history-summary','Descarga solicitada. Revisá su finalización en el navegador; no se cargó el CSV en memoria de la página.'); }
  catch(error){text('history-summary',error.message);}
});
$('scenario-form').addEventListener('submit',async event=>{
  event.preventDefault(); try{const r=await api('/api/demo/scenario','POST',{scenario:$('scenario').value});renderStatus(r.data);await recent();}catch(error){message('global-message',error.message,true);}
});
const url=new URL(location.href);
$('since').value=montevideoInput(new Date(Date.now()-3600000)); $('until').value=montevideoInput(new Date());
try {if(url.searchParams.has('desde')&&url.searchParams.has('hasta')){$('since').value=montevideoInput(new Date(url.searchParams.get('desde')));$('until').value=montevideoInput(new Date(url.searchParams.get('hasta')));historyQuery=queryDates();const n=Number(url.searchParams.get('offset'));offset=Number.isInteger(n)&&n>=0&&n%100===0?n:0;}}catch{historyQuery=null;offset=0;}
chooseTab(url.searchParams.get('tab'),false);
await refresh(); await recent(); if(tab==='history'&&historyQuery)await search();
