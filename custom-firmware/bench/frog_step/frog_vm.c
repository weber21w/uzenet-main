/* FrogFeast's game step on the ESP's bytecode VM, with rollback.
 *
 * The console writes "req" with VM_STEP's input and reads "out" back:
 *   start  1: begin a round with "seed"; 0: continue
 *   back   go back this many frames first
 *   count  then run this many frames with pads[]
 * "out" is the 64-byte state exactly as the ATmega lays it out: 32-bit
 * compilers pad each Frog from 19 to 20 bytes.
 * A history of eight states is kept here, as the game keeps it in SPI RAM. */
#include "frog_env.h"

struct {
    uint8_t start, back, count, reserved;
    uint16_t seed, pads[8][2];
} req;
uint8_t out[64];
static FrogState history[8];
static unsigned frame;

int main(void)
{
    unsigned i;
    for (;;) {
        if (req.start) {
            memset(&game, 0, sizeof game);
            prng_state = req.seed;
            FF_UZENET_START();
            ResetLogic();
            TimeSeconds = 90;
            frame = 0;
            memcpy(&history[0], &game, sizeof game);
        }
        if (req.back) {
            frame -= req.back;
            memcpy(&game, &history[frame & 7], sizeof game);
        }
        for (i = 0; i < req.count; i++) {
            OldJoyVal[0] = JoyVal[0];
            OldJoyVal[1] = JoyVal[1];
            JoyVal[0] = req.pads[i][0];
            JoyVal[1] = req.pads[i][1];
            FrogStep();
            frame++;
            memcpy(&history[frame & 7], &game, sizeof game);
        }
        memcpy(out, &game.frogs[0], 19);
        memcpy(out + 19, &game.frogs[1], 19);
        memcpy(out + 38, game.flies, 26);
        __yield();
    }
}
