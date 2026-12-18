import json,sys,subprocess
from pathlib import Path
data=json.loads((Path(__file__).parent/'fixtures'/'pool178.json').read_text())
lines=[];expected=[]
for v in data['vectors']:
    base=v['header76_hex']+v['nonce_header_le_hex']+v['digest_be']
    for key,hit in [('test_target_be','hit_test_target'),('recorded_effective_target_be','hit_recorded_target')]:
        lines.append(base+v[key]);expected.append(v[hit])
    digest=int(v['digest_be'],16)
    for delta in (-1,0,1):
        lines.append(base+format(digest+delta,'064x'));expected.append(delta>=0)
p=subprocess.run([sys.argv[1]],input='\n'.join(lines)+'\n',text=True,check=True,capture_output=True)
assert [x.startswith('hit ') for x in p.stdout.splitlines()]==expected
print('25 archived vector and target boundary checks PASS (offline, no pool submission)')
