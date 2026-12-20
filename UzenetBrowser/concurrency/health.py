#!/usr/bin/env python3
"""Exercise four independent real Chromium sessions under a service cgroup."""
from pathlib import Path
import argparse,concurrent.futures,http.server,json,sys,threading,time

def main():
    parser=argparse.ArgumentParser();parser.add_argument('--server',type=Path,required=True)
    args=parser.parse_args();sys.path.insert(0,str(args.server))
    from backends import ChromiumBackend
    from server import Service
    import protocol as p
    class Fixture(http.server.BaseHTTPRequestHandler):
        def log_message(self,*_):pass
        def do_GET(self):
            key=self.path.strip('/')
            body=(f'<title>Account {key}</title><form><input name="value" value="{key}"><button>Save</button></form>').encode()
            self.send_response(200);self.send_header('Content-Length',str(len(body)));self.end_headers();self.wfile.write(body)
    listener=http.server.ThreadingHTTPServer(('127.0.0.1',0),Fixture)
    thread=threading.Thread(target=listener.serve_forever,daemon=True);thread.start()
    service=Service(lambda:ChromiumBackend(allow_loopback=True),max_sessions=4)
    mac=bytes((2,0,0,0,0,1));tokens={}
    try:
        for uid in range(1,5):
            reply=service.handle(uid,p.HEADER.pack(2,p.HELLO,1,0)+mac)
            _,kind,_,token=p.HEADER.unpack_from(reply);assert kind==p.SESSION and token
            tokens[uid]=token
        assert len(set(tokens.values()))==4
        assert p.HEADER.unpack_from(service.handle(5,p.HEADER.pack(2,p.HELLO,1,0)+mac))[1]==p.ERROR
        deadline=time.monotonic()+45
        while any(s.future for s in service.sessions.values()):
            service.tick();assert time.monotonic()<deadline;time.sleep(.02)
        for uid in range(1,5):service.sessions[(uid,mac)].start('load',f'http://127.0.0.1:{listener.server_port}/{uid}')
        while any(s.future for s in service.sessions.values()):
            service.tick();assert time.monotonic()<deadline;time.sleep(.02)
        for uid in range(1,5):
            session=service.sessions[(uid,mac)]
            assert session.document['title']==f'Account {uid}',session.status
            item=next(x for x in session.document['blocks'] if x['kind']=='input')
            session.start('edit',(item,f'private-{uid}',False))
        while any(s.future for s in service.sessions.values()):
            service.tick();assert time.monotonic()<deadline;time.sleep(.02)
        for uid in range(1,5):
            session=service.sessions[(uid,mac)]
            assert next(x for x in session.document['blocks'] if x['kind']=='input')['value']==f'private-{uid}'
            bad=service.handle(uid,p.HEADER.pack(2,p.POLL,2,tokens[uid%4+1])+bytes(3))
            assert p.HEADER.unpack_from(bad)[1]==p.ERROR
        memory=None
        try:
            group=next(line.split(':',2)[2] for line in Path('/proc/self/cgroup').read_text().splitlines() if line.startswith('0:'))
            memory=int((Path('/sys/fs/cgroup')/group.lstrip('/')/'memory.current').read_text())
        except (OSError,StopIteration):pass
        print(json.dumps({'passed':True,'parallel_accounts':4,'distinct_sessions':True,'private_form_values':True,'cross_account_tokens_rejected':True,'memory_bytes':memory}),flush=True)
    finally:service.close();listener.shutdown();listener.server_close();thread.join()

if __name__=='__main__':main()
