"""Lift the original first-stage control-flow blocks to native C.

There is no opcode fetch/interpretation in the cartridge. Direct source calls
and branches become C calls/tail calls. The source RAM layout makes differential
checks possible; video waiting, VDP I/O and the sound driver are platform hooks.
"""
from pathlib import Path
import struct
import sys
import re
ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'build/port'
sys.path.insert(0,str(ROOT/'build/python'))
import z80
ROM=(ROOT/'assets/Operation Wolf (U) [!].sms').read_bytes()
ROOTS=(0x0b76,0x5420,0x11fc,0x55d2,0x56fe,0x52f8,0x2cd0,0x15c0,0x08aa)
JUMPS={0x1c99:(0x1c9a,8),0x535e:(0x535f,4),0x547e:(0x547f,5),0x55e8:(0x55e9,4),0x570d:(0x570e,3)}
HOOKS={0x6006,0x0e30}
R8=('b','c','d','e','h','l',None,'a')
R16=('bc','de','hl','sp')
def word(a):return ROM[a]|ROM[a+1]<<8
def name(a):return f'n_{a:04x}'
def pair(p):return p.upper()
def setpair(p,v):
    if p in ('ix','iy'):return f'{p}=({v});p{p}=&M({p});'
    if p=='sp':return f'{p}=({v});'
    lo,hi={'bc':('c','b'),'de':('e','d'),'hl':('l','h'),'af':('f','a')}[p]
    return f'{{uint16_t pair_value=({v});{hi}=pair_value>>8;{lo}=pair_value;}}'
def condition(n):return ('!(f&64)','f&64','!(f&1)','f&1','!(f&4)','f&4','!(f&128)','f&128')[n]

