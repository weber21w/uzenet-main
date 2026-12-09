"""Known-answer checks for the pinned ESP software exponentiation at Os and O2.
Inputs are deterministic public arithmetic fixtures, not keys or credentials.
"""
from pathlib import Path
import random,subprocess,tempfile
R=Path(__file__).resolve().parents[1];sdk=R/'upstream/esp-at/esp-idf/components/mbedtls/mbedtls_v3';lib=sdk/'mbedtls';rng=random.Random(0x63727970)
vectors=[(4,13,497),(-4,13,497),(0,0,3),(0,1,3),(9,0,17)]
for bits in [2,16,31,32,33,63,64,65,127,128,129,255,256,257,511,512,513,1024]:
 n=rng.getrandbits(bits)|(1<<(bits-1))|1
 for e in [0,1,rng.getrandbits(bits)]:vectors.append((rng.getrandbits(bits+2),e,n))
config='''#define MBEDTLS_BIGNUM_C
#define MBEDTLS_SELF_TEST
#define MBEDTLS_HAVE_INT32
#define MBEDTLS_MPI_EXP_MOD_ALT
#define MBEDTLS_MPI_WINDOW_SIZE 6
'''
code='''#include <assert.h>
#include <stdio.h>
#include "mbedtls/bignum.h"
int main(void){
 assert(mbedtls_mpi_self_test(0)==0);
 const char *v[][4]={\n'''
for a,e,n in vectors:
 vals=[('-' if x<0 else '')+format(abs(x),'X') for x in [a,e,n,pow(a,e,n)]]
 code+='{'+','.join('"'+x+'"' for x in vals)+'},\n'
code+='''};
 for(unsigned i=0;i<sizeof(v)/sizeof(*v);++i){
  mbedtls_mpi a,e,n,x,w,rr;
  mbedtls_mpi_init(&a);mbedtls_mpi_init(&e);mbedtls_mpi_init(&n);
  mbedtls_mpi_init(&x);mbedtls_mpi_init(&w);mbedtls_mpi_init(&rr);
  assert(!mbedtls_mpi_read_string(&a,16,v[i][0]));
  assert(!mbedtls_mpi_read_string(&e,16,v[i][1]));
  assert(!mbedtls_mpi_read_string(&n,16,v[i][2]));
  assert(!mbedtls_mpi_read_string(&w,16,v[i][3]));
  for(int cached=0;cached<2;++cached){
   assert(!mbedtls_mpi_exp_mod(&x,&a,&e,&n,&rr));
   assert(!mbedtls_mpi_cmp_mpi(&x,&w));
  }
  mbedtls_mpi_free(&a);mbedtls_mpi_free(&e);mbedtls_mpi_free(&n);
  mbedtls_mpi_free(&x);mbedtls_mpi_free(&w);mbedtls_mpi_free(&rr);
 }
 puts("PASS: MPI self-test and59 public known-answer vectors including 32-bit limb boundaries, zero exponent, negative base and repeated cached Montgomery values");
}
'''
with tempfile.TemporaryDirectory(prefix='un-exp-test-') as temp:
 t=Path(temp);(t/'math_config.h').write_text(config);(t/'test.c').write_text(code)
 for speed in [False,True]:
  exe=t/('speed' if speed else 'size');sources=[str(lib/'library'/x) for x in ['bignum.c','bignum_core.c','constant_time.c','platform_util.c']]
  cmd=['cc','-std=gnu99','-Os','-g','-fsanitize=address,undefined','-fno-omit-frame-pointer','-no-pie','-DMBEDTLS_CONFIG_FILE="math_config.h"', '-I'+str(t),'-I'+str(lib/'include'),'-I'+str(lib/'library'),*(['-DCONFIG_UN_CRYPTO_SPEED=1'] if speed else []),*sources,str(sdk/'port/esp_bignum.c'),str(t/'test.c'),'-o',str(exe)]
  subprocess.run(cmd,check=True);subprocess.run([str(exe)],check=True)
