#!/usr/bin/env python3
"""Decode Megatris AI population-trainer EEPROM schema v5.

Accepts a raw 2048-byte EEPROM dump or an Intel-HEX .eep file.
"""
from pathlib import Path
import argparse, json, struct

BEST_SLOTS=(0x600,0x700)
POP_BASE=0x0000
POP_SIZE=8
POP_SLOT_BYTES=0xB0
STATE_BASE=0x580
VERSION=5
MAGIC=b'MTGN'
POP_MAGIC=b'MTPG'
STATE_MAGIC=b'MTPS'
GENE_NAMES=[
    'build_holes',
    'build_aggregate',
    'build_bumpiness',
    'build_height_range',
    'build_cliff',
    'build_tower',
    'build_maxheight',
    'build_height_sq',
    'build_landing',
    'build_sz_fit',
    'build_known_fit',
    'balanced_holes',
    'balanced_aggregate',
    'balanced_bumpiness',
    'balanced_height_range',
    'balanced_cliff',
    'balanced_tower',
    'balanced_maxheight',
    'balanced_height_sq',
    'balanced_landing',
    'balanced_sz_fit',
    'balanced_known_fit',
    'survive_holes',
    'survive_aggregate',
    'survive_bumpiness',
    'survive_height_range',
    'survive_cliff',
    'survive_tower',
    'survive_maxheight',
    'survive_height_sq',
    'survive_landing',
    'survive_sz_fit',
    'survive_known_fit',
    'danger',
    'build_well_depth',
    'build_well3_bonus',
    'build_future_i',
    'build_edge_bonus',
    'build_center_penalty',
    'build_multi_well_penalty',
    'build_no_well_penalty',
    'balanced_well_depth',
    'balanced_future_i',
    'balanced_edge_bonus',
    'balanced_multi_well_penalty',
    'survive_deep_well_penalty',
    'survive_multi_well_penalty',
    'build_outgoing',
    'balanced_outgoing',
    'survive_outgoing',
    'build_cancel',
    'balanced_cancel',
    'survive_cancel',
    'build_b2b',
    'balanced_b2b',
    'survive_b2b',
    'build_break_b2b',
    'balanced_break_b2b',
    'build_pending',
    'balanced_pending',
    'survive_pending',
    'tail_safe',
    'tail_unsafe',
    'hold_safe',
    'both_safe',
    'build_i_well',
    'build_clear1',
    'build_clear2',
    'build_clear3',
    'build_clear4',
    'balanced_clear1',
    'balanced_clear2',
    'balanced_clear3',
    'balanced_clear4',
    'survive_clear1',
    'survive_clear2',
    'survive_clear3',
    'survive_clear4'
]
GENE_COUNT=len(GENE_NAMES)
BEST_GENE_OFF=24
BEST_CRC_OFF=BEST_GENE_OFF+GENE_COUNT*2
POP_GENE_OFF=8
POP_CRC_OFF=POP_GENE_OFF+GENE_COUNT*2
STATE_CRC_OFF=24


def crc_byte(crc,v):
    crc ^= v<<8
    for _ in range(8):
        crc=((crc<<1)^0x1021)&0xffff if crc&0x8000 else (crc<<1)&0xffff
    return crc


def crc16(data):
    c=0xffff
    for b in data:c=crc_byte(c,b)
    return c


def intel_hex(data):
    mem=bytearray([0xff]*2048)
    upper=0
    for line in data.decode('ascii','strict').splitlines():
        line=line.strip()
        if not line or not line.startswith(':'):continue
        raw=bytes.fromhex(line[1:])
        n,addr,typ=raw[0],(raw[1]<<8)|raw[2],raw[3]
        payload=raw[4:4+n]
        if typ==0:
            a=upper+addr
            for i,b in enumerate(payload):
                if 0<=a+i<len(mem):mem[a+i]=b
        elif typ==4 and n==2:
            upper=((payload[0]<<8)|payload[1])<<16
        elif typ==1:break
    return bytes(mem)


def load(path):
    b=Path(path).read_bytes()
    if b.lstrip().startswith(b':'):return intel_hex(b)
    if len(b)<2048:b=b+b'\xff'*(2048-len(b))
    return b[:2048]


def genes_from(buf,off):
    return list(struct.unpack_from('<'+'h'*GENE_COUNT,buf,off))


def decode_best(e,base):
    r=e[base:base+256]
    if len(r)<BEST_CRC_OFF+2 or r[:4]!=MAGIC or r[4]!=VERSION or r[5]!=GENE_COUNT:return None
    stored=struct.unpack_from('<H',r,BEST_CRC_OFF)[0]
    calc=crc16(r[:BEST_CRC_OFF])
    if stored!=calc:return None
    genes=genes_from(r,BEST_GENE_OFF)
    return {
      'slot':hex(base),'generation':struct.unpack_from('<I',r,8)[0],
      'replacements':struct.unpack_from('<I',r,12)[0],
      'rng_state':struct.unpack_from('<I',r,16)[0],
      'source_population_index':r[6],
      'parent_a':r[20],'parent_b':r[21],
      'mutation_a':r[22],'mutation_b':r[23],
      'genes':genes,'crc16':stored,
    }


