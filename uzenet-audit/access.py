#!/usr/bin/env python3
"""Copy sanitized Caddy access metadata out of journald without touching requests."""
import json
import subprocess
import sys
import threading
import time
sys.path.insert(0,'/opt/uzenet/uzenet-api')
import audit_client as audit

process=subprocess.Popen(['journalctl','--follow','--lines=0','--unit=caddy','--output=cat'],stdout=subprocess.PIPE,text=True)
def heartbeat():
    while process.poll() is None:
        audit.emit('audit.access_heartbeat',component='caddy')
        time.sleep(5)
threading.Thread(target=heartbeat,daemon=True).start()
try:
    for line in process.stdout:
        try:
            value=json.loads(line)
            if not value.get('logger','').startswith('http.log.access'):continue
            request=value.get('request',{})
            audit.emit('http.access',component='caddy',request_id=audit.new_id(),
                       ip=request.get('client_ip',request.get('remote_ip','')),
                       port=int(request.get('remote_port',0)),method=request.get('method',''),
                       route=request.get('uri','').split('?')[0],status=value.get('status',0),
                       duration_ms=int(value.get('duration',0)*1000),bytes_out=value.get('size',0))
        except (ValueError,TypeError,AttributeError):continue
finally:
    process.terminate()
raise SystemExit('Caddy journal reader stopped')
