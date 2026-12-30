#include <stdio.h>
#include <stdint.h>
#include <string.h>

#define PET_RUNTIME_D64_TRAP 1
#include "../Emulation.h"
#include "../UPETem.inc"

u8 vram[1024];
u8 palette[4];
static u8 spiram[32768];

void SetBorderColor(u8 c) { (void)c; }
u8 SpiRamInitGetSize(void) { return 1U; }
void SpiRamReadInto(u8 b, u16 a, void* d, u16 l) { (void)b; memcpy(d, spiram + a, l); }
void SpiRamWriteFrom(u8 b, u16 a, const void* s, u16 l) { (void)b; memcpy(spiram + a, s, l); }
const u8* PetGetRomImage(u8 r) { (void)r; return pet_rom2; }
const u8* PetGetCharsetImage(u8 c) { (void)c; return 0; }

static PetD64 runtime_d64;
static u8 runtime_d64_ready;
static unsigned runtime_load_count;
static char runtime_last_name[PET_D64_MAX_NAME + 1U];

u8 PetPlatformRom2LoadTrap(PetEmu* emu)
{
    PetD64DirEntry entry;
    char name[PET_D64_MAX_NAME + 1U];
    u16 ptr, la, ea;
    u8 len, dev, i, ch;

    if (!runtime_d64_ready) return 0U;
    dev = PetRead(emu, 0x00D4U);
    len = PetRead(emu, 0x00D1U);
    if (dev != 8U || len == 0U || len > PET_D64_MAX_NAME) return 0U;
    ptr = (u16)PetRead(emu, 0x00DAU) | ((u16)PetRead(emu, 0x00DBU) << 8);
    for (i = 0U; i < len; i++) {
        ch = PetRead(emu, (u16)(ptr + i));
        if ((ch >= 0xC1U) && (ch <= 0xDAU)) ch &= 0x7FU;
        if (ch == 0xA0U) break;
        name[i] = (char)ch;
    }
    name[i] = 0;
    if (i == 0U || !PetD64FindByName(&runtime_d64, name, &entry)) return 0U;
    if (!PetD64LoadPrgToEmu(&runtime_d64, &entry, emu, 0U, &la, &ea)) return 0U;
    runtime_load_count++;
    strncpy(runtime_last_name, name, sizeof runtime_last_name);
    runtime_last_name[sizeof runtime_last_name - 1U] = 0;
    return 1U;
}

#include "../Emulation.c"

typedef struct { FILE* f; } FileCtx;

static u8 read_at(void* ctx, u32 off, u8* dst, u16 len)
{
    FileCtx* c = (FileCtx*)ctx;
    if (fseek(c->f, (long)off, SEEK_SET) != 0) return 0U;
    return (fread(dst, 1, len, c->f) == len) ? 1U : 0U;
}

static uint32_t fnv1a(PetEmu* e, u16 addr, u16 len)
{
    uint32_t h = 2166136261u;
    while (len-- != 0U) {
        h ^= PetRead(e, addr++);
        h *= 16777619u;
    }
    return h;
}

static u16 read_word(PetEmu* e, u16 addr)
{
    return (u16)PetRead(e, addr) | ((u16)PetRead(e, (u16)(addr + 1U)) << 8);
}

static int basic_ready(PetEmu* e, PetCpu* c)
{
    return c->pc >= 0xE29DU && c->pc <= 0xE2A1U &&
           read_word(e, 0x0028U) == 0x0401U &&
           read_word(e, 0x002AU) == 0x0403U;
}

static void init_pet(PetEmu* e, PetCpu* c)
{
    memset(spiram, 0, sizeof spiram);
    memset(vram, 0, sizeof vram);
    PetStorageSetSpiRamState(1U, 1U);
    PetEmuInit(e, c, PET_MAX_RAM_SIZE, PET_ROM_VERSION_2, PET_CHARSET_1);
}



static int test_deferred_cpu_cycle_commit(void)
{
    PetEmu emu;
    PetCpu cpu;
    u32 before;
    u8 step;

    init_pet(&emu, &cpu);
    before = cpu.cycles;
    step = PetCpuStep(&cpu);
    if (cpu.cycles != before) {
        puts("FAIL: PetCpuStep still writes the 32-bit absolute cycle counter");
        return 0;
    }
    emu.io_pending_cycles = (u16)(emu.io_pending_cycles + step);
    PetIoFlushPending(&emu);
    if (cpu.cycles != before + step) {
        puts("FAIL: synchronization did not commit deferred CPU cycles");
        return 0;
    }

    puts("deferred absolute CPU-cycle commit: PASS");
    return 1;
}

