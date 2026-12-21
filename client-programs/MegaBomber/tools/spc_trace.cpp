#include "vendor/snes_spc/snes_spc/SNES_SPC.h"
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <fstream>
#include <iterator>

static int base_clock;
void megabomber_dsp_write(int clock, int reg, int value) {
    std::printf("%d,%d,%d\n", base_clock + clock, reg, value);
}
int main(int argc, char** argv) {
    if (argc < 3 || argc > 5) return 2;
    std::ifstream file(argv[1], std::ios::binary);
    std::vector<char> data((std::istreambuf_iterator<char>(file)), {});
    SNES_SPC spc;
    const char* err = spc.init();
    if (!err) err = spc.load_spc(data.data(), data.size());
    if (err) { std::fprintf(stderr, "%s\n", err); return 1; }
    std::ofstream pcm;
    if (argc >= 4) pcm.open(argv[3], std::ios::binary);
    if (argc == 5) spc.mute_voices(std::atoi(argv[4]));
    short buffer[640];
    for (int n = 0; n < std::atoi(argv[2]) * 100; ++n) {
        base_clock = n * 10240;
        err = spc.play(640, buffer);
        if (err) { std::fprintf(stderr, "%s\n", err); return 1; }
        if (pcm.is_open()) pcm.write(reinterpret_cast<char*>(buffer),sizeof(buffer));
    }
}
