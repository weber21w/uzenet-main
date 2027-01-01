/* Strict experimental clock evaluation against original numeric fixtures.
 * Initial state/cache/beam and external raw controls are supplied. Subsequent
 * clocks and gameplay state are computed, never restored. Aggregate cadence
 * similarity is reported separately from exact retained-state comparison. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include "game.h"

extern uint32_t model_ro_base, model_fault;
extern uint8_t host_input[28], native_initialized, native_humans, native_start_block;
extern uint8_t native_finished, native_period_pending, native_pause_state, native_field_phase;
extern uint16_t native_music_left, native_stream_left;
extern uint32_t native_sim_fields, native_beam_cyc;
void native_stream_restore(uint16_t);
void native_control_restore(uint16_t);
void native_timing_restore(uint8_t);
void native_fieldticks(uint16_t);
void native_beam_reset(uint32_t init_beam);
void beam_warm_cache_from_g(void);
void beam_step_zero(void);
void beam_step_one(void);

struct replay_field {char name[33];unsigned at,n;};
static struct replay_field fields[256];
static uint8_t *expected_rows;
static unsigned *reference_frames;
uint16_t replay_fifth_pad;
static uint16_t *reference_vc;
static unsigned cmp_nf,cmp_bytes,cmp_steps,checking_step,initialization_mismatches;
static int first_state_diff=-1,first_gameplay_diff=-1;
static char first_detail[2048],gameplay_detail[2048];
void nhl_beam_trace(unsigned tag){
 if(checking_step>8)return;
 static FILE *trace;
 if(!trace){const char *p=getenv("NH47_STAGE_TRACE");if(!p)return;trace=fopen(p,"w");fprintf(trace,"step,tag,vcount,beam\n");}
 fprintf(trace,"%u,%u,%u,%u\n",checking_step,tag,g.Vcount[0],native_beam_cyc);
}
static unsigned is_gameplay(const char *n){
 static const char *names[]={"seed","gameclock","Xpos","Ypos","Xvel","Yvel","Xfrac","Yfrac","puckz","puckvz","puckvx","puckvy","puckc","assnum","asscur","playerpad","PadControlObj","tmscore","gmclock","frame","goalieflags","passwait"};
 for(unsigned i=0;i<sizeof(names)/sizeof(names[0]);i++)if(!strcmp(n,names[i]))return 1;
 return 0;
}
void nhl_beam_phase_end(void){
 if(checking_step>=cmp_steps)return;
 unsigned at=0,errors=0,play_errors=0,details=0,play_details=0;
 char detail[2048]="",play_detail[2048]="";
 if(g.Vcount[0]!=reference_vc[checking_step]){errors++;snprintf(detail,sizeof(detail),"Vcount:%u/%u",g.Vcount[0],reference_vc[checking_step]);details++;}
 for(unsigned i=0;i<cmp_nf;i++){
  for(unsigned k=0;k<fields[i].n;k++){
   unsigned mask=(!strcmp(fields[i].name,"sflags")&&!k)?0xef:0xff;
   unsigned got=!strcmp(fields[i].name,"native_stream_left")?((uint8_t*)&native_stream_left)[k]:((uint8_t*)&g)[fields[i].at+k];
   unsigned want=expected_rows[checking_step*cmp_bytes+at+k];
   if((got^want)&mask){
    errors++;
    if(details<8){size_t n=strlen(detail);snprintf(detail+n,sizeof(detail)-n,"%s%.32s+%u:%02x/%02x",details?";":"",fields[i].name,k,got,want);details++;}
    if(is_gameplay(fields[i].name)){play_errors++;if(play_details<8){size_t n=strlen(play_detail);snprintf(play_detail+n,sizeof(play_detail)-n,"%s%.32s+%u:%02x/%02x",play_details?";":"",fields[i].name,k,got,want);play_details++;}}
   }
  }at+=fields[i].n;
 }
 if(!checking_step)initialization_mismatches=errors;
 if(errors&&first_state_diff<0){first_state_diff=checking_step;snprintf(first_detail,sizeof(first_detail),"%s",detail);}
 if(play_errors&&first_gameplay_diff<0){first_gameplay_diff=checking_step;snprintf(gameplay_detail,sizeof(gameplay_detail),"%s",play_detail);}
}
static uint8_t *ro;
static unsigned ro_size;
int __flash_read(unsigned off, void *out, unsigned n) {
    if (off < 0x40000 || off - 0x40000 > ro_size || n > ro_size - (off - 0x40000)) return -1;
    memcpy(out, ro + off - 0x40000, n);
    return 0;
}
static unsigned word(const uint8_t *p) { return p[0] | ((unsigned)p[1] << 8); }
static unsigned dword(const uint8_t *p) { return word(p) | (word(p + 2) << 16); }

static double mean_d7(const unsigned c[5]) {
    unsigned n = c[1] + c[2] + c[3];
    if (!n) return 0.0;
    return (double)(c[1] * 1u + c[2] * 2u + c[3] * 3u) / (double)n;
}

static int run_case(const char *path, uint32_t step1_beam) {
    FILE *f = fopen(path, "rb");
    if (!f) { perror(path); return 2; }
    uint8_t h[32] = {0};
    if (fread(h, 1, 26, f) != 26) return 2;
    int is_ip46 = memcmp(h, "NH94IP46", 8) == 0;
    int is_it44 = memcmp(h, "NH94IT44", 8) == 0;
    if (!is_ip46 && !is_it44) return 2;
    if (is_ip46 && fread(h + 26, 1, 6, f) != 6) return 2;
    if (word(h + 8) != sizeof(g)) return 2;

    unsigned nf = word(h + 10), steps = word(h + 12);
    unsigned nlocked = word(h + 20), ncost = word(h + 22), ncalls = word(h + 24);
    unsigned nmi_pad_count = is_ip46 ? word(h + 26) : 0;
    unsigned resource_count = is_ip46 ? word(h + 28) : 0;

    struct G init_g;
    if (fread(&init_g, 1, sizeof(init_g), f) != sizeof(init_g)) return 2;


    if(!nf||nf>256||!steps)return 2;
    unsigned bytes = 0;
    int idx_d7 = -1, idx_seed = -1, idx_gm = -1, idx_gc = -1;
    for (unsigned i = 0; i < nf; i++) {
        uint8_t b[36];
        if (fread(b, 1, 36, f) != 36) return 2;
        memcpy(fields[i].name, b, 32); fields[i].name[32] = 0;
        fields[i].at = word(b + 32); fields[i].n = word(b + 34);
        if(fields[i].at>sizeof(g)||fields[i].n>sizeof(g)-fields[i].at)return 2;
        if (!strcmp(fields[i].name, "d7")) idx_d7 = (int)i;
        if (!strcmp(fields[i].name, "seed")) idx_seed = (int)i;
        if (!strcmp(fields[i].name, "gmclock")) idx_gm = (int)i;
        if (!strcmp(fields[i].name, "gameclock")) idx_gc = (int)i;
        bytes += fields[i].n;
    }
    if (resource_count) fseek(f, (long)(resource_count * 20), SEEK_CUR);
    uint16_t (*pad_by_vc)[5] = calloc(65536, sizeof(*pad_by_vc));
    if (nmi_pad_count) {
        for (unsigned i = 0; i < nmi_pad_count; i++) {
            uint16_t row[6];
            if (fread(row, 2, 6, f) != 6) return 2;
            for (int p = 0; p < 5; p++) pad_by_vc[row[0]][p] = row[1 + p];
        }
    }
    fseek(f, (long)(nlocked * 12 + ncost * 16 + ncalls * 12), SEEK_CUR);

    uint16_t *orig_d7 = calloc(steps, sizeof(uint16_t));
    uint16_t *orig_vc_end = calloc(steps, sizeof(uint16_t));reference_vc=orig_vc_end;
    uint16_t *orig_gm = calloc(steps, sizeof(uint16_t));
    uint32_t *orig_seed = calloc(steps, sizeof(uint32_t));
    if(!bytes||bytes>8192)return 2;
    uint8_t *expected = malloc(bytes);
    expected_rows=malloc((size_t)steps*bytes);reference_frames=calloc(steps,sizeof(unsigned));
    cmp_nf=nf;cmp_bytes=bytes;cmp_steps=steps;
    unsigned field_off_in_exp[256];
    for (unsigned i = 0, a = 0; i < nf; i++) { field_off_in_exp[i] = a; a += fields[i].n; }

    uint16_t prev_gc1 = init_g.gameclock[1];
    for (unsigned s = 0; s < steps; s++) {
        uint8_t b[28];
        if (fread(b, 1, 28, f) != 28) return 2;
        if (is_ip46) fseek(f, 20 * 12, SEEK_CUR);
        if (fread(expected, 1, bytes, f) != bytes) return 2;
        memcpy(expected_rows+(size_t)s*bytes,expected,bytes);reference_frames[s]=dword(b);
        orig_vc_end[s] = (uint16_t)word(b + 8);
        if (idx_d7 >= 0) orig_d7[s] = (uint16_t)word(expected + field_off_in_exp[idx_d7]);
        else if (s > 0) orig_d7[s] = (uint16_t)(orig_vc_end[s] - orig_vc_end[s - 1]);
        if (idx_gm >= 0) orig_gm[s] = (uint16_t)word(expected + field_off_in_exp[idx_gm]);
        else if (idx_gc >= 0) {
            uint16_t gc1 = (uint16_t)word(expected + field_off_in_exp[idx_gc] + 2);
            orig_gm[s] = (gc1 != prev_gc1) ? 0 : 1;
            prev_gc1 = gc1;
        }
        if (idx_seed >= 0) orig_seed[s] = dword(expected + field_off_in_exp[idx_seed]);
    }
    fclose(f);

    g = init_g;
    native_music_left = (uint16_t)word(h + 14);
    native_control_restore(native_music_left);
    native_timing_restore((uint8_t)word(h + 18));
    native_stream_restore(is_ip46 ? (uint16_t)word(h + 30) : 0);
    cf = (uint8_t)word(h + 16);
    native_initialized = native_humans = 1;
    native_start_block = native_finished = native_period_pending = native_pause_state = 0;
    model_fault = 0;
    memset(host_input, 0, sizeof(host_input));

    native_sim_fields = 0;
    uint16_t init_vc = g.Vcount[0];
    replay_fifth_pad=g.PadRaw1[4];beam_step_zero();
    {
        uint16_t gap = (uint16_t)(orig_vc_end[0] - g.Vcount[0]);
        if (gap && gap < 100) native_fieldticks(gap);
    }
    checking_step=0;nhl_beam_phase_end();
    native_beam_reset(step1_beam);
    beam_warm_cache_from_g();

    unsigned d7_live[5] = {0}, d7_stop[5] = {0}, fades[32] = {0}, n_fades = 0;
    unsigned first_live_field = 0, total_steps = 1;
    int first_rng_diff = -1;
    unsigned period_completed = 0;

    for (unsigned s = 1; s < steps + 6000; s++) {
        uint16_t vc_now = g.Vcount[0];
        if (is_ip46) {
            for (int p = 0; p < 4; p++) {
                uint16_t pv = pad_by_vc[vc_now][p];
                host_input[p * 2] = (uint8_t)(pv & 0xFF);
                host_input[p * 2 + 1] = (uint8_t)(pv >> 8);
            }
        }
        if(is_ip46)replay_fifth_pad=pad_by_vc[vc_now][4];
        uint16_t gm_before = g.gmclock;
        uint32_t sf_before = native_sim_fields;
        checking_step=s;beam_step_one();
        total_steps++;
        /* Later trajectories are no longer paired once the first retained
         * state diverges. Optional continuation is exploration, not proof. */
        if(first_state_diff>=0&&!getenv("NHL_TIMING_CONTINUE"))break;
        uint32_t step_fields = native_sim_fields - sf_before;
        if (model_fault) break;
        if (s < steps && first_rng_diff < 0) {
            uint32_t cur_seed = g.seed[0] | ((uint32_t)g.seed[1] << 16);
            if (cur_seed != orig_seed[s]) first_rng_diff = (int)s;
        }
        if (!first_live_field && !g.gmclock) first_live_field = native_sim_fields;
        if (g.gsp > 0) { period_completed = 1; break; }
        if (step_fields >= 20) {
            if (n_fades < 32) fades[n_fades++] = step_fields;
        } else if (g.d7 < 20) {
            unsigned b = g.d7 > 4 ? 4 : g.d7;
            if (!gm_before) d7_live[b]++; else d7_stop[b]++;
        }
    }

    unsigned orig_live[5] = {0}, orig_stop[5] = {0}, orig_fades[32] = {0}, n_orig_fades = 0, orig_first_live = 0;
    for (unsigned s = 1; s < steps; s++) {
        uint16_t gm_b = orig_gm[s - 1];
        if (!orig_first_live && !orig_gm[s]) orig_first_live = (uint16_t)(orig_vc_end[s] - init_vc);
        uint16_t fd = (uint16_t)(orig_vc_end[s] - orig_vc_end[s - 1]);
        if (fd >= 20) { if (n_orig_fades < 32) orig_fades[n_orig_fades++] = fd; }
        else if (orig_d7[s] < 20) {
            unsigned b = orig_d7[s] > 4 ? 4 : orig_d7[s];
            if (!gm_b) orig_live[b]++; else orig_stop[b]++;
        }
    }

    unsigned orig_total_fields = (uint16_t)(orig_vc_end[steps - 1] - init_vc);
    unsigned beam_total_fields = native_sim_fields;
    double live_beam = mean_d7(d7_live), live_orig = mean_d7(orig_live);
    double stop_beam = mean_d7(d7_stop), stop_orig = mean_d7(orig_stop);
    int fades_ok = (n_fades >= 1);
    for (unsigned i = 0; i < n_fades; i++) if (fades[i] < 28 || fades[i] > 36) fades_ok = 0;
    int first_live_diff = (int)first_live_field - (int)orig_first_live;
    if (first_live_diff < 0) first_live_diff = -first_live_diff;

    int passed = (!model_fault) && period_completed &&
                 (first_rng_diff < 0 || first_rng_diff >= 50) &&
                 (first_live_diff <= 5) &&
                 (d7_live[1] > 0 && d7_live[2] > 0 && d7_live[3] > 0) &&
                 (d7_stop[1] > 0 && d7_stop[2] > 0) &&
                 (fabs(live_beam - live_orig) / live_orig <= 0.05) &&
                 (fabs(stop_beam - stop_orig) / stop_orig <= 0.05) &&
                 fades_ok;

    printf("{\"first_state_diff_step\":%d,\"first_state_diff_frame\":%u,\"first_state_diff_detail\":\"%s\",\"first_gameplay_diff_step\":%d,\"first_gameplay_diff_frame\":%u,\"first_gameplay_diff_detail\":\"%s\",\"initialization_mismatches\":%u,",first_state_diff,first_state_diff>=0?reference_frames[first_state_diff]:0,first_detail,first_gameplay_diff,first_gameplay_diff>=0?reference_frames[first_gameplay_diff]:0,gameplay_detail,initialization_mismatches);
    printf("\"aggregate_timing_smoke_passed\":%s,\"period_completed\":%s,\"model_fault\":%u,\"first_rng_diff_step\":%d,"
           "\"first_live_field_beam\":%u,\"first_live_field_orig\":%u,"
           "\"beam_steps\":%u,\"orig_steps\":%u,"
           "\"beam_total_fields\":%u,\"orig_total_fields\":%u,"
           "\"live_d7_beam\":[%u,%u,%u],\"live_d7_orig\":[%u,%u,%u],"
           "\"live_d7_mean_beam\":%.4f,\"live_d7_mean_orig\":%.4f,"
           "\"stop_d7_beam\":[%u,%u,%u],\"stop_d7_orig\":[%u,%u,%u],"
           "\"stop_d7_mean_beam\":%.4f,\"stop_d7_mean_orig\":%.4f,"
           "\"fade_lengths_beam\":[",
           passed ? "true" : "false", period_completed ? "true" : "false", model_fault, first_rng_diff,
           first_live_field, orig_first_live, total_steps, steps, beam_total_fields, orig_total_fields,
           d7_live[1], d7_live[2], d7_live[3], orig_live[1], orig_live[2], orig_live[3],
           live_beam, live_orig,
           d7_stop[1], d7_stop[2], d7_stop[3], orig_stop[1], orig_stop[2], orig_stop[3],
           stop_beam, stop_orig);
    for (unsigned i = 0; i < n_fades; i++) printf("%s%u", i ? "," : "", fades[i]);
    printf("],\"fade_lengths_orig\":[");
    for (unsigned i = 0; i < n_orig_fades; i++) printf("%s%u", i ? "," : "", orig_fades[i]);
    printf("]}\n");

    free(expected_rows);free(reference_frames);
    free(pad_by_vc); free(orig_d7); free(orig_vc_end); free(orig_gm); free(orig_seed); free(expected);
    return (!model_fault && !initialization_mismatches) ? 0 : 1;
}

int main(int argc, char **argv) {
    if (argc != 4) return 2;
    FILE *f = fopen(argv[1], "rb");
    if (!f) return 2;
    fseek(f, 0, SEEK_END); ro_size = (unsigned)ftell(f); rewind(f);
    ro = malloc(ro_size);
    if (!ro || fread(ro, 1, ro_size, f) != ro_size) return 2;
    fclose(f);
    model_ro_base = 0x40000;
    native_ro_prepare();
    int rc = run_case(argv[2], (uint32_t)strtoul(argv[3], 0, 0));
    free(ro);
    return rc;
}