static int test_basic_keyboard_hold(void)
{
    PetEmu emu;
    PetCpu cpu;
    int frame;

    init_pet(&emu, &cpu);
    for (frame = 0; frame < 120 && !basic_ready(&emu, &cpu); frame++) {
        PetEmuRunVBlank(&emu);
    }
    if (!basic_ready(&emu, &cpu)) {
        puts("FAIL: keyboard test could not reach ROM-2 BASIC ready state");
        return 0;
    }

    /* The first editable BASIC line begins at visible screen cell 200. */
    if (vram[200] != 0x20U) {
        printf("FAIL: keyboard test expected blank cursor cell, got $%02X\n", vram[200]);
        return 0;
    }

    PetKeyboardInjectAscii(&emu, (u8)'a');
    for (frame = 0; frame < 4; frame++) {
        PetEmuRunVBlank(&emu);
    }

    /* PET unshifted A is screen code $01. */
    if (vram[200] != 0x01U) {
        printf("FAIL: injected A was missed by ROM keyboard scanner (cell=$%02X)\n", vram[200]);
        return 0;
    }

    puts("ROM-2 BASIC keyboard hold/injection: PASS");
    return 1;
}


static int test_basic_keyboard_number_punctuation(void)
{
    static const char digits[] = "1234567890";
    static const char punct[] = "!\"#$%&'()*+,-./:;<=>?";
    PetEmu emu;
    PetCpu cpu;
    int frame;
    unsigned i;
    u16 pos;

    init_pet(&emu, &cpu);
    for (frame = 0; frame < 120 && !basic_ready(&emu, &cpu); frame++) {
        PetEmuRunVBlank(&emu);
    }
    if (!basic_ready(&emu, &cpu)) {
        puts("FAIL: number/punctuation test could not reach ROM-2 BASIC ready state");
        return 0;
    }

    pos = 200U;
    for (i = 0U; digits[i] != 0; i++) {
        PetKeyboardInjectAscii(&emu, (u8)digits[i]);
        for (frame = 0; frame < 4; frame++) PetEmuRunVBlank(&emu);
        if (vram[pos] != (u8)digits[i]) {
            printf("FAIL: PET digit %c produced screen code $%02X at %u\n",
                   digits[i], vram[pos], (unsigned)pos);
            return 0;
        }
        pos++;
    }

    /* Start with a fresh BASIC line so the punctuation set fits comfortably. */
    init_pet(&emu, &cpu);
    for (frame = 0; frame < 120 && !basic_ready(&emu, &cpu); frame++) {
        PetEmuRunVBlank(&emu);
    }
    pos = 200U;
    for (i = 0U; punct[i] != 0; i++) {
        PetKeyboardInjectAscii(&emu, (u8)punct[i]);
        for (frame = 0; frame < 4; frame++) PetEmuRunVBlank(&emu);
        if (vram[pos] != ((u8)punct[i] & 0x3FU)) {
            printf("FAIL: PET punctuation %c produced screen code $%02X, expected $%02X\n",
                   punct[i], vram[pos], ((u8)punct[i] & 0x3FU));
            return 0;
        }
        pos++;
    }

    puts("ROM-2 BASIC number/punctuation matrix: PASS");
    return 1;
}

static int test_full_video_ram_window(void)
{
    PetEmu emu;
    PetCpu cpu;
    u16 i;

    init_pet(&emu, &cpu);
    for (i = 0U; i < PET_VIDRAM_SIZE; i++) {
        if (vram[i] != 0x20U) {
            printf("FAIL: PET screen clear byte %u = $%02X\n", (unsigned)i, vram[i]);
            return 0;
        }
    }

    palette[0] = 0x12U;
    palette[1] = 0x34U;
    palette[2] = 0x56U;
    palette[3] = 0x78U;
    for (i = PET_SCREEN_CELLS; i < PET_VIDRAM_SIZE; i++) {
        u8 value = (u8)(0xA0U + (u8)(i - PET_SCREEN_CELLS));
        PetWrite(&emu, (u16)(PET_VIDRAM_ADDR + i), value);
        if (PetRead(&emu, (u16)(PET_VIDRAM_ADDR + i)) != value || vram[i] != value) {
            printf("FAIL: PET hidden screen byte %u did not round-trip\n", (unsigned)i);
            return 0;
        }
    }
    if (palette[0] != 0x12U || palette[1] != 0x34U ||
        palette[2] != 0x56U || palette[3] != 0x78U) {
        puts("FAIL: hidden PET screen writes corrupted video state canary");
        return 0;
    }

    puts("full 1024-byte PET screen-RAM window: PASS");
    return 1;
}

