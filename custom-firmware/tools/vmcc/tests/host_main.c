#include <stdio.h>
extern int out[256];
extern int nout;
int vm_main(void);
int main(void)
{
    vm_main();
    printf("%d", nout);
    for (int i = 0; i < nout && i < 256; i++) printf(" %d", out[i]);
    printf("\n");
    return 0;
}
