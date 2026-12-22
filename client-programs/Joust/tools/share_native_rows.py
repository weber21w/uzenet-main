"""Losslessly share sprite rows across banks while keeping byte row indices."""
import random,re

BANKS=('JoustUzeboxTileBankActors','JoustUzeboxTileBankRidersEggs','JoustUzeboxTileBankLargeEffects','JoustUzeboxTileBankHud')

def share_partition_pairs(header):
    """Byte indices into overlapping bank windows of identical mask pairs."""
    definitions=[];sources=[];membership={}
    for bank,name in enumerate(BANKS):
        m=re.search(r'static const unsigned char '+name+r'Partitions\[\][^{]*\{([^}]+)\};',header)
        data=bytes(int(x) for x in m[1].split(','));pairs=[data[i:i+2] for i in range(0,len(data),2)]
        definitions.append(m[0]);sources.append(pairs)
        for pair in pairs:membership[pair]=membership.get(pair,0)|(1<<bank)
    groups={mask:sorted(p for p,m in membership.items() if m==mask) for mask in sorted(set(membership.values()))}
    order=list(groups);rng=random.Random(7800)
    for _ in range(100000):
        pairs=[p for mask in order for p in groups[mask]];positions={p:i for i,p in enumerate(pairs)}
        windows=[(min(positions[p] for p in source),max(positions[p] for p in source)) for source in sources]
        if all(hi-lo<256 for lo,hi in windows):break
        rng.shuffle(order)
    else:raise ValueError('No byte-index partition dictionary windows')
    prefix='static const unsigned char JoustSharedPartitionPairs[] PROGMEM={'+','.join(str(v) for pair in pairs for v in pair)+'};\n'
    for bank,name in enumerate(BANKS):
        lo,hi=windows[bank];indices=[positions[p]-lo for p in sources[bank]]
        assert [pairs[lo+i] for i in indices]==sources[bank]
        replacement=f'static const struct {{const unsigned char *pairs;unsigned char indices[{len(indices)}];}} {name}PartitionData PROGMEM={{JoustSharedPartitionPairs+{lo*2},{{'+','.join(map(str,indices))+'}};\n'
        replacement+=f'#define {name}Partitions ((const unsigned char *)&{name}PartitionData)'
        header=header.replace(definitions[bank],replacement)
    saved=sum(len(s)*2 for s in sources)-len(pairs)*2-sum(map(len,sources))-8
    print(f'Partition pair sharing saves {saved} flash bytes; {len(pairs)} pairs, windows {[hi-lo+1 for lo,hi in windows]}')
    return prefix+header

def share(header):
    definitions={};bank_rows=[];membership={}
    for bank,name in enumerate(BANKS):
        match=re.search(r'static const unsigned char '+name+r'\[\][^{]*\{(.*?)\};',header,re.S)
        data=bytes(int(x,16) for x in re.findall(r'0x([0-9a-fA-F]+)',match[1]))
        rows=[data[i:i+4] for i in range(0,len(data),4)]
        bank_rows.append(rows);definitions[name]=match[0]
        for row in rows:membership[row]=membership.get(row,0)|(1<<bank)
    groups={mask:sorted(row for row,m in membership.items() if m==mask) for mask in sorted(set(membership.values()))}
    order=list(groups);rng=random.Random(7800)
    def layout(order):
        rows=[row for mask in order for row in groups[mask]]
        positions={row:i for i,row in enumerate(rows)}
        windows=[(min(positions[r] for r in source),max(positions[r] for r in source)) for source in bank_rows]
        return rows,positions,windows
    # Only dictionary membership groups move; within each group sorting is fixed.
    for _ in range(100000):
        rows,positions,windows=layout(order)
        if all(hi-lo<256 for lo,hi in windows):break
        rng.shuffle(order)
    else:raise ValueError('No byte-index dictionary window layout found')
    prefix='static const unsigned char JoustSharedRows[] PROGMEM={'+','.join(str(b) for row in rows for b in row)+'};\n'
    masks=[sum((((row[x//2]>>(4*(x&1)))&15)!=15)<<x for x in range(8)) for row in rows]
    prefix+='static const unsigned char JoustSharedOpacity[] PROGMEM={'+','.join(map(str,masks))+'};\n'
    for bank,name in enumerate(BANKS):
        lo,hi=windows[bank]
        row_match=re.search(r'(const unsigned char '+name+r'Rows\[\][^{]*\{)(.*?)(\};)',header,re.S)
        old_map=[int(v) for v in row_match[2].split(',') if v.strip()]
        new_map=[positions[bank_rows[bank][i]]-lo for i in old_map]
        assert all(0<=i<256 for i in new_map)
        assert [rows[lo+i] for i in new_map]==[bank_rows[bank][i] for i in old_map]
        header=header.replace(row_match[0],row_match[1]+','.join(map(str,new_map))+row_match[3])
        header=header.replace(definitions[name],f'#define {name} (JoustSharedRows+{lo*4})')
        header=re.sub(r'const unsigned char '+name+r'Coverage\[\][^{]*\{.*?\};',f'#define {name}Coverage (JoustSharedOpacity+{lo})',header,flags=re.S)
    savings=(sum(map(len,bank_rows))-len(rows))*5
    print(f'Cross-bank row sharing saves {savings} flash bytes; {len(rows)} global rows, bank spans {[hi-lo+1 for lo,hi in windows]}')
    return prefix+header

if __name__=='__main__':
    import sys
    from pathlib import Path
    share(Path(sys.argv[1]).read_text())
