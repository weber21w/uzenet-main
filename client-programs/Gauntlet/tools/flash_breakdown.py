"""Attribute the linked flash image, excluding discarded input sections."""
from pathlib import Path
import collections,json,re
ROOT=Path(__file__).resolve().parents[1]
def main():
    source=(ROOT/'default/Gauntlet.map').read_text()
    start=re.search(r'^\.text\s+0x',source,re.M).start()
    stop=re.search(r'^\.data\s+0x',source[start:],re.M).start()+start
    rows=[];pending=''
    for line in source[start:stop].splitlines():
        named=re.match(r'^ (\.[\w.-]+)(?:\s+(.*))?$',line)
        if named:pending=named[1];line=named[2] or ''
        match=re.match(r'^\s*(0x[\da-f]+)\s+(0x[\da-f]+)\s+(.+\.o\)?)\s*$',line)
        if match and pending:
            address,size=int(match[1],16),int(match[2],16)
            if size and address<65536:rows.append(dict(section=pending,address=address,size=size,object=match[3]))
            pending=''
    memory=json.loads((ROOT/'default/memory.json').read_text())
    data=int(re.search(r'^\.data\s+0x[\da-f]+\s+(0x[\da-f]+)',source,re.M)[1],16)
    objects=collections.Counter()
    for row in rows:
        name=re.split(r'[/\\]',row['object'])[-1]
        if '.a(' in name or name.startswith('crt'):name='C runtime/library'
        objects[name]+=row['size']
    objects['RAM initializers']=data
    padding=memory['flash']-sum(objects.values())
    assert 0<=padding<512,(padding,objects)
    report=dict(total=memory['flash'],by_object=dict(objects),padding=padding,sections=rows)
    (ROOT/'build/flash-breakdown.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps({k:v for k,v in report.items() if k!='sections'},indent=2))
if __name__=='__main__':main()
