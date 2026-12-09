#!/usr/bin/env python3
"""Root/operator CLI: inspect health or filter metadata without loading whole logs."""
import argparse
import json
from pathlib import Path
import time
from collector import config

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--config',default='/etc/uzenet/audit.json')
    parser.add_argument('command',choices=['status','export'])
    parser.add_argument('--user-id',type=int)
    parser.add_argument('--ip')
    parser.add_argument('--connection-id')
    args=parser.parse_args();settings=config(args.config)
    if args.command=='status':
        value=json.loads(Path(settings['status']).read_text())
        value['stale']=time.time_ns()-value.get('time_ns',0)>10_000_000_000
        print(json.dumps(value,indent=2));return
    for path in sorted(Path(settings['storage_directory']).glob('audit-*.jsonl')):
        if path.is_symlink():continue
        with path.open() as stream:
            for line in stream:
                try:item=json.loads(line)
                except ValueError:continue # Interrupted disk write: preserve other records.
                if args.user_id is not None and item.get('user_id')!=args.user_id:continue
                if args.ip is not None and item.get('ip')!=args.ip:continue
                if args.connection_id is not None and item.get('connection_id')!=args.connection_id:continue
                print(json.dumps(item,separators=(',',':')))
if __name__=='__main__':main()
