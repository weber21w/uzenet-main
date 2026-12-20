"""Exercise the game's actual allocator with four cars and four badges."""
from pathlib import Path
import shutil,subprocess,tempfile
R=Path(__file__).resolve().parents[1]
source=(R/'RcProAm.c').read_text()
start=source.index('for(uint8_t k=0;k<RCP_SPRITE_SLOTS;k++){')
# Select the host/C branch before matching braces: AVR and C each open the
# same capacity guard, sharing its closing brace after the conditional.
source=subprocess.check_output([shutil.which('gcc'),'-E','-P','-x','c','-'],
 input=source[start:source.index('\n    rcp_mux_skipped=',start)],text=True)
start=source.index('for(')
begin=source.index('{',start);depth=1;end=begin+1
while depth:
 depth+=(source[end]=='{')-(source[end]=='}');end+=1
allocator=source[start:end]
prefix='''#include <assert.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#define RCP_SPRITE_SLOTS 8
#define RCP_CAR_SLOTS 4
#define RCP_MUX_SLOTS 8
#define RCPROAM_VM_RAM_TILES 32
static uint8_t spr_fc[8],spr_fr[8],spr_lc[8],spr_lr[8];
static uint32_t claim_mask[25];
static unsigned test(unsigned mux_phase){
 uint8_t used=12,skipped=0;
 memset(claim_mask,0,sizeof claim_mask);claim_mask[0]=4095;
 for(unsigned i=0;i<8;i++){
  spr_fc[i]=2+7*(i&3);spr_lc[i]=spr_fc[i]+(i<4?2:1);
  spr_fr[i]=i<4?3:7;spr_lr[i]=spr_fr[i]+(i<4?2:1);
 }
'''
suffix='''
 assert(used<=32);unsigned cars=0;
 for(unsigned i=0;i<4;i++)cars+=spr_fr[i]<254;
 return cars;
}
int main(void){assert(test(0)==2);assert(test(1)==2);
 puts("PASS actual C allocator: car priority in both phases, four-car/four-badge pressure, 32-tile bound");return 0;}
'''
with tempfile.TemporaryDirectory() as tmp:
 p=Path(tmp);(p/'test.c').write_text(prefix+allocator+suffix)
 subprocess.run([shutil.which('gcc'),'-std=c99','-O2','-Wall','-Wextra','-Werror',str(p/'test.c'),'-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test')],check=True)
 # Confirm the regression fixture catches the old reverse-order starvation.
 previous=allocator.replace('(k<RCP_CAR_SLOTS && mux_phase)?(uint8_t)(RCP_CAR_SLOTS-1u-k):k',
                            '(k<RCP_MUX_SLOTS && mux_phase)?(uint8_t)(RCP_MUX_SLOTS-1u-k):k')
 assert previous!=allocator
 (p/'test.c').write_text(prefix+previous+suffix.replace('assert(test(1)==2)','assert(test(1)==0)').replace('PASS actual C allocator: car priority in both phases, four-car/four-badge pressure, 32-tile bound','PASS regression fixture: previous reverse order starves all four cars'))
 subprocess.run([shutil.which('gcc'),'-std=c99','-O2','-Wall','-Wextra','-Werror',str(p/'test.c'),'-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test')],check=True)