static int test_two_way_cache(void)
{
    PetEmu emu;
    PetCpu cpu;
    const u16 a = 0x0400U;
    const u16 b = 0x0500U;
    const u16 c = 0x0600U;

    init_pet(&emu, &cpu);
    if (sizeof(emu.cache_data) != 512U) {
        printf("FAIL: cache data is %u bytes, expected 512\n", (unsigned)sizeof(emu.cache_data));
        return 0;
    }

    /* All three addresses map to set 0; two must coexist before the third evicts. */
    PetWrite(&emu, a, 0x11U);
    PetWrite(&emu, b, 0x22U);
    if (PetRead(&emu, a) != 0x11U || PetRead(&emu, b) != 0x22U) {
        puts("FAIL: two-way cache could not retain both ways of one set");
        return 0;
    }

    /* Touch A last, then C should evict/write back B. */
    (void)PetRead(&emu, a);
    PetWrite(&emu, c, 0x33U);
    if (spiram[b] != 0x22U) {
        printf("FAIL: dirty victim B was not written back (got $%02X)\n", spiram[b]);
        return 0;
    }

    PetCacheFlushAll(&emu);
    if (spiram[a] != 0x11U || spiram[b] != 0x22U || spiram[c] != 0x33U) {
        puts("FAIL: cache flush did not preserve dirty data");
        return 0;
    }

    PetCacheInvalidateAll(&emu);
    if (PetRead(&emu, a) != 0x11U || PetRead(&emu, b) != 0x22U || PetRead(&emu, c) != 0x33U) {
        puts("FAIL: cache refill did not reproduce SPI-RAM contents");
        return 0;
    }

    puts("16x32-byte two-way SPI-RAM cache: PASS");
    return 1;
}

static void reference_io_advance(PetEmu* emu, u8 cycles)
{
    PetIo* io = &emu->io;

    while (cycles != 0U) {
        cycles--;

        io->video_cycle++;
        if (io->video_cycle == 5000U) {
            PetIoSync(emu, 0U);
        } else if (io->video_cycle >= PET_CYCLES_PER_VBLANK) {
            PetIoSync(emu, 1U);
            io->video_cycle = 0U;
        }

        if (io->via_t1cl-- == 0U) {
            if (io->via_t1ch-- == 0U) {
                if ((io->via_acr & 0x40U) != 0U) {
                    io->via_t1cl = io->via_t1ll;
                    io->via_t1ch = io->via_t1lh;
                    io->via_t1_1shot = 1U;
                }
                if (io->via_t1_1shot != 0U) {
                    io->via_ifr |= 0x40U;
                    if ((io->via_ier & 0x40U) != 0U) {
                        PetIoUpdateIrq(emu);
                    }
                    io->via_t1_1shot = 0U;
                }
            }
        }

        if (((io->via_acr & 0x20U) == 0U) && (io->via_t2cl-- == 0U)) {
            if (io->via_t2ch-- == 0U) {
                if (io->via_t2_1shot != 0U) {
                    io->via_ifr |= 0x20U;
                    if ((io->via_ier & 0x20U) != 0U) {
                        PetIoUpdateIrq(emu);
                    }
                    io->via_t2_1shot = 0U;
                }
            }
        }
    }
}

static int test_rom2_idle_skip_equivalence(void)
{
    PetEmu fast;
    PetEmu ref;
    PetCpu fast_cpu;
    PetCpu ref_cpu;
    u16 skipped;
    u16 ref_cycles;
    unsigned i;

    init_pet(&fast, &fast_cpu);
    init_pet(&ref, &ref_cpu);

    fast_cpu.pc = PET_ROM2_IDLE_PC;
    ref_cpu.pc = PET_ROM2_IDLE_PC;
    fast_cpu.a = ref_cpu.a = 0x5AU;
    fast_cpu.p = ref_cpu.p = (u8)(P_C | P_I | P_D | P_V | P_N | P_1);
    fast.fast_ram[PET_ROM2_IDLE_KEY_ZP] = 0U;
    ref.fast_ram[PET_ROM2_IDLE_KEY_ZP] = 0U;
    fast.fast_ram[PET_ROM2_IDLE_COPY_ZP] = 0xA5U;
    ref.fast_ram[PET_ROM2_IDLE_COPY_ZP] = 0xA5U;
    fast.irq_signal = ref.irq_signal = 0U;
    fast.nmi_signal = ref.nmi_signal = 0U;

    skipped = PetCpuTryRom2IdleSkip(&fast, 900U);
    ref_cycles = 0U;
    for (i = 0U; i < 300U; i++) {
        ref_cycles = (u16)(ref_cycles + PetCpuStep(&ref_cpu));
    }

    if (skipped != 900U || ref_cycles != 900U ||
        fast_cpu.a != ref_cpu.a || fast_cpu.p != ref_cpu.p ||
        fast_cpu.sp != ref_cpu.sp || fast_cpu.pc != ref_cpu.pc ||
        memcmp(fast.fast_ram, ref.fast_ram, PET_FAST_RAM_SIZE) != 0) {
        printf("FAIL: ROM-2 idle skip diverged (skip=%u ref=%u pc=$%04X/$%04X)\n",
               (unsigned)skipped, (unsigned)ref_cycles,
               fast_cpu.pc, ref_cpu.pc);
        return 0;
    }

    puts("ROM-2 exact 9-cycle idle-loop folding: PASS");
    return 1;
}

