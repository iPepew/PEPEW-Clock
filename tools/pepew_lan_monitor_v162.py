#!/usr/bin/env python3
"""PEPEW LAN Monitor prototype. v1.6.2 candidate. Python 3.9+, Windows/Linux, stdlib only.
Requires a firmware exposing GET /api/v1/metrics on port 8080.
"""
import argparse
import concurrent.futures
import csv
import datetime as dt
import getpass
import ipaddress
import re
import math
import json
from pathlib import Path
import time
import urllib.request

FIELDS = ['schema','device_id','boot_id','firmware','profile','uptime_s','cpu_mhz',
          'local_hps','pool_mhs','hashes','found','submitted','accepted','rejected',
          'accepted_wire_diff_sum','stale','queue_dropped','queue_depth','ack_timeouts',
          'unmatched_acks','abandoned','inflight','ack_count','ack_latency_sum_ms',
          'wire_diff','gap_ms','pace','rssi_dbm','heap_free','heap_min','psram_free',
          'max_alloc','reconnects','notify_clean','notify_keep','reset_reason','pool_connected',
          'mode','rejected_wire_diff_sum','wifi_reconnects','active','authorized','matrix_ms',
          'matrix_count','tx_failures','last_job_ms','last_hash_ms','mining_stack_free','pool_window_ms']
COLUMNS = ['utc','name','ip','status','error'] + FIELDS + ['accepted_per_min','rejected_per_min','window_local_hps','window_pool_mhs','window_ack_mean_ms','found_per_min','submitted_per_min','stale_per_min','queue_dropped_per_min','timeouts_per_min','reconnects_delta','accepted_found_pct','reject_pct','normalized_ratio']
LIMIT = 65536


def utc():
    return dt.datetime.now(dt.timezone.utc).isoformat(timespec='milliseconds')


def valid_ip(value):
    try:
        address = ipaddress.IPv4Address(value)
        if not (address in ipaddress.IPv4Network('10.0.0.0/8') or address in ipaddress.IPv4Network('172.16.0.0/12') or address in ipaddress.IPv4Network('192.168.0.0/16')):
            raise ValueError('private LAN IPv4 required')
        return str(address)
    except ValueError as exc:
        raise argparse.ArgumentTypeError('Enter a private LAN IPv4 (e.g. 192.168.1.101)') from exc


class NoRedirect(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, req, fp, code, msg, headers, newurl):
        return None


def fetch(name, ip, port, timeout, token):
    stamp = utc()
    try:
        opener = urllib.request.build_opener(urllib.request.ProxyHandler({}), NoRedirect())
        headers = {'Accept':'application/json'}
        if token:
            headers['Authorization'] = 'Bearer ' + token
        req = urllib.request.Request(f'http://{ip}:{port}/api/v1/metrics', headers=headers)
        with opener.open(req, timeout=timeout) as response:
            raw = response.read(LIMIT+1)
        if len(raw) > LIMIT:
            raise ValueError('response exceeds 64 KiB')
        data = json.loads(raw, parse_constant=lambda value: (_ for _ in ()).throw(ValueError('non-finite JSON value')))
        if not isinstance(data, dict) or data.get('schema') != 1:
            raise ValueError('expected JSON object with schema=1')
        for field in ('device_id','boot_id','uptime_s'):
            if field not in data:
                raise ValueError('missing field: '+field)
        if not isinstance(data['device_id'], str) or not isinstance(data['boot_id'], str):
            raise ValueError('invalid device or boot ID')
        if type(data['uptime_s']) not in (int,float) or not math.isfinite(data['uptime_s']) or data['uptime_s'] < 0:
            raise ValueError('invalid uptime')
        # Reject nested/unexpected values from CSV; original response is retained in JSONL.
        return {'utc': stamp, 'name':name,'ip':ip,'status':'ok','error':'','metrics':data}
    except Exception as exc:
        return {'utc':stamp,'name':name,'ip':ip,'status':'error','error':f'{type(exc).__name__}: {exc}','metrics':{}}


def delta(current, previous, key):
    a,b=current.get(key),previous.get(key)
    if type(a) not in (int,float) or type(b) not in (int,float) or not math.isfinite(a) or not math.isfinite(b) or a < b:
        return None
    return a-b


def derived(current, previous):
    if not previous or current.get('boot_id') != previous.get('boot_id') or current.get('device_id') != previous.get('device_id'):
        return {}
    seconds=delta(current,previous,'uptime_s')
    if not seconds:
        return {}
    out={}
    for key,name,scale in [('accepted','accepted_per_min',60),('rejected','rejected_per_min',60),('hashes','window_local_hps',1),('accepted_wire_diff_sum','window_pool_mhs',65536/1e6)]:
        d=delta(current,previous,key)
        if d is not None:
            out[name]=round(d*scale/seconds,5)
    n=delta(current,previous,'ack_count'); ms=delta(current,previous,'ack_latency_sum_ms')
    if n and ms is not None:
        out['window_ack_mean_ms']=round(ms/n,3)
    for key,name in [('found','found_per_min'),('submitted','submitted_per_min'),('stale','stale_per_min'),('queue_dropped','queue_dropped_per_min'),('ack_timeouts','timeouts_per_min')]:
        d=delta(current,previous,key)
        if d is not None: out[name]=round(d*60/seconds,5)
    a=delta(current,previous,'accepted'); r=delta(current,previous,'rejected'); f=delta(current,previous,'found')
    if f and a is not None: out['accepted_found_pct']=round(100*a/f,3)
    if a is not None and r is not None and a+r: out['reject_pct']=round(100*r/(a+r),3)
    connections=delta(current,previous,'reconnects')
    if connections is not None: out['reconnects_delta']=connections
    if out.get('window_local_hps',0)>0 and 'window_pool_mhs' in out:
        out['normalized_ratio']=round(out['window_pool_mhs']*1e6/65535/out['window_local_hps'],5)
    return out


