#pragma once
#include <Arduino.h>
static const char PEPEW_PANEL_JS[] PROGMEM=R"JS(
(()=>{'use strict';
const links=Array.from(document.querySelectorAll('nav a[href^="#"]'));
const sections=links.map(a=>document.getElementById(a.hash.slice(1))).filter(Boolean);
function highlight(){
 let chosen=sections[0]; const nav=document.querySelector('nav');
 const edge=nav?nav.getBoundingClientRect().bottom+24:120;
 for(const section of sections)if(section.getBoundingClientRect().top<=edge)chosen=section;
 for(const a of links)if(chosen&&a.hash==='#'+chosen.id)a.setAttribute('aria-current','location');else a.removeAttribute('aria-current');
}
let pending=false;addEventListener('scroll',()=>{if(!pending){pending=true;requestAnimationFrame(()=>{pending=false;highlight();});}},{passive:true});
addEventListener('resize',highlight);highlight();
const set=(id,value)=>{const el=document.getElementById(id);if(el)el.textContent=value;};
function uptime(s){s=Math.max(0,Math.floor(s));return Math.floor(s/86400)+'d '+Math.floor(s%86400/3600)+'h '+Math.floor(s%3600/60)+'m '+s%60+'s';}
let busy=false;
async function refresh(){
 if(busy||document.hidden)return;busy=true;
 const controller=new AbortController(),timeout=setTimeout(()=>controller.abort(),3500);
 try{
  const response=await fetch('/snapshot.json',{cache:'no-store',credentials:'same-origin',signal:controller.signal});
  if(!response.ok)throw Error('HTTP '+response.status);
  const s=await response.json();
  set('poolrate',Number(s.pool_mhs).toFixed(3)+' MH/s');
  set('physicalrate',Number(s.local_hps).toFixed(2)+' H/s');
  set('shares',s.accepted+' / '+s.rejected);set('uptime',uptime(s.uptime_s));
  set('connected',s.pool_connected?'Yes':'No');set('live-status','Updated '+new Date().toLocaleTimeString());
 }catch(e){set('live-status','Snapshot unavailable; retrying');}
 finally{clearTimeout(timeout);busy=false;}
}
refresh();setInterval(refresh,10000);document.addEventListener('visibilitychange',()=>{if(!document.hidden)refresh();});
})();
)JS";
