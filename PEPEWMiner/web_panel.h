#pragma once
#include <Arduino.h>
static const char PEPEW_PANEL_JS[] PROGMEM=R"JS(
(()=>{'use strict';
const links=Array.from(document.querySelectorAll('nav a[href^="#"]'));
const sections=links.map(a=>document.getElementById(a.hash.slice(1))).filter(Boolean);
const nav=document.querySelector('nav');
function syncNavOffset(){
 if(!nav)return;
 const top=parseFloat(getComputedStyle(nav).top)||0;
 nav.closest('main')?.style.setProperty('--nav-anchor-offset',Math.ceil(nav.getBoundingClientRect().height+top+14)+'px');
}
function highlight(){
 let chosen=sections[0];
 const edge=nav?nav.getBoundingClientRect().bottom+24:120;
 for(const section of sections)if(section.getBoundingClientRect().top<=edge)chosen=section;
 for(const a of links)if(chosen&&a.hash==='#'+chosen.id)a.setAttribute('aria-current','location');else a.removeAttribute('aria-current');
}
let pending=false;addEventListener('scroll',()=>{if(!pending){pending=true;requestAnimationFrame(()=>{pending=false;highlight();});}},{passive:true});
function layoutNav(){syncNavOffset();highlight();}
addEventListener('resize',layoutNav);layoutNav();
if(nav&&typeof ResizeObserver==='function')new ResizeObserver(layoutNav).observe(nav);
const set=(id,value)=>{const el=document.getElementById(id);if(el)el.textContent=value;};
function uptime(s){s=Math.max(0,Math.floor(s));return Math.floor(s/86400)+'d '+Math.floor(s%86400/3600)+'h '+Math.floor(s%3600/60)+'m';}
let busy=false;
async function refresh(){
 if(busy||document.hidden)return;busy=true;
 const controller=new AbortController(),timeout=setTimeout(()=>controller.abort(),3500);
 try{
  const response=await fetch('/snapshot.json',{cache:'no-store',credentials:'same-origin',signal:controller.signal});
  if(response.status===401){location.replace('/login');return;}
  if(!response.ok)throw Error('HTTP '+response.status);
  const s=await response.json();
  const model=s.rate_model==='experimental_ack',live=s.pool_connected&&s.authorized&&s.active;
  const total=s.visit_accepted+s.visit_rejected;
  set('rate-label',model?'ACK estimate':'Pool estimate');
  set('poolrate',s.pool_estimate_valid?Number(s.pool_mhs).toFixed(3)+' MH/s':
    model&&live&&s.model_hps>0?'~'+Number(s.model_hps).toPrecision(4)+' H/s':'--');
  set('pool-server',s.pool_host+':'+s.pool_port);set('rate-source',model?'Experimental · current visit · unverified':s.rate_model==='edison_300s'?'Edison · 5 min estimate':'Unknown profile');
  set('wire-diff',s.wire_diff||'--');set('net-diff',s.net_diff||'--');
  const scale=model?65536:s.rate_model==='edison_300s'?1:0;
  const attempts=scale*s.wire_diff*65536/65535;
  const mean=Math.min(attempts,s.net_diff>0?s.net_diff*4294967296*65536/65535:Infinity)/s.local_hps;
  set('mean-time',live&&mean>0&&Number.isFinite(mean)?
    '~'+(mean>=86400?(mean/86400).toFixed(1)+' d':mean>=3600?(mean/3600).toFixed(2)+' h':
      mean>=60?(mean/60).toFixed(1)+' min':mean.toFixed(2)+' s'):'--');
  set('accept-ratio',total?(100*s.visit_accepted/total).toFixed(2)+'%':'--');
  set('last-accept',s.visit_accepted?s.last_accept_s+' s ago':'None');
  set('last-error',s.last_error||'--');set('pool-age',uptime(s.visit_s));
  set('active-pool',s.pool_label);
  set('physicalrate',Number(s.local_hps).toFixed(2)+' H/s');
  set('share-a',s.visit_accepted);set('share-r',s.visit_rejected);set('uptime',uptime(s.uptime_s));
  const running=s.pool_connected&&s.authorized&&s.active;
  set('connected',!s.pool_connected?(s.retry_s?'Retry in '+s.retry_s+' s':'Disconnected'):
    !running?'Waiting for work':s.reject_run>=3?'Rejected '+(s.last_error||''):s.visit_accepted?'Mining':'Waiting for shares');
  const status=document.getElementById('connected');if(status)status.dataset.state=running&&s.visit_accepted&&s.reject_run<3?'running':'waiting';
  set('live-status','Updated '+new Date().toLocaleTimeString());
  set('core-mode',s.dual_requested?'Dual core':'Single core');
  const dual=document.getElementById('mode-dual'),single=document.getElementById('mode-single');
  if(dual&&single){dual.setAttribute('aria-pressed',String(!!s.dual_wanted));single.setAttribute('aria-pressed',String(!s.dual_wanted));}
 }catch(e){set('live-status','Snapshot unavailable; retrying');}
 finally{clearTimeout(timeout);busy=false;}
}
const settings=document.getElementById('mining-settings');
if(settings){
 const save=document.getElementById('mining-save'),result=document.getElementById('mining-result'),advanced=document.getElementById('pool-advanced');
 const controls=Array.from(settings.querySelectorAll('input,button'));
 const lock=busy=>controls.forEach(e=>{e.disabled=busy;});
 settings.addEventListener('change',e=>{
   if(e.target.name!=='preset')return;
   settings.elements.poolpass.value='';
   if(e.target.value==='4'){advanced.open=true;}
   else{settings.elements.host.value=e.target.dataset.host;settings.elements.port.value=e.target.dataset.port;advanced.open=false;}
 });
 let checking=false,waiting=false,posting=false,started=0;
 async function check(){
   if(checking||posting)return;
   if(waiting&&Date.now()-started>12000){waiting=false;lock(false);result.textContent='Save status unknown. Refresh to verify.';return;}
   checking=true;
   const controller=new AbortController(),timeout=setTimeout(()=>controller.abort(),3500);
   try{
     const r=await fetch('/mining-settings/status',{cache:'no-store',signal:controller.signal});
     if(!r.ok){if(waiting)result.textContent='Cannot read status. Refresh this page to check.';return;}
     const state=Number(await r.text());if(posting)return;
     if(state===1||state===2){if(!waiting)started=Date.now();waiting=true;lock(true);result.textContent='Saving settings...';}
     else{
       if(waiting){waiting=false;if(state===3||state===4||state===5){location.reload();return;}}
       lock(false);
       if(state===3)result.textContent='Settings saved. Check Overview for connection status.';
       else if(state===4)result.textContent='Settings not applied. Check the form and retry.';
       else if(state===5)result.textContent='Storage error. Settings unchanged.';
       else if(state===6)result.textContent='Settings unchanged.';
     }
   }catch(_){if(waiting)result.textContent='Status unavailable; retrying.';}
   finally{clearTimeout(timeout);checking=false;}
 }
 settings.addEventListener('submit',async e=>{
   e.preventDefault();if(waiting||posting)return;posting=true;started=Date.now();
   const data=new URLSearchParams(new FormData(settings));lock(true);
   const controller=new AbortController(),timeout=setTimeout(()=>controller.abort(),6000);
   try{
     const r=await fetch('/mining-settings',{method:'POST',body:data,cache:'no-store',signal:controller.signal});
     result.textContent=await r.text();
     if(r.status===202){waiting=true;settings.elements.poolpass.value='';await check();}
     else lock(false);
   }catch(_){waiting=true;result.textContent='Request status uncertain; checking.';await check();}
   finally{clearTimeout(timeout);posting=false;if(waiting)check();}
 });
 check();setInterval(()=>{if(waiting)check();},750);
}
refresh();setInterval(refresh,10000);document.addEventListener('visibilitychange',()=>{if(!document.hidden)refresh();});
})();
)JS";
