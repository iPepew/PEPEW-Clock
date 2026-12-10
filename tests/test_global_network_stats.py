import datetime as dt
import json
import pathlib
import sys
sys.path.insert(0,str(pathlib.Path(__file__).resolve().parents[1]/"tools"))
from global_network_stats import aggregate, rate_hps
now=dt.datetime(2026,12,10,tzinfo=dt.timezone.utc)
health={"status":"ok","stale":False,"degraded":False,"activityDataStatus":"live",
        "activityDerivedFromShares":True,"snapshotAgeSeconds":20,"activityWindowSeconds":300}
tag="pepewclock-"+"a"*32+"-v1.6.6"
other="pepewclock-"+"b"*32+"-v1.6.7"
stats={"time":now.timestamp(),"pools":{"hoohashv110-pepew":{"workers":{
 "wallet1."+tag:{"shares":20,"hashrateString":"0.71 MH"},
 "wallet2."+tag:{"shares":30,"hashrateString":"730 KH"},
 "wallet3."+other:{"shares":0,"hashrateString":"1 MH"},
 "wallet4.esp32-v1.6.5":{"shares":2,"hashrateString":"2 MH"}
}}}}
result=aggregate(health,stats,now)
assert result["active_devices"]==1 and result["estimated_pool_hps"]==730000
assert result["firmware_counts"]=={"1.6.6":1}
assert "wallet" not in json.dumps(result) and "a"*32 not in json.dumps(result)
for invalid in (dict(health,stale=True),dict(health,activityDataStatus="mock"),dict(health,snapshotAgeSeconds=1000)):
    try: aggregate(invalid,stats,now)
    except ValueError: pass
    else: raise AssertionError("unreliable snapshot accepted")
assert rate_hps("0.71 MH")==710000
print("Global Network aggregate/privacy fixtures PASS (not live API verification)")
