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
function uptime(s){s=Math.max(0,Math.floor(s));return Math.floor(s/86400)+'d '+Math.floor(s%86400/3600)+'h '+Math.floor(s%3600/60)+'m '+s%60+'s';}
const points=[];let lastBoot='',lastUptime=-1;
function plot(s){
 const value=Number(s.local_hps),u=Number(s.uptime_s);
 if(!Number.isFinite(value)||value<0||!Number.isFinite(u))return;
 if(s.boot_id!==lastBoot||u<lastUptime){points.length=0;lastUptime=-1;lastBoot=s.boot_id;}
 if(u===lastUptime)return;lastUptime=u;
 points.push({u,v:value});while(points.length>360||points[0].u<u-3600)points.shift();
 const cv=document.getElementById('ratechart');if(!cv)return;
 const c=cv.getContext('2d');if(!c)return;const w=cv.width,h=cv.height;
 c.clearRect(0,0,w,h);const max=Math.max(10,...points.map(p=>p.v))*1.1;
 c.strokeStyle='#40546a';c.fillStyle='#b6c8d9';c.font='12px system-ui';
 for(let i=0;i<=2;i++){const y=10+i*(h-32)/2;c.beginPath();c.moveTo(45,y);c.lineTo(w-8,y);c.stroke();c.fillText((max*(1-i/2)).toFixed(1),2,y+5);}
 c.strokeStyle='#b9fa57';c.lineWidth=2;c.beginPath();
 const begin=points[0].u,span=Math.max(10,u-begin);
 points.forEach((p,i)=>{const x=45+(w-53)*(p.u-begin)/span,y=10+(h-32)*(1-p.v/max);if(i)c.lineTo(x,y);else c.moveTo(x,y);});c.stroke();
 set('ratechart-note',points.length+' distinct samples · '+Math.round((u-begin)/60)+' min · browser session only');
}
let busy=false;
async function refresh(){
 if(busy||document.hidden)return;busy=true;
 const controller=new AbortController(),timeout=setTimeout(()=>controller.abort(),3500);
 try{
  const response=await fetch('/snapshot.json',{cache:'no-store',credentials:'same-origin',signal:controller.signal});
  if(response.status===401){location.replace('/login');return;}
  if(!response.ok)throw Error('HTTP '+response.status);
  const s=await response.json();
  set('poolrate',Number(s.pool_mhs).toFixed(3)+' MH/s');
  set('physicalrate',Number(s.local_hps).toFixed(2)+' H/s');
  set('shares',s.accepted+' / '+s.rejected);set('uptime',uptime(s.uptime_s));
  set('connected',s.pool_connected?'Yes':'No');set('live-status','Updated '+new Date().toLocaleTimeString());
  const ref=Number(s.reference_hps),opt=Number(s.benchmark_hps);
  if(ref>0&&opt>0)set('bench',ref.toFixed(2)+' / '+opt.toFixed(2)+' H/s ('+((opt/ref-1)*100).toFixed(2)+'%)');
  set('bench-stage','Matrix '+(Number(s.bench_matrix_us)/1000).toFixed(1)+' ms; BLAKE3 '+((Number(s.bench_first_us)+Number(s.bench_final_us))/1000).toFixed(1)+' ms; prepare '+(Number(s.bench_prepare_us)/1000).toFixed(1)+' ms');
  set('core-mode',s.dual_requested?'Dual core':'Single core');set('core-count',s.core0_hashes+' / '+s.core1_hashes);
  set('core-rate',Number(s.core0_hps).toFixed(2)+' / '+Number(s.core1_hps).toFixed(2)+' H/s');
  set('core-shares',s.core0_found+' / '+s.core0_accepted+' · '+s.core1_found+' / '+s.core1_accepted);
  const reasons=['Ready','Manual single','Waiting for memory','Low heap; recovery cooldown','No Core 0 progress; recovery cooldown','Cooldown','Waiting for pool'];
  set('dual-state',(reasons[s.dual_reason]||'Unknown')+' · fallbacks '+s.dual_fallbacks);
  set('share-flow',s.found+' / '+s.submitted+' / '+s.accepted);
  set('stale-flow',s.stale+' / '+s.queue_dropped);
  set('stale-reasons',[s.stale_clean,s.stale_session,s.stale_evicted,s.stale_reused,s.stale_invalid,s.stale_unknown].join(' / '));
  set('late-flow',s.ack_timeouts+' / '+s.late_resolved);
  set('inflight-flow',s.inflight+' / '+s.inflight_limit+' · '+s.gap_ms+' ms');
  set('queue-age',(s.queue_age_count?(s.queue_age_sum_ms/s.queue_age_count).toFixed(0):'--')+' / '+s.queue_age_max_ms+' ms');
  set('reconnect-flow',s.reconnects);
  set('ack-stat',(s.ack_count?(s.ack_latency_sum_ms/s.ack_count).toFixed(0):'--')+' / '+s.ack_p95_upper_ms+' / '+s.ack_p99_upper_ms+' ms');
  set('reject-reasons',[s.reject_stale,s.reject_duplicate,s.reject_low_diff,s.reject_rate_limit,s.reject_other].join(' / '));
  set('disconnect-reasons',[s.disconnect_ack_silent,s.disconnect_ack_stall,s.disconnect_tcp,s.disconnect_handshake,s.disconnect_wifi].join(' / '));
  plot(s);
 }catch(e){set('live-status','Snapshot unavailable; retrying');}
 finally{clearTimeout(timeout);busy=false;}
}
refresh();setInterval(refresh,10000);document.addEventListener('visibilitychange',()=>{if(!document.hidden)refresh();});
})();
)JS";
