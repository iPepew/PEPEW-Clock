#pragma once
#include <Arduino.h>
// Shared, offline-only theme. No fonts, scripts or images fetched from the Internet.
static const char PEPEW_WEB_STYLE[] PROGMEM=R"CSS(
<style>*{box-sizing:border-box}html{color-scheme:dark}body{margin:0;min-height:100vh;background:#0c1420;background-image:radial-gradient(ellipse at 15% 10%,#1d3b3444,transparent 55%),repeating-linear-gradient(60deg,transparent 0 39px,#527e6720 40px 41px,transparent 42px 80px),repeating-linear-gradient(-60deg,transparent 0 39px,#527e6715 40px 41px,transparent 42px 80px);color:#edf4ff;font:16px system-ui,sans-serif;padding:clamp(12px,4vw,26px)}main{max-width:570px;margin:auto;background:#172438;border:1px solid #34465e;border-radius:22px;padding:clamp(16px,4vw,26px);box-shadow:0 14px 38px #0005}main{--section-inset:17px;--nav-anchor-offset:126px}section,fieldset,details{background:#101b2b;border:1px solid #34465e;border-radius:14px;padding:16px;margin:14px 0;min-width:0}h1,.logo{color:#b9fa57;font-size:clamp(25px,7vw,38px);font-weight:850;letter-spacing:1px;margin:0}h2{font-size:19px}h1,.logo,.sub{text-align:center}.sub,small,dt{color:#b6c8d9}label{display:block;margin:14px 0 6px;font-weight:600}input,select,button{width:100%;padding:13px;border-radius:10px;border:1px solid #536a81;background:#0e192a;color:white;font:inherit;min-height:44px}select,option{color-scheme:dark;background:#101b2b;color:#edf4ff}button{margin:12px 0 0;background:#b9fa57;color:#17230b;font-weight:800;border:0;cursor:pointer}button.secondary{background:#21334b;color:#edf4ff;border:1px solid #52667e}button.danger{background:#a52c3a;color:white}button:disabled{opacity:.45}input[type=radio],input[type=checkbox]{width:auto;min-height:0;accent-color:#b9fa57}label.choice{padding:12px;border:1px solid #40546a;border-radius:10px;background:#172438;margin:6px 0}small{display:block;margin-top:6px}a{color:#b9fa57}html{scroll-behavior:smooth}nav{display:grid;grid-template-columns:repeat(4,minmax(0,1fr));gap:6px;position:sticky;top:8px;z-index:2;isolation:isolate;min-width:0;margin-inline:var(--section-inset);width:auto;background:#172438;padding:6px;border:1px solid #34465e;border-radius:12px}nav a{display:flex;align-items:center;justify-content:center;text-align:center;min-width:0;min-height:44px;padding:8px 3px;overflow-wrap:anywhere;line-height:1.25;border:1px solid #6b965b66;border-radius:9px;background:#b9fa5710;color:#d9f7af;text-decoration:none;font-size:13px;font-weight:650;transition:background .16s,border-color .16s,color .16s}nav a:hover,nav a:focus-visible{background:#b9fa5730;border-color:#b9fa57;color:#fff}nav a[aria-current='location']{background:#b9fa57;color:#17230b;border-color:#b9fa57}section[id]{scroll-margin-top:var(--nav-anchor-offset,126px)}@media(min-width:421px) and (max-width:480px){nav a{font-size:12px}}@media(max-width:420px){nav{grid-template-columns:repeat(2,minmax(0,1fr))}}@media(prefers-reduced-motion:reduce){html{scroll-behavior:auto}nav a{transition:none}}dd{margin:0 0 10px;overflow-wrap:anywhere}summary{cursor:pointer;color:#b9fa57}input:focus-visible,button:focus-visible,select:focus-visible,a:focus-visible{outline:2px solid #b9fa57;outline-offset:3px}.notice{border-left:3px solid #b9fa57;padding:12px;background:#101b2b;border-radius:8px}.error{border-color:#ff8585}.row{display:flex;gap:8px;align-items:center}.row>*{min-width:0}.row button{width:auto;margin:0}footer{color:#b6c8d9;text-align:center;margin-top:20px;font-size:12px}[hidden]{display:none!important}
/* Compact owner overview. All detailed diagnostics remain in exported logs. */
.overview-rates{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:8px;margin:12px 0}
.overview-rates>div{background:#172438;border:1px solid #34465e;border-radius:10px;padding:10px;min-width:0}
.overview-rates small{margin:0 0 5px;font-size:12px}
.overview-rates strong{font-size:clamp(16px,4.5vw,24px);color:#b9fa57;line-height:1.3;overflow-wrap:anywhere}
.overview-rows{display:grid;grid-template-columns:minmax(0,1fr) minmax(0,1fr);align-items:center;gap:0;margin:6px 0}
.overview-rows dt,.overview-rows dd{padding:9px 0;margin:0;border-bottom:1px solid #34465e;font-size:14px}
.overview-rows dd{text-align:right;font-weight:650;overflow-wrap:anywhere}
.overview-rows dd[data-state='running']{color:#b9fa57}
.overview-rows dd[data-state='waiting']{color:#f2c47c}
.compact-mode{padding:10px}.mode-grid{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:8px}
.mode-grid button[aria-pressed='true']{background:#b9fa57;color:#17230b;border-color:#b9fa57}
@media(max-width:340px){.overview-rates{grid-template-columns:1fr}}
/* Shared action controls: native anchors for GET/download, buttons for POST. */
.action-stack{display:grid;grid-template-columns:minmax(0,1fr);gap:10px;margin:12px 0}
.action-stack form{margin:0;min-width:0}
a.action-button,button.action-button{display:flex;align-items:center;justify-content:center;text-align:center;gap:8px;width:100%;min-height:48px;margin:0;padding:13px 10px;border:1px solid #52667e;border-radius:10px;background:#21334b;color:#edf4ff;font:inherit;font-weight:750;line-height:1.35;text-decoration:none;overflow-wrap:anywhere;cursor:pointer;-webkit-tap-highlight-color:transparent}
a.action-button.download{background:#243a38;color:#b9fa57;border-color:#536d4e}
a.action-button:hover,button.action-button:hover{border-color:#b9fa57;filter:brightness(1.09)}
a.action-button:active,button.action-button:active{filter:brightness(.91)}
button.action-button.danger{background:#34232e;border-color:#a65a64;color:#ffb5bb}
.action-stack.separated{margin-top:20px;padding-top:14px;border-top:1px solid #34465e}
@media(max-width:420px){a.action-button,button.action-button{min-height:48px;font-size:15px}}
.pool-card{display:flex;align-items:center;gap:12px;padding:14px;border:1px solid #40546a;border-radius:12px;background:#172438;cursor:pointer;margin:8px 0}
.pool-card:has(input:checked){border-color:#b9fa57;background:#24372c}
.pool-card span{min-width:0;overflow-wrap:anywhere}.pool-card small{font-weight:400;font-size:12px}.pool-card input{flex:none}
nav a{white-space:nowrap;overflow-wrap:normal;font-size:12px}
@media(max-width:420px){nav{grid-template-columns:repeat(4,minmax(0,1fr));margin-inline:0;gap:3px;padding:4px}nav a{font-size:11px;padding:6px 1px}}
.share-row{grid-column:1/-1;display:flex;justify-content:space-between;align-items:center;gap:6px;border-bottom:1px solid #34465e}
.share-row dt,.share-row dd{border:0}
#shares{display:flex;flex-wrap:wrap;justify-content:flex-end;column-gap:12px;font-variant-numeric:tabular-nums;color:#b9fa57}
#shares>span{white-space:nowrap}
#shares>span:last-child{color:#ff7373}
</style>
)CSS";
inline String pepewPage(const char *title,const char *version) {
  String h=F("<!doctype html><html lang='en'><head><meta charset='utf-8'><meta name='viewport' content='width=device-width,initial-scale=1'><title>");
  h+=title;h+=F("</title>");h+=FPSTR(PEPEW_WEB_STYLE);h+=F("</head><body><main><h1>PEPEW CLOCK</h1><p class='sub'>");h+=version;h+=F("</p>");return h;
}
inline String pepewPageEnd(){return F("<footer>PEPEW Community &middot; Local device access</footer></main></body></html>");}