static int test_batched_io_advance(void)
{
    unsigned long rng = 0x31415926UL;
    unsigned n;

    for (n = 0U; n < 2000U; n++) {
        PetEmu fast;
        PetEmu ref;
        u8 cycles;
        unsigned i;
        u8* p;

        memset(&fast, 0, sizeof fast);
        p = (u8*)&fast.io;
        for (i = 0U; i < sizeof fast.io; i++) {
            rng = rng * 1664525UL + 1013904223UL;
            p[i] = (u8)(rng >> 24);
        }
        rng = rng * 1664525UL + 1013904223UL;
        fast.io.video_cycle = (u16)(rng % PET_CYCLES_PER_VBLANK);
        fast.io.via_ier |= 0x80U;
        fast.key_pending = 0U;
        fast.irq_signal = 0U;
        ref = fast;

        cycles = (u8)((n & 7U) + 1U);
        PetIoAdvance(&fast, cycles);
        reference_io_advance(&ref, cycles);

        if (memcmp(&fast.io, &ref.io, sizeof(PetIo)) != 0 || fast.irq_signal != ref.irq_signal) {
            printf("FAIL: batched I/O advance diverged at vector %u, cycles=%u\n", n, cycles);
            return 0;
        }
    }

    puts("batched VIA/video cycle advance equivalence: PASS");
    return 1;
}

static int test_petrobots_runtime_d64_load(PetD64* d64)
{
    PetD64DirEntry entry;
    PetEmu emu;
    PetCpu cpu;
    u16 load_addr, end_addr;
    int frame;

    runtime_d64 = *d64;
    runtime_d64_ready = 1U;
    runtime_load_count = 0U;
    runtime_last_name[0] = 0;

    if (!PetD64ReadDirectoryEntry(d64, 0U, &entry)) return 0;
    init_pet(&emu, &cpu);
    for (frame = 0; frame < 120 && !basic_ready(&emu, &cpu); frame++) {
        PetEmuRunVBlank(&emu);
    }
    if (!basic_ready(&emu, &cpu)) {
        puts("FAIL: runtime-load test could not reach BASIC");
        return 0;
    }
    if (!PetD64LoadPrgToEmu(d64, &entry, &emu, 1U, &load_addr, &end_addr)) return 0;

    PetKeyboardInjectAscii(&emu, (u8)'r');
    for (frame = 0; frame < 4; frame++) PetEmuRunVBlank(&emu);
    PetKeyboardInjectAscii(&emu, (u8)'u');
    for (frame = 0; frame < 4; frame++) PetEmuRunVBlank(&emu);
    PetKeyboardInjectAscii(&emu, (u8)'n');
    for (frame = 0; frame < 4; frame++) PetEmuRunVBlank(&emu);
    PetKeyboardInjectAscii(&emu, 13U);
    for (frame = 0; frame < 120; frame++) PetEmuRunVBlank(&emu);

    if (runtime_load_count == 0U || strcmp(runtime_last_name, "TILESET.PET") != 0) {
        printf("FAIL: PETROBOTS runtime LOAD trap not reached (count=%u name=%s)\n",
               runtime_load_count, runtime_last_name);
        return 0;
    }
    if (PetRead(&emu, 0x5000U) != 0xAAU) {
        printf("FAIL: TILESET.PET was not installed at $5000 (got $%02X)\n", PetRead(&emu, 0x5000U));
        return 0;
    }
    if (cpu.jammed != 0U || (cpu.pc >= 0xE29DU && cpu.pc <= 0xE2A1U)) {
        printf("FAIL: PETROBOTS returned to BASIC after runtime LOAD (PC=$%04X)\n", cpu.pc);
        return 0;
    }

    printf("PETROBOTS runtime D64 LOAD: %s -> $5000 PASS (PC=$%04X)\n",
           runtime_last_name, cpu.pc);
    return 1;
}