def decode_population_slot(e,index):
    base=POP_BASE+index*POP_SLOT_BYTES
    r=e[base:base+POP_SLOT_BYTES]
    if len(r)<POP_CRC_OFF+2 or r[:4]!=POP_MAGIC or r[4]!=VERSION or r[5]!=GENE_COUNT or r[6]!=index:return None
    stored=struct.unpack_from('<H',r,POP_CRC_OFF)[0]
    if crc16(r[:POP_CRC_OFF])!=stored:return None
    return {'index':index,'address':hex(base),'genes':genes_from(r,POP_GENE_OFF),'crc16':stored}


def decode_state(e):
    r=e[STATE_BASE:STATE_BASE+32]
    if len(r)<STATE_CRC_OFF+2 or r[:4]!=STATE_MAGIC or r[4]!=VERSION or r[5]!=POP_SIZE:return None
    stored=struct.unpack_from('<H',r,STATE_CRC_OFF)[0]
    if crc16(r[:STATE_CRC_OFF])!=stored:return None
    return {
      'generation':struct.unpack_from('<I',r,8)[0],
      'replacements':struct.unpack_from('<I',r,12)[0],
      'rng_state':struct.unpack_from('<I',r,16)[0],
      'last_replaced_index':r[6],
      'last_best_source':r[7],
      'parent_a':r[20],'parent_b':r[21],
      'mutation_a':r[22],'mutation_b':r[23],
      'crc16':stored,
    }


def best_key(x):
    return (x['generation'],x['replacements'])


def mutation_name(v):
    return GENE_NAMES[v] if 0<=v<GENE_COUNT else None


def named(g):
    return dict(zip(GENE_NAMES,g))


def print_genes(genes,prefix='  '):
    for i,(name,val) in enumerate(zip(GENE_NAMES,genes)):
        print(f"{prefix}{i:2d} {name:30s} {val:6d}")


def main():
    ap=argparse.ArgumentParser()
    ap.add_argument('eeprom')
    ap.add_argument('--json',action='store_true')
    ap.add_argument('--population',action='store_true',help='print all valid population genomes')
    args=ap.parse_args()
    e=load(args.eeprom)
    bests=[x for x in (decode_best(e,b) for b in BEST_SLOTS) if x]
    state=decode_state(e)
    population=[decode_population_slot(e,i) for i in range(POP_SIZE)]
    valid_population=[x for x in population if x]
    if not bests:
        raise SystemExit('No valid Megatris population-trainer best-ever record found at 0x600/0x700')
    best=max(bests,key=best_key)
    best['named_genes']=named(best['genes'])
    for p in valid_population:p['named_genes']=named(p['genes'])
    if args.json:
        print(json.dumps({'best':best,'state':state,'population':population},indent=2));return

    print(f"Best slot: {best['slot']}  generation: {best['generation']}  replacements: {best['replacements']}")
    print(f"Source population index: {best['source_population_index']}  RNG state: 0x{best['rng_state']:08x}  CRC16: 0x{best['crc16']:04x}")
    pa,pb=best['parent_a'],best['parent_b']
    ma,mb=best['mutation_a'],best['mutation_b']
    print(f"Parents: {pa}/{pb}  mutations: {ma} ({mutation_name(ma)}) / {mb} ({mutation_name(mb)})")
    if state:
        print(f"Trainer state: generation {state['generation']}, replacements {state['replacements']}, last replaced {state['last_replaced_index']}, last best source {state['last_best_source']}")
    else:
        print('Trainer state record: invalid or absent')
    print(f"Population records: {len(valid_population)}/{POP_SIZE} valid")

    print('\nBest-ever genes:')
    print_genes(best['genes'])
    print('\nStructural L1 sums:')
    print(f"  BUILD    {sum(best['genes'][0:11])}")
    print(f"  BALANCED {sum(best['genes'][11:22])}")
    print(f"  SURVIVE  {sum(best['genes'][22:33])}")

    if args.population:
        for p in valid_population:
            print(f"\nPopulation {p['index']} @ {p['address']} CRC16 0x{p['crc16']:04x}")
            print_genes(p['genes'],'    ')

    print('\nC initializer:')
    print('static const int tunedAiGenes[] = {')
    for i in range(0,len(best['genes']),8):
        print('    '+', '.join(str(x) for x in best['genes'][i:i+8])+',')
    print('};')

if __name__=='__main__':main()
