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
  set('poolrate',s.pool_estimate_valid===false?'--':Number(s.pool_mhs).toFixed(3)+' MH/s');
  set('active-pool',s.active_pool===1?'Foztor (reserve)':'Configured primary');
  set('physicalrate',Number(s.local_hps).toFixed(2)+' H/s');
  set('shares',s.accepted+' / '+s.rejected);set('uptime',uptime(s.uptime_s));
  const running=s.pool_connected&&s.authorized&&s.active;
  set('connected',running?'Mining':s.pool_connected?'Waiting for work':'Disconnected');
  const status=document.getElementById('connected');if(status)status.dataset.state=running?'running':'waiting';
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
 let checking=false,waiting=false;
 async function check(){
   if(checking)return;checking=true;
   const controller=new AbortController(),timeout=setTimeout(()=>controller.abort(),3500);
   try{
     const r=await fetch('/mining-settings/status',{cache:'no-store',signal:controller.signal});
     if(!r.ok){if(waiting)result.textContent='Cannot read status. Refresh this page to check.';return;}
     const state=Number(await r.text());
     if(state===1||state===2){waiting=true;lock(true);result.textContent='Testing new pool...';}
     else{
       if(waiting){waiting=false;location.reload();return;}
       lock(false);
       if(state===3)result.textContent='Settings saved. Mining resumed.';
       else if(state===4)result.textContent='Previous settings restored: new pool did not accept a share.';
       else if(state===5)result.textContent='Storage error. Previous settings restored.';
       else if(state===6)result.textContent='Settings unchanged.';
     }
   }catch(_){if(waiting)result.textContent='Status unavailable; retrying.';}
   finally{clearTimeout(timeout);checking=false;}
 }
 settings.addEventListener('submit',async e=>{
   e.preventDefault();if(waiting||checking)return;
   const data=new URLSearchParams(new FormData(settings));lock(true);
   const controller=new AbortController(),timeout=setTimeout(()=>controller.abort(),6000);
   try{
     const r=await fetch('/mining-settings',{method:'POST',body:data,cache:'no-store',signal:controller.signal});
     result.textContent=await r.text();
     if(r.status===202){waiting=true;settings.elements.poolpass.value='';await check();}
     else lock(false);
   }catch(_){waiting=true;result.textContent='Request status uncertain; checking.';await check();}
   finally{clearTimeout(timeout);}
 });
 check();setInterval(()=>{if(waiting)check();},2000);
}
refresh();setInterval(refresh,10000);document.addEventListener('visibilitychange',()=>{if(!document.hidden)refresh();});
})();
)JS";
