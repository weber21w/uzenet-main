"""Allocate only explicitly released byte spans; preserve holes on rebuild."""
def merge(spans):
 result=[]
 for a,z in sorted(spans):
  if a>=z:continue
  if result and a<=result[-1][1]:result[-1][1]=max(z,result[-1][1])
  else:result.append([a,z])
 return result

def allocate(data,free,raw,within=None):
 choices=[s for s in free if s[1]-s[0]>=len(raw) and (within is None or within[0]<=s[0] and s[0]+len(raw)<=within[1])]
 span=min(choices,key=lambda s:s[1]-s[0],default=None)
 assert span is not None,('No proven free span',len(raw),sum(z-a for a,z in free))
 a=span[0];span[0]+=len(raw);data[a:a+len(raw)]=raw;return a

def record(meta,free):
 free=merge(free);limit=meta['packed_base_region'][1]
 meta.update(packed_free_spans=free,packed_unused_bytes=sum(z-a for a,z in free),packed_free_start=next((a for a,z in free if z==limit),limit))
