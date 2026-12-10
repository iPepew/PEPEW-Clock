from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools"))
from render_global_network import render
s={"schema":1,"status":"ok","source":"Edison PPLNS","coverage":"tagged active snapshot workers only",
   "sampled_at_utc":"2026-12-10T12:00:00+00:00","activity_window_seconds":900,
   "active_devices":2,"estimated_pool_hps":1420000,"firmware_counts":{"1.6.6":2}}
h,svg=render(s,[])
assert len(h)==1 and h[0]["active_devices"]==2 and "1.420 MH/s" in svg and "15 min" in svg
h2,_=render(dict(s,active_devices=3,firmware_counts={"1.6.6":3}),h)
assert len(h2)==1 and h2[0]["active_devices"]==3
assert "worldwide census" in svg and "physical ESP32" in svg
try: render(dict(s,status="unavailable"),h)
except ValueError: pass
else: raise AssertionError("Invalid snapshot accepted")
print("Global Network rendering and history PASS")
