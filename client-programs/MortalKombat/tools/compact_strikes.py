"""Lossless 16-bit strike steps: 11-bit pose, four-bit half-field duration."""
import re,json,struct

def generate(out):
 source=(out/'strike_assets.h').read_text().split(';',1)[0]
 steps=[tuple(map(int,m)) for m in re.findall(r'\{(\d+),(\d+)\}',source)]
 assert steps and all(p<2048 and 0<t<32 and t%2==0 for p,t in steps)
 words=[p|((t//2)<<11) for p,t in steps]
 assert [(w&2047,(w>>11)*2) for w in words]==steps
 # Retired image space between the measured Sonya sweep and the next live
 # sprite. Keep the table resident without spending program flash on poses.
 address=2203458;limit=2205034
 data=struct.pack('<'+'H'*len(words),*words);rules_address=address+len(data)
 header=(out/'strike_assets.h').read_text()
 def values(name):return list(map(int,re.findall(r'\d+',re.search(name+r'[^=]*=([^;]+)',header)[1])))
 offsets=values('mk_strike_offsets');lengths=values('mk_strike_lengths');recovery=values('mk_strike_recovery')
 assert len(offsets)==len(lengths)==len(recovery)==56
 data+=b''.join(struct.pack('<HBB',a,n,t) for a,n,t in zip(offsets,lengths,recovery))
 assert address+len(data)<=limit
 meta=json.loads((out/'assets.json').read_text())
 for p in meta['combat_poses']:
  a=p['offset'];z=a+(p['width']+4)*p.get('height',84)
  assert z<=address or a>=address+len(data),('strike cache overlaps pose',p)
 h=(out/'recovery_assets.h').read_text().split(';')
 addresses=list(map(int,re.findall(r'\d+',h[0].split('=')[1])))
 lengths=list(map(int,re.findall(r'\d+',h[1].split('=')[1])))
 packed='MK_RECOVERY_DIRECTORY' in (out/'recovery_assets.h').read_text()
 sizes=[n*(4 if i%4<2 else 3) if i%4!=3 else n+32 for i,n in enumerate(lengths)] if packed else [4*n for n in lengths]
 assert all(a+n<=address or a>=address+len(data) for a,n in zip(addresses,sizes))
 if packed:
  directory=int(re.search(r'MK_RECOVERY_DIRECTORY (\d+)UL',(out/'recovery_assets.h').read_text())[1]);assert directory+168<=address or directory>=address+len(data)
 blob=bytearray((out/'MK.DAT').read_bytes());blob[address:address+len(data)]=data
 (out/'MK.DAT').write_bytes(blob)
 (out/'strike_compact.h').write_text(f'#define MK_STRIKE_PACKED {address}UL\n#define MK_STRIKE_RULES {rules_address}UL\n')
