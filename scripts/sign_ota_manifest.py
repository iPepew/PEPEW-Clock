#!/usr/bin/env python3
"""Sign an OTA release manifest with a PRIVATE P-256 key kept OFF GitHub.

Usage:
  python scripts/sign_ota_manifest.py --key C:/secure/ota-signing-private.pem \
    --bin PEPEWMiner.ino.bin --version 1.4.8 \
    --url https://github.com/iPepew/PEPEW-Clock/releases/download/v1.4.8/PEPEW-Clock-ESP32S3.bin \
    --output ota/stable.json
Dependencies: Python3, OpenSSL CLI. Never commit the private key.
"""
import argparse, hashlib, json, pathlib, subprocess, tempfile

BOARD='ESP32S3-N16R8-ILI9341'
CHANNEL='stable'
PREFIX='https://github.com/iPepew/PEPEW-Clock/releases/download/'

def canonical(m):
    return ('PEPEW-CLOCK-OTA-V1\n'+m['board']+'\n'+m['channel']+'\n'+
            m['version']+'\n'+str(m['size'])+'\n'+m['sha256']+'\n'+m['url']+'\n'+
            ('true' if m['enabled'] else 'false')+'\n').encode('utf-8')

def sign(m,key):
    with tempfile.TemporaryDirectory() as directory:
        inp=pathlib.Path(directory)/'canonical.txt';out=pathlib.Path(directory)/'signature.der'
        inp.write_bytes(canonical(m))
        subprocess.run(['openssl','dgst','-sha256','-sign',str(key),'-out',str(out),str(inp)],check=True)
        m['signature']=out.read_bytes().hex()
    return m

def main():
    p=argparse.ArgumentParser()
    p.add_argument('--key',required=True,type=pathlib.Path)
    p.add_argument('--bin',type=pathlib.Path)
    p.add_argument('--version',required=True)
    p.add_argument('--url',default='')
    p.add_argument('--disabled',action='store_true')
    p.add_argument('--output',required=True,type=pathlib.Path)
    a=p.parse_args()
    parts=a.version.split('.')
    if len(parts)!=3 or not all(x.isdigit() and len(x)<=5 for x in parts):p.error('version must be numeric X.Y.Z')
    if a.disabled:
        if a.bin or a.url:p.error('disabled manifest must not contain a binary or URL')
        size=0;sha=''
    else:
        if not a.bin or not a.bin.exists():p.error('--bin is required')
        if not a.url.startswith(PREFIX) or not a.url.endswith('.bin') or '@' in a.url or '?' in a.url:
            p.error('invalid release asset URL')
        data=a.bin.read_bytes()
        size=len(data);sha=hashlib.sha256(data).hexdigest()
        if size<100000 or size>0x300000:p.error('binary does not fit 3MB OTA slot')
    manifest={'schema':1,'board':BOARD,'channel':CHANNEL,'enabled':not a.disabled,
              'version':a.version,'size':size,'sha256':sha,'url':a.url}
    sign(manifest,a.key)
    a.output.parent.mkdir(parents=True,exist_ok=True)
    a.output.write_text(json.dumps(manifest,indent=2,ensure_ascii=False)+'\n',encoding='utf-8')
    print('Signed:',a.output,'version:',a.version,'enabled:',manifest['enabled'])

if __name__=='__main__':main()