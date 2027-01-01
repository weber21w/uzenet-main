"""Source/retail evidence for the pure Kano-charge AI input predicate."""
import hashlib,re,struct
from source_combat import check_executable
from source_object_flags import SOURCE,function

def verify(exe):
    q=re.sub(r'\s+','',function('MKDRONE.C','q_is_kano_charging'))
    assert 'OBJECT*obj=current_proc->pa8;' in q and 'OBJECT*oa0=current_proc->pdata.p_otherguy;' in q
    assert 'oa0->ochar!=FT_KANO' in q and 'obj->oid==OID_P1' in q
    assert 'swcurr.u.p1pad&P1B4' in q and 'swcurr.u.p2pad&P2B4' in q and 'get_last_kano_charge(oa0)<0x48' in q
    assert 'return(get_tsl(l_lk,pa8));' in re.sub(r'\s+','',function('MKDRONE.C','get_last_kano_charge'))
    tsl=re.sub(r'\s+','',function('MKUTIL.C','get_tsl'))
    assert 'obj->oid==PID_P2' in tsl and 'mtime++;' in tsl
    assert 'if(*mtime==0)' in tsl and 'return(0x40*30);' in tsl and 'return(tick-*mtime);' in tsl
    joy=(SOURCE/'MKJOY.H').read_text();assert re.search(r'#define\s+MASK_JLOK\s+0x0040\b',joy)
    base=check_executable(exe)
    words={0x8005bf10:0x3c02801f,0x8005bf14:0x8c42ec14,
           0x8005bf20:0x8c44043c,0x8005bf28:0x94830038,0x8005bf2c:0x8c420494,
           0x8005bf30:0x1460000f,0x8005bf38:0x94430032,0x8005bf3c:0x34020001,
           0x8005bf40:0x14620005,0x8005bf4c:0x94429610,0x8005bf54:0x30420040,
           0x8005bf5c:0x94429612,0x8005bf64:0x30420040,0x8005bf68:0x14400003,
           0x8005bf78:0x0c016fe9,0x8005bf80:0x3043ffff,0x8005bf84:0x2c630048,
           0x8005bf88:0x14600002,0x8005bf8c:0x34024000,0x8005bf90:0x34028000,
           0x8005bfac:0x00802821,0x8005bfb0:0x3c048020,0x8005bfb4:0x2484b5c8,
           0x8005bfb8:0x0c00a352}
    for address,expected in words.items():
        actual=struct.unpack_from('<I',exe,address-base+2048)[0];assert actual==expected,(hex(address),hex(actual),hex(expected))
    return dict(source_sha256={n:hashlib.sha256((SOURCE/n).read_bytes()).hexdigest() for n in ('MKDRONE.C','MKUTIL.C','MKJOY.H')},
        retail_words={hex(a):hex(v) for a,v in words.items()},opponent_must_be_kano=True,
        pad_selected_by='current actor object OID',stamp_selected_by='opponent object OID',logical_button='MASK_JLOK0x40',
        inclusive_age_threshold=72,unset_stamp_age=1920,clock='native55Hz WORD tick/get_tsl; modulo65536 subtraction',
        production_integrated=False,
        scope='UMK3 source and supplied MK3 executable agree on this pure input predicate. Bind to existing positional controls and low-kick stamp; global original input/RNG ordering and UMK3 retail remain separate.')
