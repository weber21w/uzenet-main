"""Compile production dialog and UI code against framebuffer/cache memory."""
import ctypes as C,subprocess,tempfile
from contextlib import contextmanager
from pathlib import Path
from party_wire import Party
from verify_party_raft import Loss
ROOT=Path(__file__).resolve().parents[1]
class Trace(C.Structure):
 _fields_=[(n,C.c_uint8)for n in ('kind','index','logical','consumed','total','y','records')]+[('text',C.c_char*64),('hgr',C.c_uint8*7680)]

def party_loss(b):
 s=b['scalars'];a=b['arrays'];p=Party();loss=Loss()
 for i,name in enumerate(a['N$']['values'][:5]):p.names[i].value=name.encode()
 loss.destroyed=s['A$'].startswith('The raft is destroyed')
 for record in a.get('T$',{}).get('values',[])[:int(s['Z'])]:
  if record.endswith(' (drowned)'):
   loss.drowned|=1<<a['N$']['values'][:5].index(record[:-10])
  else:
   n,label=record.split(' ',1)
   i=next(i for i,words in enumerate((('ox','oxen'),('set of clothing','sets of clothing'),('bullet','bullets'),('wagon wheel','wagon wheels'),('wagon axle','wagon axles'),('wagon tongue','wagon tongues'),('pound of food','pounds of food'))) if label in words)
   loss.items[i]=int(n)
 return p,loss,2 if 'missed' in s['A$'] else int(s.get('RO',-1)!=-1)

@contextmanager
def dialog_renderer(extra=()):
 with tempfile.TemporaryDirectory(prefix='oregon-dialog-render-') as d:
  work=Path(d);(work/'avr').mkdir()
  (work/'avr/pgmspace.h').write_text('#include <stdint.h>\n#include <string.h>\n#define PROGMEM\n#define PSTR(s) (s)\n#define strcpy_P strcpy\n#define strcat_P strcat\n#define pgm_read_byte(p) (*(const uint8_t *)(p))\n#define pgm_read_word(p) (*(const uint16_t *)(p))\n')
  (work/'spiram.h').write_text('#include <stdint.h>\nvoid SpiRamReadInto(uint8_t,uint16_t,void*,uint16_t);\nvoid SpiRamWriteFrom(uint8_t,uint16_t,const void*,uint16_t);\nvoid SpiRamWriteU8(uint8_t,uint16_t,uint8_t);\n')
  (work/'videoMode.h').write_text('#include <stdint.h>\n#define A2HGR_WIDTH 280u\n#define A2HGR_HEIGHT 192u\n#define A2HGR_BYTES_PER_ROW 40u\n#define A2HGR_LINEAR_BYTES 7680u\nuint8_t A2HgrFramebufferBank(void);\nuint16_t A2HgrFramebufferAddress(void);\n')
  (work/'stub.c').write_text('''#include <assert.h>
#include <stdint.h>
#include <string.h>
#include "raft_dialog_render.h"
static uint8_t memory[65536],cache[65536];
uint8_t A2HgrFramebufferBank(void){return 0;}
uint16_t A2HgrFramebufferAddress(void){return 0;}
void SpiRamReadInto(uint8_t b,uint16_t a,void *p,uint16_t n){assert(!b && (uint32_t)a+n<=65536);memcpy(p,memory+a,n);}
void SpiRamWriteFrom(uint8_t b,uint16_t a,const void *p,uint16_t n){assert(!b && (uint32_t)a+n<=65536);memcpy(memory+a,p,n);}
void SpiRamWriteU8(uint8_t b,uint16_t a,uint8_t v){assert(!b);memory[a]=v;}
void OregonCacheRead(uint16_t a,void *p,uint16_t n){assert((uint32_t)a+n<=65536);memcpy(p,cache+a,n);}
void TestCache(const uint8_t *data){memcpy(cache,data,65536);}
typedef struct {uint8_t kind,index,logical,consumed,total,y,records;char text[64];uint8_t hgr[7680];} DialogTrace;
DialogTrace dialog_trace[64];uint16_t dialog_trace_count;static uint8_t previous[7680];
static void trace_step(const OregonRaftDialogStep *s,uint8_t finished,void *context){
 (void)context;if(!finished)return;
 if(s->kind==RAFT_DIALOG_CLEAR && s->index!=31u+9u*s->records)return;
 if(!memcmp(memory,previous,7680))return;
 assert(dialog_trace_count<64);DialogTrace *t=&dialog_trace[dialog_trace_count++];
 t->kind=s->kind;t->index=s->index;t->logical=s->logical;t->consumed=s->consumed;t->total=s->total;t->y=s->y;t->records=s->records;
 if(s->text)strcpy(t->text,s->text);else t->text[0]=0;
 memcpy(t->hgr,memory,7680);memcpy(previous,memory,7680);
}
void TestDialogTrace(const uint8_t *before,const OregonPartyState *p,uint8_t type,const OregonRaftLoss *l){
 memcpy(memory,before,7680);memcpy(previous,before,7680);dialog_trace_count=0;
 OregonRaftDrawLossDialogTimed(p,type,l,trace_step,0);
}
void TestDialog(const uint8_t *before,const OregonPartyState *p,uint8_t type,const OregonRaftLoss *l,uint8_t *out){
 memcpy(memory,before,7680);OregonRaftDrawLossDialog(p,type,l);memcpy(out,memory,7680);
}
''')
  so=work/'dialog.so';subprocess.run(['cc','-O2','-std=c99','-Wall','-Wextra','-Werror','-Wno-unused-function','-shared','-fPIC','-include',str(work/'avr/pgmspace.h'),'-I',str(work),'-I',str(ROOT),str(ROOT/'raft_dialog_render.c'),str(ROOT/'raft_dialog_time.c'),str(ROOT/'ui/oregon_ui.c'),*[str(ROOT/n)for n in extra],str(work/'stub.c'),'-o',str(so)],check=True)
  lib=C.CDLL(str(so));B=C.POINTER(C.c_uint8);lib.TestCache.argtypes=[B];lib.TestDialog.argtypes=[B,C.POINTER(Party),C.c_uint8,C.POINTER(Loss),B]
  lib.TestDialogTrace.argtypes=[B,C.POINTER(Party),C.c_uint8,C.POINTER(Loss)]
  data=(ROOT/'data/generated/sd/OTDATA.BIN').read_bytes()[:65536];lib.TestCache((C.c_uint8*65536).from_buffer_copy(data))
  yield lib