int main(void)
{
    static const unsigned expected_stream[4] = { 16865U, 2818U, 8962U, 8962U };
    FILE* f;
    long size;
    FileCtx ctx;
    PetD64 d64;
    unsigned i;

    if (!test_deferred_cpu_cycle_commit()) {
        return 19;
    }

    if (!test_two_way_cache()) {
        return 15;
    }

    if (!test_batched_io_advance()) {
        return 16;
    }

    if (!test_rom2_idle_skip_equivalence()) {
        return 20;
    }

    if (!test_basic_keyboard_hold()) {
        return 13;
    }

    if (!test_basic_keyboard_number_punctuation()) {
        return 14;
    }

    if (!test_full_video_ram_window()) {
        return 12;
    }

    f = fopen("../default/petrobots-shareware v1.1.d64", "rb");
    if (f == 0) {
        puts("FAIL: cannot open bundled D64 (run from tests/)");
        return 2;
    }
    fseek(f, 0, SEEK_END);
    size = ftell(f);
    rewind(f);
    ctx.f = f;
    PetD64Init(&d64, read_at, &ctx, (u32)size);
    runtime_d64 = d64;
    runtime_d64_ready = 1U;

    if (!test_petrobots_runtime_d64_load(&d64)) return 19;

    for (i = 0U; i < 4U; i++) {
        PetD64DirEntry entry;
        PetEmu emu;
        PetCpu cpu;
        u16 load_addr, end_addr;
        unsigned stream;

        if (!PetD64ReadDirectoryEntry(&d64, (u8)i, &entry)) return 3;
        init_pet(&emu, &cpu);
        if (!PetD64LoadPrgToEmu(&d64, &entry, &emu, 1U, &load_addr, &end_addr)) return 4;
        if (end_addr > emu.ram_size) {
            printf("FAIL: %s requires RAM through $%04X but PET has only $%04X bytes\n",
                   entry.name, end_addr, emu.ram_size);
            return 17;
        }
        stream = (unsigned)(end_addr - load_addr) + 2U;
        printf("%s: %u bytes %s\n", entry.name, stream,
               stream == expected_stream[i] ? "PASS" : "FAIL");
        if (stream != expected_stream[i]) return 5;
    }

    {
        PetD64DirEntry entry;
        PetEmu emu;
        PetCpu cpu;
        u16 load_addr, end_addr;
        uint32_t before, after;
        int frame;

        if (!PetD64ReadDirectoryEntry(&d64, 0U, &entry)) return 6;

        init_pet(&emu, &cpu);
        if (!PetD64LoadPrgToEmu(&d64, &entry, &emu, 1U, &load_addr, &end_addr)) return 7;
        before = fnv1a(&emu, load_addr, (u16)(end_addr - load_addr));
        for (frame = 0; frame < 60; frame++) PetEmuRunVBlank(&emu);
        after = fnv1a(&emu, load_addr, (u16)(end_addr - load_addr));
        if (before == after) {
            puts("FAIL: pre-boot load unexpectedly survived cold start");
            return 8;
        }
        puts("pre-boot clobber detection: PASS");

        init_pet(&emu, &cpu);
        for (frame = 0; frame < 120 && !basic_ready(&emu, &cpu); frame++) {
            PetEmuRunVBlank(&emu);
        }
        if (!basic_ready(&emu, &cpu)) {
            puts("FAIL: ROM-2 BASIC ready state not reached");
            return 9;
        }
#if (PET_FAST_COLD_START != 0)
        if (frame > 4) {
            printf("FAIL: fast cold start took %d frames (expected <= 4)\n", frame);
            return 18;
        }
#endif
        printf("ROM-2 BASIC ready: frame %d PC=$%04X PASS\n", frame, cpu.pc);
        if (!PetD64LoadPrgToEmu(&d64, &entry, &emu, 1U, &load_addr, &end_addr)) return 10;
        before = fnv1a(&emu, load_addr, (u16)(end_addr - load_addr));
        for (frame = 0; frame < 10; frame++) PetEmuRunVBlank(&emu);
        after = fnv1a(&emu, load_addr, (u16)(end_addr - load_addr));
        if (before != after || read_word(&emu, 0x0028U) != 0x0401U || read_word(&emu, 0x002AU) != end_addr) {
            puts("FAIL: deferred load was not stable");
            return 11;
        }
        printf("deferred PETROBOTS load $%04X-$%04X: PASS\n", load_addr, end_addr);
    }

    fclose(f);
    return 0;
}