def decode(pc):
    at=pc;idx=None;prefix=ROM[at]
    if prefix in (0xdd,0xfd):idx='ix' if prefix==0xdd else 'iy';at+=1
    op=ROM[at];at+=1;lines=[];targets=[];stop=False;indirect=False
    disp=None
    def byte():
        nonlocal at
        v=ROM[at];at+=1;return v
    def imm16():
        nonlocal at
        v=word(at);at+=2;return v
    def reg(n):
        nonlocal disp
        if n!=6:return R8[n]
        if idx:
            if disp is None:
                v=byte();disp=v if v<128 else v-256
            return f'p{idx}[{disp}]'
        return 'rb(HL)'
    def store(n,v):
        if n!=6:return f'{R8[n]}=({v});'
        reg(6)
        return f'p{idx}[{disp}]=({v});' if idx else f'wb(HL,({v}));'
    def p16(n):return idx if idx and n==2 else R16[n]
    def jump(t,cond=None):
        nonlocal stop
        targets.append(t)
        lines.append((f'if({cond}) ' if cond else '')+f'return {name(t)}();')
        if cond is None:stop=True
    if 0x40<=op<=0x7f:
        if op==0x76:raise ValueError(('HALT',hex(pc)))
        dst=(op>>3)&7;src=op&7
        # An index displacement precedes either register operand.
        if idx and (dst==6 or src==6):reg(6)
        lines.append(store(dst,reg(src)))
    elif op&0xc7==6:
        dst=(op>>3)&7
        if dst==6:reg(6)
        lines.append(store(dst,str(byte())))
    elif op&0xcf==1:lines.append(setpair(p16((op>>4)&3),str(imm16())))
    elif op&0xc7 in (4,5):
        n=(op>>3)&7;v=reg(n);sign=1 if op&7==4 else -1
        lines.append(f'{{uint8_t v={v},t=v+({sign});f=(f&1)|sz(t)|((v^t)&16)|{0 if sign==1 else 2};'+store(n,'t')+'}')
    elif op&0xcf in (3,11):
        p=p16((op>>4)&3);lines.append(setpair(p,f'{pair(p)}+({1 if op&15==3 else -1})'))
    elif op&0xcf==9:
        p=p16(2);q=p16((op>>4)&3)
        lines.append(f'{{uint16_t x={pair(p)},y={pair(q)};uint32_t t=(uint32_t)x+y;f=(f&196)|((t>>16)&1)|(((x^y^(uint16_t)t)>>8)&16);'+setpair(p,'t')+'}')
    elif op in (2,0x12):lines.append(f'wb({"BC" if op==2 else "DE"},a);')
    elif op in (0xa,0x1a):lines.append(f'a=rb({"BC" if op==10 else "DE"});')
    elif op in (0x22,0x2a):
        address=imm16();p=idx or 'hl'
        lines.append(f'ww({address},{pair(p)});' if op==0x22 else setpair(p,f'rw({address})'))
    elif op in (0x32,0x3a):
        address=imm16();lines.append(f'M({address})=a;' if op==0x32 and 0xc000<=address<0xc580 else f'wb({address},a);' if op==0x32 else 'a=0;' if address in (0xc05a,) else f'a=M({address});' if 0xc000<=address<0xc580 else f'a=rb({address});')
    elif 0x80<=op<=0xbf or op&0xc7==0xc6:
        group=(op>>3)&7;v=reg(op&7) if op<0xc0 else str(byte())
        if group<4 or group==7:
            sub=group in (2,3,7);carry='(f&1)' if group in (1,3) else '0'
            lines.append(f'{{uint8_t x=a,y={v};uint16_t t=(uint16_t)x {"-" if sub else "+"} y {"-" if sub else "+"} {carry};f=sz(t)|((t>>8)&1)|((x^y^t)&16)|{2 if sub else 0};'+('' if group==7 else 'a=t;')+'}')
        else:
            operator={4:'&',5:'^',6:'|'}[group]
            lines.append(f'a {operator}=({v});f=sz(a)|{16 if group==4 else 0};')
    elif op in (0xc3,0xc2,0xca,0xd2,0xda,0xe2,0xea,0xf2,0xfa):
        jump(imm16(),None if op==0xc3 else condition((op>>3)&7))
    elif op in (0x18,0x20,0x28,0x30,0x38,0x10):
        offset=byte();t=(at+(offset if offset<128 else offset-256))&65535
        jump(t,None if op==0x18 else '--b' if op==0x10 else condition((op>>3)&3))
    elif op==0xcd or op&0xc7==0xc4:
        t=imm16();cond=None if op==0xcd else condition((op>>3)&7)
        if t not in HOOKS:
            targets.append(t);lines.append((f'if({cond}) ' if cond else '')+name(t)+'();')
    elif op==0xc9 or op&0xc7==0xc0:
        lines.append('return;' if op==0xc9 else f'if({condition((op>>3)&7)})return;')
        if op==0xc9:stop=True
    elif op==0xe9:
        if pc not in JUMPS:raise ValueError(('Unknown computed branch',hex(pc)))
        table,n=JUMPS[pc];lines.append('switch(HL){')
        for i in range(n):
            t=word(table+i*2);targets.append(t);lines.append(f'case {t}:return {name(t)}();')
        lines.append(f'default:game->fault=2;game->fault_address=HL;return;}}');stop=True
    elif op&0xcf in (0xc1,0xc5):
        p= ('bc','de',idx or 'hl','af')[(op>>4)&3]
        lines.append(f'stack[sp++]={pair(p)};' if op&15==5 else setpair(p,'stack[--sp]'))
    elif op==0xeb:lines.append('{uint8_t t=h;h=d;d=t;t=l;l=e;e=t;}')
    elif op in (7,15,23,31):
        left=op in (7,23);through=op in (23,31)
        co='a>>7' if left else 'a&1'
        fill='(f&1)' if through else co
        expr=f'(a<<1)|({fill})' if left else f'(a>>1)|(({fill})<<7)'
        lines.append(f'{{uint8_t carry={co};(void)carry;a={expr};f=(f&196)|carry;}}')
    elif op==0x27:lines.append('daa();')
    elif op==0x2f:lines.append('a=~a;f|=18;')
    elif op==0x37:lines.append('f=(f&196)|1;')
    elif op==0x3f:lines.append('f=(f&196)|((f&1)?16:1);')
    elif op in (0,0xf3,0xfb):pass
    elif op==0xcb:
        if idx:
            v=byte();disp=v if v<128 else v-256
        cb=byte();n=cb&7;group=cb>>6;bit=(cb>>3)&7
        v=reg(6 if idx else n)
        if group==1:lines.append(f'f=(f&1)|16|(({v}&{1<<bit})?{128 if bit==7 else 0}:64);')
        elif group in (2,3):lines.append(store(n,f'{v}{"&~" if group==2 else "|"}{1<<bit}'))
        else:
            expressions=['(v<<1)|(v>>7)','(v>>1)|(v<<7)','(v<<1)|(f&1)','(v>>1)|((f&1)<<7)',
                         'v<<1','(v>>1)|(v&128)','(v<<1)|1','v>>1']
            co='v>>7' if bit in (0,2,4,6) else 'v&1'
            lines.append(f'{{uint8_t v={v},t={expressions[bit]};f=sz(t)|({co});'+store(n,'t')+'}')
    elif op==0xed:
        ed=byte()
        if ed&0xcf in (0x43,0x4b):
            p=R16[(ed>>4)&3];addr=imm16()
            lines.append(f'ww({addr},{pair(p)});' if ed&15==3 else setpair(p,f'rw({addr})'))
        elif ed&0xcf in (0x42,0x4a):
            q=R16[(ed>>4)&3];sub=ed&15==2
            lines.append(f'{{uint16_t x=HL,y={pair(q)};uint32_t t=(uint32_t)x {"-" if sub else "+"} y {"-" if sub else "+"} (f&1);f=(((uint16_t)t)?0:64)|((t>>8)&128)|((t>>16)&1)|(((x^y^t)>>8)&16)|{2 if sub else 0};'+setpair('hl','t')+'}')
        elif ed==0x44:lines.append('{uint8_t x=a;a=-a;f=sz(a)|((x)?1:0)|((x^a)&16)|2;}')
        elif ed in (0xb0,0xb8,0xa0,0xa8):
            direction=-1 if ed in (0xb8,0xa8) else 1
            body=f'wb(DE,rb(HL));'+setpair('hl',f'HL+({direction})')+setpair('de',f'DE+({direction})')+setpair('bc','BC-1')
            lines.append(('do{'+body+'}while(BC);' if ed&16 else body)+'f&=193;')
        else:raise ValueError(('ED',hex(pc),hex(ed)))
    else:
        text,_=z80.Z80Machine._disasm(ROM[pc:pc+8])
        raise ValueError(('Opcode',hex(pc),hex(op),text))
    return {'next':at,'lines':lines,'targets':targets,'stop':stop}

