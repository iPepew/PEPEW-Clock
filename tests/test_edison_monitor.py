from pathlib import Path
import importlib.util
import math
p=Path(__file__).resolve().parents[1]/'tools/pepew_lan_monitor_v163.py'
spec=importlib.util.spec_from_file_location('monitor',p)
m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m)
assert m.edison_arg('TFT=abc123,clock-v1.6.3')==('TFT',('abc123','clock-v1.6.3'))
data={'found':True,'dataStatus':'fresh','workers':[{'name':'a','hashrate':1230000},{'name':'b','hashrate':700000}]}
assert m.parse_edison(data,'b')=={'edison_status':'ok','edison_mhs':0.7}
assert m.parse_edison(data,'c')['edison_status']=='worker_unavailable'
assert m.parse_edison({'found':False},'b')['edison_status']=='wallet_unavailable'
assert m.parse_edison({**data,'dataStatus':'stale'},'b')['edison_status']=='pool_data_stale'
assert m.parse_edison({'found':True,'workers':[{'name':'b','hashrate':math.inf}]},'b')['edison_status']=='no_rate'
assert m.parse_edison({'found':True,'workers':[{'name':'b','hashrate':None}]},'b')['edison_status']=='no_rate'
print('PASS: Edison public worker selection, units, missing/stale data')
