"""Exercise actual SDK malloc returns and failure-only numeric observation."""
from pathlib import Path
import argparse,subprocess,tempfile
p=argparse.ArgumentParser();p.add_argument('checkout',type=Path);a=p.parse_args()
s=(a.checkout/'esp-idf/components/newlib/src/esp_malloc.c').read_text()
start=s.index('void *malloc(size_t n)');end=s.index('\nvoid *realloc',start)
body=r'''
#include <assert.h>
#include <stdint.h>
#include <stddef.h>
#include <errno.h>
#define MALLOC_CAP_32BIT 2
static int fail;static unsigned marks,last_caller,last_size;
static void *_heap_caps_malloc(size_t size,unsigned cap,const void *caller,unsigned line){
    (void)size;assert(cap==2 && caller && !line);errno=ENOMEM;return fail?NULL:(void*)(uintptr_t)16;
}
#ifndef NO_HOOK
void un_heap_failure_mark(unsigned caller,unsigned bytes){++marks;last_caller=caller;last_size=bytes;errno=EDOM;}
#endif
extern void un_heap_failure_mark(unsigned,unsigned) __attribute__((weak));
'''
body+=s[start:end].replace('void *malloc(size_t n)','void *test_malloc(size_t n)')
body+=r'''
int main(void){
    assert(test_malloc(2988)==(void*)(uintptr_t)16 && !marks && errno==ENOMEM);
    fail=1;assert(!test_malloc(2988) && errno==ENOMEM);
#ifndef NO_HOOK
    assert(marks==1 && last_size==2988 && last_caller);
#endif
    unsigned before=marks;assert(!test_malloc(0) && before==marks && errno==ENOMEM);
    return 0;
}
'''
with tempfile.TemporaryDirectory(prefix='un-malloc-hook-') as folder:
    work=Path(folder);(work/'test.c').write_text(body)
    for sanitize in [False,True]:
        for absent in [False,True]:
            flags=['-std=gnu99','-Wall','-Wextra','-Werror','-Wno-unused-variable','-Os','-no-pie']
            if sanitize:flags+=['-g','-fsanitize=address,undefined','-fno-omit-frame-pointer']
            if absent:flags+=['-DNO_HOOK']
            subprocess.run(['cc',*flags,str(work/'test.c'),'-o',str(work/'test')],check=True)
            subprocess.run([str(work/'test')],check=True)
print('PASS: actual libc malloc success/failure/zero-size, caller and requested size, weak-hook absence and preserved errno;native/ASan/UBSan')
