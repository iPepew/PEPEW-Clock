#!/usr/bin/env python3
"""Host verification: P-256 signature and canonical bytes, no private key on GitHub."""
import json, subprocess, tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parent.parent
import sys
sys.path.insert(0,str(ROOT/'scripts'))
from sign_ota_manifest import canonical
m=json.loads((ROOT/'ota/stable.json').read_text())
assert m['board']=='ESP32S3-N16R8-ILI9341'
assert m['channel']=='stable' and isinstance(m['enabled'], bool)
assert (isinstance(m['version'],str) and len(m['version'].split('.'))==3 and
        all(x.isdigit() for x in m['version'].split('.'))), 'Expected semantic version; signature is verified below'
assert m['size']>100000 and m['url'].startswith('https://github.com/iPepew/PEPEW-Clock/releases/download/') and len(m['sha256'])==64
assert len(bytes.fromhex(m['signature']))>=64
pub=ROOT/'PEPEWMiner/ota_public_key.h'
import re
key=''.join(bytes(item,'utf-8').decode('unicode_escape') for item in re.findall(r'^\s*"(.*)"$',pub.read_text(),re.MULTILINE))
with tempfile.TemporaryDirectory() as d:
    d=Path(d)
    (d/'key.pem').write_text(key)
    (d/'m.txt').write_bytes(canonical(m))
    (d/'s.der').write_bytes(bytes.fromhex(m['signature']))
    ok=subprocess.run(['openssl','dgst','-sha256','-verify',str(d/'key.pem'),'-signature',str(d/'s.der'),str(d/'m.txt')],capture_output=True,text=True)
    assert ok.returncode==0,(ok.stdout,ok.stderr)
    mutations={'version':'0.0.0','enabled':not m['enabled'],'size':m['size']+1,
               'sha256':'0'*64,'url':m['url']+'.bad','board':m['board']+'-bad',
               'channel':m['channel']+'-bad'}
    for field,value in mutations.items():
        corrupted=dict(m);corrupted[field]=value
        (d/'m.txt').write_bytes(canonical(corrupted))
        fail=subprocess.run(['openssl','dgst','-sha256','-verify',str(d/'key.pem'),'-signature',str(d/'s.der'),str(d/'m.txt')],capture_output=True,text=True)
        assert fail.returncode!=0,f'Tampered manifest field {field} unexpectedly verified'
print('P-256 OTA manifest signature verified; tampering rejected')