def flag_info(pc,push_mask):
    at=pc
    if ROM[at] in (0xdd,0xfd):at+=1
    op=ROM[at];uses=defs=0;kind='plain'
    if 0x80<=op<=0xbf or op&0xc7==0xc6:
        defs=215
        if ((op>>3)&7) in (1,3):uses=1
    elif op&0xc7 in (4,5):defs=214
    elif op&0xcf==9:defs=19
    elif op in (7,15,23,31):defs=19;uses=1 if op in (23,31) else 0
    elif op==0x27:uses=19;defs=215
    elif op==0x2f:defs=18
    elif op==0x37:defs=19
    elif op==0x3f:uses=1;defs=19
    elif op==0xf5:uses=push_mask
    elif op==0xf1:defs=215
    elif op==0xcb:
        cb=ROM[at+1] if at==pc else ROM[at+2]
        group=cb>>6;rot=(cb>>3)&7
        if group==0:defs=215;uses=1 if rot in (2,3) else 0
        elif group==1:defs=214
    elif op==0xed:
        ed=ROM[at+1]
        if ed&0xcf in (0x42,0x4a):defs=215;uses=1
        elif ed==0x44:defs=215
        elif ed in (0xa0,0xa8,0xb0,0xb8):defs=22
    if op in (0xc3,0xc2,0xca,0xd2,0xda,0xe2,0xea,0xf2,0xfa,0x18,0x20,0x28,0x30,0x38,0x10,0xe9):kind='jump'
    elif op==0xcd or op&0xc7==0xc4:kind='call'
    elif op==0xc9 or op&0xc7==0xc0:kind='ret'
    if (kind in ('call','ret') and op not in (0xcd,0xc9)) or op in (0xc2,0xca,0xd2,0xda,0xe2,0xea,0xf2,0xfa):
        uses|=(64,64,1,1,4,4,128,128)[(op>>3)&7]
    elif op in (0x20,0x28,0x30,0x38):uses|=(64,64,1,1)[(op>>3)&3]
    return uses,defs,kind,op

