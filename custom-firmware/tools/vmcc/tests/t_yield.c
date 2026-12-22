/* Frame loop: the host writes input[] before each VM_STEP, the program
 * yields once per frame. Under the native build there is no host, so input
 * stays zero and the loop count is fixed. */
#include "testlib.h"
int input[2];
int frames;
int main(void)
{
    int x = 0;
    while (frames < 5) {
        x += input[0] * 10 + input[1] + 1;
        frames++;
        put(x);
        __yield();
    }
    put(frames);
    return 0;
}
