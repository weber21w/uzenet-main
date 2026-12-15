import asyncio,sys,argparse
from pathlib import Path
parser=argparse.ArgumentParser(description='Check browser reconnect identity, token ownership and cleanup')
parser.add_argument('--uzenet-root',type=Path,required=True)
args=parser.parse_args()
sys.path.insert(0,str(args.uzenet_root.resolve()/'uzenet-browser'))
from browser_rejoin import BrowserRejoin
async def main():
 now=[0];cleaned=[]
 cache=BrowserRejoin(lambda r:cleaned.append(r['device']),clock=lambda:now[0],limit=2)
 a=cache.remember(10,100,{'exp':1000},True,b'test-cert')
 assert len(a['token'])>=40
 try:cache.lookup(a['token'],True);assert False
 except ValueError:pass
 cache.release(a)
 assert cache.lookup(a['token'],False,10) is None
 assert cache.lookup('invalid-token',True) is None
 assert cache.lookup(a['token'],True) is a
 old=a['until'];now[0]=40;cache.claim(a);cache.release(a)
 cache.expire(a['token'],old);assert a['token'] in cache.records
 b=cache.remember(20,200,{},False,b'test-cert-2');cache.release(b)
 assert cache.lookup(b['token'],False,21) is None
 assert cache.lookup(b['token'],False,20) is b
 now[0]=101;cache.expire(a['token']);cache.expire(b['token'])
 assert sorted(cleaned)==[100,200] and not cache.records and not a['blob']
 c=cache.remember(30,300,{},True,b'active');now[0]=1000;cache.expire(c['token'])
 assert cache.records[c['token']] is c
 cache.release(c);now[0]=1061;cache.expire(c['token'])
 print('PASS browser reconnect: active exclusivity, owner/guest isolation, old-timer fences, bounded lifetime and credential cleanup')
asyncio.run(main())
