/* Headless CUzeBox harness for Jump'n Bump Mode-18 timing checks.
 * usage: jnbsim game.hex frames loading_raster_addr [input_mode] [ppm_prefix] [ppm_every]
 *  input_mode: 0 idle P0, 1 pseudo-random P0 play
 * Reports per-run: commit start/end pulse numbers, overrun fields, sync errors. */
#include "cu_types.h"
#include "cu_avr.h"
#include "cu_ctr.h"
#include "cu_hfile.h"
#include "cu_spi.h"
#include "cu_spir.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void dump_ppm(const char *fn, uint8 rows[][2032], int nrows)
{
    FILE *f = fopen(fn, "wb");
    if(!f) return;
    fprintf(f, "P6\n%d %d\n255\n", 508, nrows);
    for(int y = 0; y < nrows; ++y)
        for(int x = 0; x < 508; ++x){
            uint8 c = rows[y][x * 4];
            uint8 r = (uint8)(((c >> 0) & 7) * 255 / 7);
            uint8 g = (uint8)(((c >> 3) & 7) * 255 / 7);
            uint8 b = (uint8)(((c >> 6) & 3) * 255 / 3);
            fputc(r, f); fputc(g, f); fputc(b, f);
        }
    fclose(f);
}

static uint8 shot[272][2032];

