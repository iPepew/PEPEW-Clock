#!/usr/bin/env python3
"""Render aggregate-only daily statistics into JSON history and a static SVG."""
import argparse, datetime as dt, html, json, math, pathlib

def render(sample, history):
    if sample.get("status")!="ok":
        raise ValueError("No valid fresh sample")
    count=sample["active_devices"];rate=sample["estimated_pool_hps"];stamp=sample["sampled_at_utc"]
    if type(count)!=int or not 0<=count<=10000000 or type(rate) not in (int,float) or not math.isfinite(rate) or rate<0:
        raise ValueError("Invalid aggregate")
    when=dt.datetime.fromisoformat(stamp)
    if when.tzinfo is None: raise ValueError("Missing time zone")
    day=when.astimezone(dt.timezone.utc).date().isoformat()
    point={"date_utc":day,"active_devices":count,"estimated_pool_hps":rate}
    # History is one record per UTC date, at most one year.
    days={x["date_utc"]:x for x in history if isinstance(x,dict) and set(x)==set(point)}
    days[day]=point
    history=[days[k] for k in sorted(days)[-366:]]
    rate_text=f"{rate/1e6:,.3f} MH/s" if rate>=1e6 else f"{rate/1000:,.2f} KH/s" if rate>=1000 else f"{rate:.1f} H/s"
    window=float(sample["activity_window_seconds"])
    if not 0<window<=86400: raise ValueError("Invalid activity window")
    timestamp=html.escape(when.astimezone(dt.timezone.utc).strftime("%Y-%m-%d %H:%M UTC"))
    versions=sample["firmware_counts"]
    if not isinstance(versions,dict) or any(not isinstance(v,str) or type(n)!=int or n<0 for v,n in versions.items()) or sum(versions.values())!=count:
        raise ValueError("Invalid version distribution")
    version_text=html.escape(", ".join(f"v{v}: {n}" for v,n in sorted(versions.items(),reverse=True)[:4]) or "No tagged active devices")
    svg=f'''<svg xmlns="http://www.w3.org/2000/svg" width="680" height="236" viewBox="0 0 680 236">
<rect width="680" height="236" rx="15" fill="#172438"/>
<text x="24" y="34" fill="#b9fa57" font-family="Arial,sans-serif" font-size="22" font-weight="bold">PEPEW CLOCK · Global Network</text>
<text x="24" y="58" fill="#b6c8d9" font-family="Arial,sans-serif" font-size="12">Edison PPLNS · voluntary tagged workers · daily snapshot</text>
<rect x="24" y="76" width="304" height="80" rx="10" fill="#101b2b"/><rect x="352" y="76" width="304" height="80" rx="10" fill="#101b2b"/>
<g font-family="Arial,sans-serif"><g fill="#b6c8d9" font-size="13"><text x="38" y="99">Active in pool snapshot</text><text x="366" y="99">Estimated pool hashrate</text></g><g fill="#b9fa57" font-weight="bold" font-size="27"><text x="38" y="136">{count:,}</text><text x="366" y="136">{rate_text}</text></g>
<text x="24" y="178" fill="#edf4ff" font-size="13">{version_text}</text>
<text x="24" y="201" fill="#b6c8d9" font-size="12">Snapshot: {timestamp} · activity window {window/60:g} min</text>
<text x="24" y="220" fill="#b6c8d9" font-size="12">Not a worldwide census or physical ESP32 hashrate.</text></g></svg>'''
    return history,svg+"\n"

def main():
    p=argparse.ArgumentParser();p.add_argument("sample",type=pathlib.Path);p.add_argument("directory",type=pathlib.Path);a=p.parse_args()
    sample=json.loads(a.sample.read_text());a.directory.mkdir(parents=True,exist_ok=True)
    hist=a.directory/"history.json";previous=json.loads(hist.read_text()) if hist.exists() else []
    history,svg=render(sample,previous)
    # Explicit field allowlist; no raw pool data persisted.
    keys=("schema","status","source","coverage","sampled_at_utc","activity_window_seconds","active_devices","estimated_pool_hps","firmware_counts")
    (a.directory/"network-stats.json").write_text(json.dumps({k:sample[k] for k in keys},indent=2)+"\n")
    hist.write_text(json.dumps(history,indent=2)+"\n")
    (a.directory/"network-stats.svg").write_text(svg)
if __name__=="__main__":main()