def device_arg(value):
    name,sep,ip=value.partition('=')
    if not sep or not re.fullmatch(r'[A-Za-z0-9_-]{1,32}',name):
        raise argparse.ArgumentTypeError('Expected NAME=192.168.1.101 (ASCII letters, digits, _ or -)')
    return name,valid_ip(ip)


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--tft',type=valid_ip)
    p.add_argument('--headless',type=valid_ip)
    p.add_argument('--device',type=device_arg,action='append',default=[],help='NAME=LAN_IP; repeat for additional boards')
    p.add_argument('--port',type=int,default=8080)
    p.add_argument('--interval',type=float,default=10)
    p.add_argument('--timeout',type=float,default=3)
    p.add_argument('--output',type=Path,default=Path(__file__).resolve().parent/'pepew_logs')
    p.add_argument('--auth',action='store_true',help='compatibility flag; tokens are always requested and not stored')
    p.add_argument('--once',action='store_true',help='take one sample and exit')
    args=p.parse_args()
    pairs=([('TFT',args.tft)] if args.tft else [])+([('HEADLESS',args.headless)] if args.headless else [])+args.device
    devices=dict(pairs)
    if not 1<=len(pairs)<=50 or len(devices)!=len(pairs) or len(set(devices.values()))!=len(devices) or not 1<=args.port<=65535 or not 0<args.timeout<=30 or not 1<=args.interval<=86400:
        p.error('1..50 distinct names/IPs, valid port, interval 1..86400 and timeout >0..30 required')
    if len({n.casefold() for n in devices})!=len(devices): p.error('Names must be distinct ignoring case')
    tokens={}
    for name in devices:
        token=getpass.getpass(f'{name} API token: ')
        if not re.fullmatch(r'[A-Za-z0-9_.-]{32,64}',token): p.error('Token must match firmware format (32..64 characters)')
        tokens[name]=token
    args.output.mkdir(parents=True,exist_ok=True)
    prev={}
    print(f'PEPEW LAN Monitor | logs: {args.output} | Ctrl+C to stop',flush=True)
    with concurrent.futures.ThreadPoolExecutor(max_workers=min(len(devices),16)) as pool:
        try:
            while True:
                start=time.monotonic()
                tasks=[pool.submit(fetch,n,ip,args.port,args.timeout,tokens[n]) for n,ip in devices.items()]
                for task in tasks:
                    record=task.result(); name=record['name']; data=record['metrics']
                    extra=derived(data,prev.get(name)) if record['status']=='ok' else {}
                    if record['status']=='ok':
                        # Repeated cached samples have zero delta; retain the earlier point.
                        if prev.get(name,{}).get('boot_id')!=data['boot_id'] or prev.get(name,{}).get('device_id')!=data['device_id'] or prev.get(name,{}).get('uptime_s')!=data['uptime_s']:
                            prev[name]=data
                    record['derived']=extra
                    day=record['utc'][:10]
                    jf=args.output/f'{day}_{name}.jsonl'; cf=args.output/f'{day}_{name}_v162.csv'
                    with jf.open('a',encoding='utf-8') as f: f.write(json.dumps(record,ensure_ascii=False)+'\n')
                    needs_header=not cf.exists() or cf.stat().st_size==0
                    row={k:record[k] for k in ('utc','name','ip','status','error')}
                    row.update({k:data.get(k) for k in FIELDS if not isinstance(data.get(k),(dict,list))}); row.update(extra)
                    with cf.open('a',encoding='utf-8',newline='') as f:
                        writer=csv.DictWriter(f,fieldnames=COLUMNS)
                        if needs_header: writer.writeheader()
                        writer.writerow(row)
                    if record['status']=='ok':
                        print(f"{record['utc']} {name:8} local={data.get('local_hps','?')} H/s pool={data.get('pool_mhs','?')} MH/s A={data.get('accepted','?')} R={data.get('rejected','?')} A/min={extra.get('accepted_per_min','?')}",flush=True)
                    else: print(f"{record['utc']} {name:8} ERROR {record['error']}",flush=True)
                if args.once: break
                time.sleep(max(0,args.interval-(time.monotonic()-start)))
        except KeyboardInterrupt:
            print('\nStopped. Logs saved.',flush=True)

if __name__=='__main__':
    main()