extern unsigned *jnb_prof_hist; extern unsigned jnb_prof_mask; extern unsigned jnb_min_sp; extern unsigned jnb_pc_watch, jnb_pc_n, jnb_pc_cyc[4096], jnb_pc_id[4096], jnb_pc_list[16], jnb_pc_nw;
int main(int argc, char **argv)
{
    if(getenv("JNB_IPROF")){ jnb_prof_hist = calloc(32768, sizeof(unsigned)); jnb_prof_mask = (unsigned)strtoul(getenv("JNB_IPROF_MASK")?getenv("JNB_IPROF_MASK"):"0x70",0,0); }
    if(argc < 4){ fprintf(stderr, "usage\n"); return 2; }
    unsigned frames = (unsigned)atoi(argv[2]);
    unsigned lr = (unsigned)strtoul(argv[3], 0, 0);
    int mode = argc > 4 ? atoi(argv[4]) : 0;
    const char *ppm = argc > 5 ? argv[5] : 0;
    unsigned every = argc > 6 ? (unsigned)atoi(argv[6]) : 0;
    unsigned extra = argc > 7 ? (unsigned)strtoul(argv[7], 0, 0) : 0; /* optional SRAM byte to histogram */
    cu_state_cpu_t *cpu = cu_avr_get_state();
    memset(cpu->crom, 0xff, sizeof(cpu->crom));
    if(!cu_hfile_load(argv[1], cpu->crom)){ fprintf(stderr, "hex load fail\n"); return 2; }
    cu_avr_autofuse(FALSE);
    cu_avr_reset();
    cu_ctr_setsnes(0, 0);

    unsigned frame = 0, syncerr = 0, overrun_fields = 0, commits = 0;
    unsigned max_end = 0, end_hist[300] = {0};
    unsigned prev = 0, start_pno = 0, last_pno = 0, raster_rows_this = 0;
    unsigned black_rows = 0;
    unsigned lfsr = 0x1234, pad = 0, hold = 0;
    unsigned ehist[256] = {0};
    while(frame < frames){
        auint r = cu_avr_run();
        if(r & CU_SYNCERR) ++syncerr;
        const cu_row_t *row = cu_avr_get_row();
        unsigned pno = row->pno;
        {
            extern unsigned jnb_tr_on, jnb_tr_n, jnb_tr_pc[], jnb_tr_cy[]; extern unsigned char jnb_tr_sr[];
            const char *tf = getenv("JNB_TRF"), *tp = getenv("JNB_TRP");
            if(tf && tp && frame == (unsigned)atoi(tf)){
                unsigned p0 = (unsigned)atoi(tp);
                if(pno + 3 == p0){ jnb_tr_on = 1; jnb_tr_n = 0; }
                if(pno == p0 + 1 && jnb_tr_on){
                    jnb_tr_on = 0;
                    /* report longest runs with I flag clear, with start pc */
                    unsigned best = 0, bs = 0, run0 = 0; int inrun = 0;
                    for(unsigned i = 0; i < jnb_tr_n; ++i){
                        int clr = !(jnb_tr_sr[i] & 0x80);
                        if(clr && !inrun){ inrun = 1; run0 = i; }
                        if(!clr && inrun){ inrun = 0; unsigned len = jnb_tr_cy[i] - jnb_tr_cy[run0]; if(len > best){ best = len; bs = run0; } }
                    }
                    printf("trace %u instr; longest I-clear run %u cycles starting pc=%05x\n", jnb_tr_n, best, jnb_tr_pc[bs]*2);
                    FILE *f = fopen("/tmp/trace.txt","w"); for(unsigned i=0;i<jnb_tr_n;i++) fprintf(f,"%u %05x %02x\n", jnb_tr_cy[i], jnb_tr_pc[i]*2, jnb_tr_sr[i]); fclose(f);
                }
            }
        }
        {
            extern unsigned jnb_spi_log, jnb_spi_logn, jnb_spi_logc[512], jnb_spi_logv[512], jnb_spi_logp[512];
            const char *lf = getenv("JNB_SPILOGF"), *lp = getenv("JNB_SPILOGP");
            if(lf && lp && frame == (unsigned)atoi(lf)){
                if(pno + 1 == (unsigned)atoi(lp)){ jnb_spi_log = 1; jnb_spi_logn = 0; }
                else if(jnb_spi_log && pno == (unsigned)atoi(lp)){
                    jnb_spi_log = 0;
                    for(unsigned i = 0; i < jnb_spi_logn; ++i)
                        printf("spi %3u +%5u pc=%05x tx=%02x rx=%02x\n", i, i ? jnb_spi_logc[i]-jnb_spi_logc[i-1] : 0, jnb_spi_logp[i]*2, jnb_spi_logv[i] >> 8, jnb_spi_logv[i] & 0xff);
                }
            }
        }
        unsigned v = cpu->sram[lr & 0xfffu];
        if(v && !prev) start_pno = pno;
        if(!v && prev){
            ++commits;
            unsigned end = pno;
            if(getenv("JNB_TRACE") && commits < 40) printf("commit %u frame %u rise %u fall %u\n", commits, frame, start_pno, pno);
            if(end < 300) end_hist[end]++;
            if(end > max_end && end < 300) max_end = end;
        }
        if(v) ++raster_rows_this;
        {
            static unsigned pm = 0, plog = 0;
            static unsigned wait_hist[300];
            unsigned m = cpu->iors[0x3E];
            static FILE *pcf = 0;
            if(getenv("JNB_PCPROF")){
                if(!pcf) pcf = fopen(getenv("JNB_PCPROF"), "w");
                fprintf(pcf, "%u %x\n", m, cpu->pc);
            }
            static unsigned crow = 0, cmax = 0, csum = 0, ccnt = 0, inside = 0;
            if(m >= 4 && m <= 7){ ++crow; inside = 1; }
            else if(inside){ inside = 0; csum += crow; ++ccnt; if(crow > cmax) cmax = crow; crow = 0; }
            if(frame + 1 == frames && (r & CU_GET_FRAME) && ccnt) printf("commit lines avg=%.1f max=%u n=%u\n", (double)csum / ccnt, cmax, ccnt);
            if(m != pm){
                if(getenv("JNB_PTRACE") && plog < 80){ printf("f%u pno %u marker %u->%u\n", frame, pno, pm, m); ++plog; }
                if(m == 3 && pno < 300) wait_hist[pno]++;
                pm = m;
            }
            if(frame + 1 == frames && (r & CU_GET_FRAME)){
                printf("wait-entry pno histogram:");
                for(unsigned i = 0; i < 300; ++i) if(wait_hist[i]) printf(" %u:%u", i, wait_hist[i]);
                printf("\n");
            }
        }
        prev = v;
        if(pno < 272) memcpy(shot[pno], row->pixels, 2032);
        if(getenv("JNB_DUMPEVERY") && pno == 36 && frame % (unsigned)atoi(getenv("JNB_DUMPEVERY")) == 0 && frame){
            char fn[64]; snprintf(fn, sizeof fn, "/tmp/dumps/sram_%u.bin", frame);
            FILE *df = fopen(fn,"wb"); fwrite(cpu->sram,1,4096,df); fclose(df);
        }
        if(getenv("JNB_DUMPF") && frame == (unsigned)atoi(getenv("JNB_DUMPF")) && pno == 36){
            FILE *df = fopen("/tmp/dump_sram.bin","wb"); fwrite(cpu->sram,1,4096,df); fclose(df);
        }
        (void)start_pno;
        if(r & CU_GET_FRAME){
            if(getenv("JNB_PCW")){
                unsigned target = (unsigned)atoi(getenv("JNB_PCWF"));
                if(frame + 1 == target){
                    char buf[256]; strncpy(buf, getenv("JNB_PCW"), 255); buf[255] = 0;
                    jnb_pc_nw = 0;
                    for(char *t = strtok(buf, ","); t && jnb_pc_nw < 16; t = strtok(0, ",")) jnb_pc_list[jnb_pc_nw++] = (unsigned)strtoul(t,0,0) >> 1;
                    jnb_pc_watch = 1; jnb_pc_n = 0;
                }
                if(frame == target){
                    jnb_pc_watch = 0;
                    FILE *tf = fopen("/tmp/pctrace.txt", "w");
                    for(unsigned i = 0; i < jnb_pc_n; ++i) fprintf(tf, "%u %u\n", jnb_pc_id[i], jnb_pc_cyc[i]);
                    fclose(tf);
                    printf("pc trace: %u hits -> /tmp/pctrace.txt\n", jnb_pc_n);
                }
            }
            if(getenv("JNB_DUMPEVERY") && frame % (unsigned)atoi(getenv("JNB_DUMPEVERY")) == 0 && frame){
                char fn[64]; snprintf(fn, sizeof fn, "/tmp/dumps/rows_%u.bin", frame);
                FILE *df = fopen(fn,"wb"); fwrite(shot,1,sizeof(shot),df); fclose(df);
            }
            if(getenv("JNB_DUMPF") && frame == (unsigned)atoi(getenv("JNB_DUMPF"))){
                FILE *df = fopen("/tmp/dump_spi.bin","wb"); fwrite(cu_spir_get_state()->ram,1,0x20000,df); fclose(df);
                df = fopen("/tmp/dump_rows.bin","wb"); fwrite(shot,1,sizeof(shot),df); fclose(df);
                printf("dumped frame %u\n", frame);
            }
            if(getenv("JNB_SYNCALL")){
                static unsigned bad_frames = 0, first_bad = 0;
                const cu_frameinfo_t *fi = cu_avr_get_frameinfo();
                unsigned nb = 0;
                for(unsigned i = 0; i < 271; ++i){
                    if(fi->pulse[i].rise == CU_NOSYNC && fi->pulse[i].fall == CU_NOSYNC) continue;
                    if((fi->pulse[i].rise != CU_NOSYNC && fi->pulse[i].rise) || (fi->pulse[i].fall != CU_NOSYNC && fi->pulse[i].fall)) ++nb;
                }
                if(nb && frame > 2){ ++bad_frames; if(!first_bad) first_bad = frame;
                    static unsigned hist[271]; static int maxdev = 0;
                    for(unsigned i = 0; i < 271; ++i){ int a = (fi->pulse[i].fall == CU_NOSYNC) ? 0 : (int)fi->pulse[i].fall; int b = (fi->pulse[i].rise == CU_NOSYNC) ? 0 : (int)fi->pulse[i].rise; if(a||b){ hist[i]++; if(abs(a)>maxdev) maxdev=abs(a); if(abs(b)>maxdev) maxdev=abs(b);} }
                    if(getenv("JNB_SYNCDETAIL") && bad_frames < 3){ printf("frame %u:", frame); for(unsigned i=0;i<271;i++) if(hist[i]) printf(" p%u", i); printf(" maxdev %d\n", maxdev); }
                }
                if(frame + 1 == frames) printf("frames with any sync deviation: %u (first %u)\n", bad_frames, first_bad);
            }
            if(getenv("JNB_SYNC") && (frame == (unsigned)atoi(getenv("JNB_SYNC")))){
                const cu_frameinfo_t *fi = cu_avr_get_frameinfo();
                printf("frame %u rowcdif=%d sync deviations (pulse: rise/fall cycles):\n", frame, (int)fi->rowcdif);
                unsigned shown = 0;
                for(unsigned i = 0; i < 271; ++i){
                    int ri = (int)fi->pulse[i].rise, fa = (int)fi->pulse[i].fall;
                    if(fi->pulse[i].rise == CU_NOSYNC && fi->pulse[i].fall == CU_NOSYNC) { if(shown < 400) { printf(" %u:NOSYNC", i); ++shown; } continue; }
                    if((ri || fa) && shown < 400){ printf(" %u:%d/%d", i, fi->pulse[i].rise == CU_NOSYNC ? 9999 : ri, fi->pulse[i].fall == CU_NOSYNC ? 9999 : fa); ++shown; }
                }
                printf("\n");
            }
            /* count field as overrun if loading raster stayed up for >40 rows */
            if(raster_rows_this > 40) ++overrun_fields;
            raster_rows_this = 0;
            if(extra) ehist[cpu->sram[extra & 0xfffu]]++;
            ++frame;
            if(mode == 1){
                if(hold == 0){
                    lfsr = lfsr * 1103515245u + 12345u;
                    unsigned k = (lfsr >> 16) % 6;
                    pad = (k == 0) ? 0 : (k <= 2) ? (1u << 6) : (k <= 4) ? (1u << 7) : 0;
                    if((lfsr >> 8) & 1) pad |= (1u << 4); /* up */
                    hold = 8 + ((lfsr >> 20) & 31);
                }
                --hold;
                /* jump edge: release up every few frames */
                cu_ctr_setsnes(0, (hold & 3) == 0 ? (pad & ~(1u << 4)) : pad);
            }
            {
                static unsigned shots = 0;
                const char *wa = getenv("JNB_SHOT_WHEN");
                if(ppm && wa && shots < 12 && (frame & (getenv("JNB_SHOT_EVERY1") ? 0 : 3)) == 0 && cpu->sram[strtoul(wa,0,0) & 0xfffu] != (getenv("JNB_SHOT_NOT") ? (unsigned)atoi(getenv("JNB_SHOT_NOT")) : 0xffu)){
                    char fn[256]; snprintf(fn, sizeof fn, "%s_g%02u_%05u.ppm", ppm, shots, frame); dump_ppm(fn, shot, 272); ++shots;
                }
            }
            if(ppm && every && frame % every == 0){
                char fn[256];
                snprintf(fn, sizeof fn, "%s_%05u.ppm", ppm, frame);
                dump_ppm(fn, shot, 272);
            }
            (void)last_pno; (void)black_rows;
        }
    }
    if(jnb_prof_hist){ FILE *pf = fopen(getenv("JNB_IPROF"), "w"); for(unsigned i=0;i<32768;i++) if(jnb_prof_hist[i]) fprintf(pf, "%x %u\n", i, jnb_prof_hist[i]); fclose(pf); }
    { extern unsigned jnb_spi_wcol, jnb_spi_wcol_last, jnb_spi_early; printf("spi write-collisions=%u (last %u cycles early) reads-during-transfer=%u\n", jnb_spi_wcol, jnb_spi_wcol_last, jnb_spi_early); }
    printf("min_sp=0x%x\n", jnb_min_sp);
    printf("frames=%u commits=%u overrun_fields=%u syncerr=%u max_commit_end_pno=%u\n",
           frames, commits, overrun_fields, syncerr, max_end);
    printf("commit end pno histogram:");
    for(unsigned i = 0; i < 300; ++i) if(end_hist[i]) printf(" %u:%u", i, end_hist[i]);
    printf("\n");
    if(extra){ printf("extra hist:"); for(unsigned i=0;i<256;i++) if(ehist[i]) printf(" %u:%u", i, ehist[i]); printf("\n"); }
    return 0;
}
