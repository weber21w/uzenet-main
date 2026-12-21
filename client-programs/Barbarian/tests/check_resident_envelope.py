"""Compare envelope internals with the frozen pre-optimization implementation.

Random register changes cover rates/sustain/gate transitions not necessarily
visited by a captured song. Complete PCM comparisons remain a separate test.
"""
from pathlib import Path
import re
import subprocess
import tempfile

R = Path(__file__).resolve().parents[1]
names = "ScoreState score score_cycles ScoreInit ScoreStep sidParameters Envelope envelopes adsr volume initializing wrote at sample_phase rates update_rate advance ScoreEmit ResidentMusicInit ResidentMusicFrame".split()
reference = (R / 'tests/reference/resident_envelope.c').read_text()
# Intentional output-rate change; keep the frozen reference file untouched.
reference=reference.replace('40480UL','41920UL').replace('20240','20960').replace('sample_phase+=899','sample_phase+=293').replace('return 38;','return 40;').replace('return 37;','return 39;')
reference = re.sub(r'\b(' + '|'.join(names) + r')\b', lambda m: 'old_' + m[0], reference)
harness = r'''
#include <assert.h>
#include <stdio.h>
#include "platform/resident_envelope.c"
struct ScoreState score;
struct old_ScoreState old_score;
void ScoreInit(uint8_t s){(void)s;}
void old_ScoreInit(uint8_t s){(void)s;}
void ScoreStep(void){}
void old_ScoreStep(void){}
static uint32_t rng=0x518ab2;
static uint32_t random32(void){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return rng;}
static void equal(void){
 for(unsigned v=0;v<3;v++){
  assert(envelopes[v].clock+spanClocks==old_envelopes[v].clock);
  assert(envelopes[v].rate==old_envelopes[v].rate);
  assert(envelopes[v].level==old_envelopes[v].level);
  assert(envelopes[v].stage==old_envelopes[v].stage);
 }
 assert(!memcmp(adsr,old_adsr,sizeof adsr));
 assert(!memcmp(sidParameters,old_sidParameters,sizeof sidParameters));
 assert(at==old_at && wrote==old_wrote && volume==old_volume);
}
int main(void){
 ResidentMusicInit(0);old_ResidentMusicInit(0);equal();
 /* A faster rate written at a repeated timestamp must still process overdue
  * clocks before the following register write. Merely skipping elapsed==0
  * breaks this case, even though the preceding advance normalized the clock. */
 adsr[0]=old_adsr[0]=0x10;
 envelopes[0].stage=old_envelopes[0].stage=0;
 envelopes[0].level=old_envelopes[0].level=17;
 update_rate(0);old_update_rate(0);
 envelopes[0].clock=old_envelopes[0].clock=31;
 ScoreEmit(5,0,0);old_ScoreEmit(5,0,0);equal();
 ScoreEmit(0,0,0);old_ScoreEmit(0,0,0);equal();
 assert(envelopes[0].level==20 && envelopes[0].clock==4);
 /* Sustain discards the entire overshoot at the first crossing boundary;
  * merging blindly across that boundary would retain the wrong clock. */
 spanClocks=spanLimit=0;at=old_at=0;
 adsr[0]=old_adsr[0]=0x12;adsr[1]=old_adsr[1]=0x42;
 envelopes[0].stage=old_envelopes[0].stage=1;
 envelopes[0].level=old_envelopes[0].level=68;
 update_rate(0);old_update_rate(0);
 envelopes[0].clock=old_envelopes[0].clock=100;
 for(unsigned when=10;when<=30;when+=10){ScoreEmit(0,0,when);old_ScoreEmit(0,0,when);equal();}
 assert(envelopes[0].clock==0 && spanClocks==0);
 ScoreEmit(6,0x30,40);old_ScoreEmit(6,0x30,40);equal();
 ScoreEmit(0,0,41);old_ScoreEmit(0,0,41);equal();
 ScoreEmit(0,0,50);old_ScoreEmit(0,0,50);equal();
 for(unsigned trial=0;trial<200000;trial++){
  spanClocks=spanLimit=0;
  for(unsigned v=0;v<3;v++){
   adsr[v*2]=old_adsr[v*2]=random32();
   adsr[v*2+1]=old_adsr[v*2+1]=random32();
   envelopes[v].stage=old_envelopes[v].stage=random32()%3;
   envelopes[v].level=old_envelopes[v].level=random32();
   update_rate(v);old_update_rate(v);
   /* Include overdue clocks after a faster ADSR rate is written. */
   envelopes[v].clock=old_envelopes[v].clock=random32()%1000000;
  }
  uint16_t elapsed=random32()%2465;
  advance(elapsed);old_advance(elapsed);equal();
  at=old_at=0;
  for(unsigned i=0;i<25;i++){
   uint8_t reg=random32()%25,value=random32();
   uint16_t when=random32()%3000;
   ScoreEmit(reg,value,when);old_ScoreEmit(reg,value,when);equal();
  }
 }
 /* Exhaust every possible envelope amplitude, SID master volume and control. */
 for(unsigned level=0;level<256;level++)for(unsigned vol=0;vol<16;vol++){
  spanClocks=0;
  for(unsigned v=0;v<3;v++){
   envelopes[v].stage=old_envelopes[v].stage=1;
   envelopes[v].level=old_envelopes[v].level=level;
   envelopes[v].rate=old_envelopes[v].rate=1000000;
   envelopes[v].clock=old_envelopes[v].clock=0;
   sidParameters[v*5+3]=old_sidParameters[v*5+3]=v==0?0:v==1?1:255;
  }
  volume=old_volume=vol;
  assert(ResidentMusicFrame()==old_ResidentMusicFrame());equal();
 }
 puts("PASS: same-timestamp faster rate, sustain crossing/reset, 200000 envelope states, 5000000 timed writes, 4096 amplitude combinations");
}
'''
with tempfile.TemporaryDirectory(prefix='barb-envelope-') as temp:
    t = Path(temp)
    (t / 'check.c').write_text(reference + '\n' + harness)
    subprocess.run(['gcc', '-O2', '-Wall', '-Werror', '-DSCORE_IO_HOST', '-I' + str(R),
                    str(t / 'check.c'), '-o', str(t / 'check')], check=True)
    subprocess.run([str(t / 'check')], check=True)
