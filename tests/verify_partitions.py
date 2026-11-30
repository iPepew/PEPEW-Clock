#!/usr/bin/env python3
"""Validate compiled binary ESP-IDF partition table, not only its input CSV."""
import pathlib, struct, sys
files=list(pathlib.Path('dist').glob('*partitions.bin'))
assert len(files)==1,f'Expected one compiled partitions.bin in dist/, got {files}'
data=files[0].read_bytes()
parts={}
for off in range(0,len(data)-32+1,32):
    entry=data[off:off+32]
    if entry[:2]!=b'\xaa\x50':continue
    subtype,typ=entry[3],entry[2]
    start,size=struct.unpack_from('<II',entry,4)
    label=entry[12:28].split(b'\0')[0].decode('ascii')
    parts[label]=(typ,subtype,start,size)
expected={'nvs':(1,2,0x9000,0x5000),
          'otadata':(1,0,0xe000,0x2000),
          'ota_0':(0,0x10,0x10000,0x300000),
          'ota_1':(0,0x11,0x310000,0x300000)}
for k,v in expected.items():assert parts.get(k)==v,f'{k}: expected={v}, got={parts.get(k)}'
assert parts.get('storage')==(1,0x82,0x610000,0x9f0000),parts.get('storage')
print('Compiled ESP32 partition table OK:',parts)