def analyse_flags(instructions):
    info={p:flag_info(p,0) for p in instructions};returns={p:set() for p in instructions if info[p][2]=='ret'}
    def exits(entry):
        seen=set();todo=[entry];found=[]
        while todo:
            p=todo.pop()
            if p in seen:continue
            seen.add(p);i=instructions[p];kind=info[p][2]
            if kind=='ret':found.append(p)
            if kind!='call':todo+=i['targets']
            if not i['stop']:todo.append(i['next'])
        return found
    for p,i in instructions.items():
        if info[p][2]=='call' and i['targets']:
            for end in exits(i['targets'][0]):returns[end].add(i['next'])
    for root,next_root in zip(ROOTS,ROOTS[1:]):
        for end in exits(root):returns[end].add(next_root)
    edges={}
    for p,i in instructions.items():
        kind,op=info[p][2:]
        if kind=='ret':edges[p]=set(returns[p])
        else:edges[p]=set(i['targets'])
        if not i['stop'] and not (kind=='call' and i['targets'] and op==0xcd):edges[p].add(i['next'])
    push_mask=0;live={p:0 for p in instructions}
    for outer in range(8):
        info={p:flag_info(p,push_mask) for p in instructions}
        changed=True
        while changed:
            changed=False
            for p in sorted(instructions,reverse=True):
                out=0
                for t in edges[p]:out|=live[t]
                use,defs,_,_=info[p];new=use|(out&~defs)
                if new!=live[p]:live[p]=new;changed=True
        new_mask=push_mask
        for p in instructions:
            if info[p][3]==0xf1:
                for t in edges[p]:new_mask|=live[t]
        if new_mask==push_mask:break
        push_mask=new_mask
    result={}
    for p in instructions:
        out=0
        for t in edges[p]:out|=live[t]
        result[p]=out
    return result

def optimise_flags(lines,mask):
    result=[]
    for line in lines:
        line=line.replace('daa();','{uint8_t old=a,n=f&2,carry=f&1,adjust=0;(void)old;if((f&16)||(!n&&(a&15)>9)){adjust=6;}if(carry||(!n&&a>0x99)){adjust|=96;carry=1;}a=n?a-adjust:a+adjust;f=sz(a)|n|carry|((old^a)&16);}')
        def replace(match):
            operation,expr=match.groups()
            if not mask:return ''
            if operation=='|=':expr='f|('+expr+')'
            elif operation=='&=':expr='f&('+expr+')'
            return f'f=({expr})&{mask};'
        line=re.sub(r'\bf(=|\|=|&=)([^;]+);',replace,line)
        result.append(line)
    return result

