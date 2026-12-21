// Offline source-instrument envelope/audio probe; not part of the AVR game.
#include "vendor/snes_spc/snes_spc/SPC_DSP.h"
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <vector>

int main(int argc, char** argv) {
    if (argc != 8 && argc != 10) return 2;
    std::ifstream input(argv[1], std::ios::binary);
    std::vector<unsigned char> spc((std::istreambuf_iterator<char>(input)), {});
    if (spc.size() < 0x10180) return 3;
    SPC_DSP dsp;
    dsp.init(spc.data() + 0x100);
    unsigned char regs[128] = {};
    regs[SPC_DSP::r_dir] = spc[0x10100 + SPC_DSP::r_dir];
    regs[SPC_DSP::r_flg] = 0x20; // Disable echo writes; leave synthesis enabled.
    regs[SPC_DSP::r_mvoll] = regs[SPC_DSP::r_mvolr] = 127;
    regs[SPC_DSP::v_voll] = regs[SPC_DSP::v_volr] = 120;
    regs[SPC_DSP::v_srcn] = std::atoi(argv[2]);
    regs[SPC_DSP::v_adsr0] = std::atoi(argv[3]);
    regs[SPC_DSP::v_adsr1] = std::atoi(argv[4]);
    regs[SPC_DSP::v_gain] = std::atoi(argv[5]);
    const int pitch = std::atoi(argv[6]);
    regs[SPC_DSP::v_pitchl] = pitch & 255;
    regs[SPC_DSP::v_pitchh] = pitch >> 8;
    dsp.load(regs);
    dsp.write(SPC_DSP::r_kon, 1);
    std::ofstream pcm;
    if (argc == 10) pcm.open(argv[8], std::ios::binary);
    const int release_frame = argc == 10 ? std::atoi(argv[9]) : -1;
    short buffer[1100];
    int previous_clock = 0;
    for (int frame = 0; frame < std::atoi(argv[7]); ++frame) {
        if (frame == release_frame) dsp.write(SPC_DSP::r_koff, 1);
        const int clock = ((frame + 1) * 1024000 + 30) / 60;
        dsp.set_output(buffer, 1100);
        long envelope_sum = 0;
        const int start_clock = previous_clock;
        while (previous_clock < clock) {
            const int next = previous_clock + 1024 < clock ? previous_clock + 1024 : clock;
            dsp.run(next - previous_clock);
            envelope_sum += dsp.read(SPC_DSP::v_envx) * (next - previous_clock);
            previous_clock = next;
        }
        std::printf("%d,%ld\n", frame, (envelope_sum + (clock - start_clock) / 2) / (clock - start_clock));
        if (pcm.is_open()) pcm.write(reinterpret_cast<char*>(buffer), dsp.sample_count() * sizeof(short));
    }
}