def generate():
    OUT.mkdir(parents=True,exist_ok=True)
    instructions={};leaders=set(ROOTS);todo=list(ROOTS)
    while todo:
        pc=todo.pop()
        if pc in instructions:continue
        if not (0x800<=pc<0x2d7f or 0x5200<=pc<0x6000):raise ValueError(('Outside game',hex(pc)))
        i=decode(pc);instructions[pc]=i
        for t in i['targets']:leaders.add(t);todo.append(t)
        if not i['stop']:todo.append(i['next'])
    # A source branch can land inside another linear block. All such targets
    # become native entry points with ordinary C return semantics.
    live=analyse_flags(instructions)
    assert not any(flag_info(pc,0)[0]&4 for pc in instructions),'Parity/overflow branch needs full Z80 flags'
    public=tuple(dict.fromkeys((*ROOTS,0x177b,0x591d,0x0ea0,0x0f0b)))
    for pc,i in instructions.items():
        if flag_info(pc,0)[2]=='call' and i['targets']:leaders.add(i['next'])
    result=['/* Native labels and direct branches; no runtime opcode dispatch. */',
            'static __attribute__((optimize("O2"))) void native_game(uint8_t entry){',
            'uint8_t a=cpu.a,f=cpu.f,b=cpu.b,c=cpu.c,d=cpu.d,e=cpu.e,h=cpu.h,l=cpu.l,sp=cpu.sp;',
            'uint16_t ix=cpu.ix,iy=cpu.iy;uint8_t *pix=&M(ix),*piy=&M(iy);void *returns[16];uint8_t depth=0;',
            'switch(entry){']
    for i,pc in enumerate(public):result.append(f'case {i}:goto p_{pc:04x};')
    result+=['default:goto finished;}']
    for leader in sorted(leaders):
        result.append(f'p_{leader:04x}: __attribute__((unused));')
        if leader==0x54b6:
            result+=['heal();a=1;goto native_return;']
            continue
        if leader==0x2cd0:
            result += [
                'a=M(0xc124);f=sz(a)|16;if(a)goto native_return;',
                'M(0xc123)=0;',
                'for(uint8_t i=0;i<4;i++){M(0xc410+i*2)=M(0xc519+(uint16_t)i*32);M(0xc411+i*2)=i;}',
                'for(uint8_t i=0;i<3;i++)for(uint8_t j=1;j<=4;j++){',
                'uint16_t x=0xc410+i*2,y=x+j*2;if(M(x)>=M(y)){',
                'uint8_t v=M(x);M(x)=M(y);M(y)=v;v=M(x+1);M(x+1)=M(y+1);M(y+1)=v;}}',
                'd=10;e=0;do{c=(M(0xc411+e)&3)*32;b=0;',
                'uint16_t actor=0xc500+c;M(actor+18)=d;uint16_t addr=actor;',
                'a=M(actor);if(a!=7){addr=actor+5;a=M(addr);if(a){b=a;a=M(0xc123)+b;',
                'if(a>=43){h=addr>>8;l=addr;f=sz((uint8_t)(a-43))|2;goto native_return;}',
                'M(0xc123)=a;d+=b;}}h=addr>>8;l=addr;e+=2;a=e;',
                '}while(e<8);f=66;goto native_return;']
            continue
        if leader==0x0ea0:
            result += [
                '{uint8_t slot=a&63;',
                'uint16_t source=rw(HL+(uint16_t)c*2),count=b?b:256,end=source+count*3;',
                'if((!interval_render&&slot>=10&&slot<52)||(secondary_sprites&&slot>=52)){uint8_t dx=rb(end-2);uint16_t xx=(uint16_t)dx+e;uint8_t high=(dx&128?255:0)+M(0xc12e)+(xx>>8);iy=0xc200+slot+count;piy=&M(iy);b=0;h=end>>8;l=end;a=rb(end-1);f=sz(high)|16;goto native_return;}',
                'const uint8_t *data=rom_pointer(source);if(!data)goto native_return;',
                'uint8_t fast=source>=0x5200||((source&255)+count*3<=256);',
                'uint8_t *out_y=&M(0xc200+slot),*out_xt=&M(0xc280+(uint16_t)slot*2);',
                'uint8_t remaining=b,last_high,last_tile;',
                'do{uint8_t dy,dx;if(fast){dy=GET(data++);dx=GET(data++);last_tile=GET(data++);}',
                'else{dy=rb(source++);dx=rb(source++);last_tile=rb(source++);}',
                'uint8_t yy=dy+d;uint16_t xx=(uint16_t)dx+e;',
                'last_high=(dx&128?255:0)+M(0xc12e)+(xx>>8);',
                'if(yy>=144&&yy<240){yy=192;}*out_y++=last_high?192:yy;*out_xt++=xx;*out_xt++=last_tile;',
                '}while(--remaining);iy=0xc200+slot+count;piy=&M(iy);b=0;h=end>>8;l=end;a=last_tile;f=sz(last_high)|16;}goto native_return;']
            continue
        if leader==0x0f0b:
            result += ['{uint16_t count=b?b:256;uint8_t slot=c;if(!(secondary_sprites&&slot>=52)){memset(&M(0xc200+slot),192,count);',
                       'memset(&M(0xc280+(uint16_t)slot*2),0,count*2);}',
                       'uint16_t end=0xc280+(uint16_t)c*2+count*2;h=end>>8;l=end;d=0xc2;e=0x80;a=b=0;f=64;}goto native_return;']
            continue
        pc=leader
        while True:
            i=instructions[pc]
            for line in optimise_flags(i['lines'],live[pc]):
                if pc==0x1882:
                    result += ['if(secondary_sprites){uint16_t sx=(pix[13]|((uint16_t)pix[14]<<8))-(M(0xc103)|((uint16_t)M(0xc104)<<8));',
                               'h=sx>>8;l=sx;M(0xc12e)=h;M(0xc121)=h?1:0;f=h?1:64;goto p_1885;}']
                if pc==0x1891:result.append('if(secondary_sprites)goto p_1894;')
                if ROM[pc:pc+3]==bytes((0x32,0x05,0xc1)):
                    kind=1 if pc in (0x1a42,0x1a66,0x234d,0x2360,0x5797) else 2 if pc in (0x1a31,0x1a55,0x2344,0x2357) else 0
                    line=line.replace('M(49413)=a;',f'set_damage(a,{kind});')
                line=re.sub(r'return n_([0-9a-f]{4})\(\);',r'goto p_\1;',line)
                def call(match):
                    return '{returns[depth++]=&&p_%04x;goto p_%s;}'%(i['next'],match[1])
                line=re.sub(r'n_([0-9a-f]{4})\(\);',call,line)
                line=line.replace('return;','goto native_return;')
                result.append(line)
            if i['stop']:break
            pc=i['next']
            if pc in leaders:result.append(f'goto p_{pc:04x};');break
    result+=['native_return:if(depth)goto *returns[--depth];',
             'finished:cpu.a=a;cpu.f=f;cpu.b=b;cpu.c=c;cpu.d=d;cpu.e=e;cpu.h=h;cpu.l=l;cpu.sp=sp;cpu.ix=ix;cpu.iy=iy;}',]
    for i,pc in enumerate(public):result.append(f'static void {name(pc)}(void){{native_game({i});}}')
    (OUT/'game_native.inc').write_text('\n'.join(result)+'\n')
    # Sparse immutable data pages: source control flow itself is native code.
    pages=[(p,p) for p in (0x0b00,0x0e00,0x1400,0x1800,0x1c00,0x2000,0x2300,0x2500,0x2b00)]
    pages += [(p,p) for p in range(0x5200,0x5a00,256)]
    pages += [(p,0x8000+p-0x8000) for p in range(0x8000,0xa800,256)]
    text=['/* Source data; contiguous banks make sprite reads native flash loads. */']
    text.append('static const uint8_t stage_tables[10240] FLASH={'+','.join(map(str,ROM[0x8000:0xa800]))+'};')
    text.append('static const uint8_t effect_tables[2048] FLASH={'+','.join(map(str,ROM[0x5200:0x5a00]))+'};')
    for address,physical in pages:
        if address>=0x5200:continue
        text.append(f'static const uint8_t rom_{address:04x}[256] FLASH={{'+','.join(map(str,ROM[physical:physical+256]))+'};')
    text.append('static const uint8_t *rom_pointer(uint16_t address){')
    text.append('if(address>=0x8000&&address<0xa800)return stage_tables+address-0x8000;')
    text.append('if(address>=0x5200&&address<0x5a00){return effect_tables+address-0x5200;}switch(address>>8){')
    for address,_ in pages:
        if address<0x5200:text.append(f'case {address>>8}:return rom_{address:04x}+(address&255);')
    text.append('default:game->fault=1;game->fault_address=address;return 0;}}')
    text.append('static uint8_t rom_byte(uint16_t address){const uint8_t *p=rom_pointer(address);return p?GET(p):0;}')
    (OUT/'game_rom.inc').write_text('\n'.join(text)+'\n')
    print('Native blocks',len(leaders),'source instructions',len(instructions),'data bytes',len(pages)*256)

if __name__=='__main__':generate()
