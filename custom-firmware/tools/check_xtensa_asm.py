#!/usr/bin/env python3
"""Bit-exact differential verification & deterministic cycle benchmarking of
hand-written Xtensa LX106 assembly kernels against their portable C reference
implementations inside qemu-system-xtensa (-M sim -cpu dc232b -icount shift=0).

Verifies BOTH:
  - firmware/un_compact_crypto_xtensa.S vs firmware/un_compact_crypto.c
  - firmware/un_coproc_asm_xtensa.S     vs src/uzenet_coproc.c
"""
import pathlib, shutil, subprocess, sys, tempfile

ROOT = pathlib.Path(__file__).resolve().parents[1]
CC = pathlib.Path.home() / "esp/xtensa-lx106-elf/bin/xtensa-lx106-elf-gcc"
OBJDUMP = pathlib.Path.home() / "esp/xtensa-lx106-elf/bin/xtensa-lx106-elf-objdump"
NM = pathlib.Path.home() / "esp/xtensa-lx106-elf/bin/xtensa-lx106-elf-nm"
QEMU = shutil.which("qemu-system-xtensa")

START_S = r'''
    .section .ResetVector.text, "ax"
    .global _start
    .align 4
_start:
    j 1f
    .align 4
    .literal_position
1:  movi a0, _main_entry
    jx a0

    .text
    .align 4
    .literal_position
_main_entry:
    movi a1, _stack_top
    movi a2, _bss_start
    movi a3, _bss_end
    movi.n a4, 0
    bgeu a2, a3, 3f
2:  s32i.n a4, a2, 0
    addi.n a2, a2, 4
    bltu a2, a3, 2b
3:
    call0 test_main
    mov a3, a2
    movi a2, 1          /* SYS_exit */
    simcall
4:  j 4b

    .global sim_write
    .align 4
sim_write:
    mov.n a5, a3        /* len */
    mov.n a4, a2        /* buf */
    movi.n a3, 1        /* fd = stdout */
    movi.n a2, 4        /* SYS_write */
    simcall
    ret.n

    .global rd_ccount
    .align 4
rd_ccount:
    rsr a2, CCOUNT
    ret.n
'''

SIM_LD = r'''
ENTRY(_start)
MEMORY {
  rom (rx)  : ORIGIN = 0xfe000000, LENGTH = 1M
  ram (rwx) : ORIGIN = 0xd0001000, LENGTH = 4M
}
SECTIONS {
  .ResetVector.text 0xfe000000 : { *(.ResetVector.text) } > rom
  .text 0xd0001000 : { *(.literal .literal.* .text .text.*) } > ram
  .rodata : { *(.rodata .rodata.*) } > ram
  .data : { *(.data .data.*) } > ram
  .bss : {
    . = ALIGN(4);
    _bss_start = .;
    *(.bss .bss.* COMMON)
    . = ALIGN(4);
    _bss_end = .;
  } > ram
  _stack_top = 0xd03f0000;
}
'''

REF_COPROC_C = r'''
/* Compile the exact portable C reference implementations from src/uzenet_coproc.c
 * and expose thin wrappers so the QEMU harness tests the real C code bit-for-bit. */
#define UN_COPROC_C_REF 1
#include "uzenet_coproc.c"

uint32_t ref_fnv1a_32(const uint8_t *d, uint32_t n) {
    return fnv1a_32(d, n);
}
uint32_t ref_crc32_ieee_update(uint32_t c, const uint8_t *d, uint32_t n) {
    return crc32_ieee_update(c, d, n);
}
int ref_lz4_decompress_block(const uint8_t *src, uint32_t src_len,
                             uint8_t *dst, uint32_t dst_cap) {
    return lz4_decompress_block(src, src_len, dst, dst_cap);
}
uint16_t ref_run4_encode_line(const uint8_t *src, uint16_t len,
                              uint8_t *dst, uint16_t cap) {
    return run4_encode_line(src, len, dst, cap);
}
void ref_apu_to_bus(int32_t *l, int32_t *r, int32_t *e,
                    const int16_t *o, uint32_t n, int32_t pan) {
    coproc_apu_state_t a;
    apu_mix_t mx;
    memset(&a, 0, sizeof(a));
    memset(&mx, 0, sizeof(mx));
    if (r) a.flags |= COPROC_APU_FLAG_STEREO;
    int8_t dummy_echo[4] = {0};
    if (e) a.echo_buf = dummy_echo;
    memcpy(mx.bus[2], l, n * sizeof(int32_t));
    if (r) memcpy(mx.bus[3], r, n * sizeof(int32_t));
    if (e) memcpy(mx.bus[4], e, n * sizeof(int32_t));
    apu_to_bus(&a, &mx, o, n, pan, 0, e ? 1 : 0);
    memcpy(l, mx.bus[2], n * sizeof(int32_t));
    if (r) memcpy(r, mx.bus[3], n * sizeof(int32_t));
    if (e) memcpy(e, mx.bus[4], n * sizeof(int32_t));
}
uint32_t ref_apu_fm0(uint32_t p, uint32_t pinc, uint32_t dep, int32_t gain,
                     const int16_t *m1, int16_t *o, uint32_t n) {
    coproc_apu_voice_t v;
    memset(&v, 0, sizeof(v));
    v.phase = p;
    v.mod_op = dep ? COPROC_APU_MOD_PHASE_MOD : COPROC_APU_MOD_NONE;
    v.mod_depth = (uint8_t)(dep >> 10);
    v.duty_shape = 0u;
    apu_fm(&v, n, pinc, gain, m1, o);
    return v.phase;
}
void ref_apu_enc_brr4_f01_block(const int8_t blk[16], int8_t *io_s1, uint8_t dst[9]) {
    apu_enc_brr4_f01_block(blk, io_s1, dst);
}
void ref_apu_enc_brr4_8_block(int8_t *io_s1, int8_t *io_s2,
                              const int16_t blk[16], uint8_t out9[9]) {
    coproc_apu_state_t a;
    memset(&a, 0, sizeof(a));
    a.brr_s1 = *io_s1;
    a.brr_s2 = *io_s2;
    apu_enc_brr4_8_block(&a, blk, out9);
    *io_s1 = a.brr_s1;
    *io_s2 = a.brr_s2;
}
uint32_t ref_vm_run_fast(coproc_vm_state_t *vm, const uint16_t *code, uint32_t cwords,
                         uint8_t *data, uint32_t dsz, uint32_t fuel) {
    return vm_run_fast(vm, code, cwords, data, dsz, fuel);
}
uint16_t ref_rle_encode_line(const uint8_t *src, uint16_t len, uint8_t *dst, uint16_t cap) {
    return rle_encode_line(src, len, dst, cap);
}
int ref_rle_decode_packbits(const uint8_t *src, uint32_t src_len, uint8_t *dst, uint32_t dst_cap) {
    return rle_decode_packbits(src, src_len, dst, dst_cap);
}
uint32_t ref_adler32_update(uint32_t c, const uint8_t *d, uint32_t n) {
    return adler32_update(c, d, n);
}
uint32_t ref_isqrt32(uint32_t x) {
    return isqrt32(x);
}
int16_t ref_sin_q14(uint16_t angle) {
    return sin_q14(angle);
}
uint32_t ref_apu_lfsr_step(uint32_t st, uint8_t width, uint32_t tap_mask, uint8_t mode) {
    return apu_lfsr_step(st, width, tap_mask, mode);
}
int ref_coproc_apply_patch(uint8_t *dst, uint16_t dst_cap, const uint8_t *src, uint16_t src_len, uint8_t mode) {
    return coproc_apply_patch(dst, dst_cap, src, src_len, mode);
}
void ref_fb_fill_span(uint8_t *row, uint32_t x0, uint32_t x1, uint32_t sh_xor, uint8_t fill) {
    uint32_t sh = sh_xor & 3u;
    int is_xor = (sh_xor & 4u) != 0u;
    uint8_t *p = row + (x0 >> sh), *q = row + (x1 >> sh);
    if (sh) {
        uint32_t m = (1u << sh) - 1u, bs = 3u - sh;
        uint32_t head = 0xFFu >> ((x0 & m) << bs);
        uint32_t tail = 0xFFu & ~(0xFFu >> ((x1 & m) << bs));
        uint32_t keep = is_xor ? 0u : 0xFFu;
        if (p == q) { head &= tail; tail = 0u; }
        if (head != 0xFFu) { *p = (uint8_t)(*p ^ (((*p & keep) ^ fill) & head)); p++; }
        if (tail) *q = (uint8_t)(*q ^ (((*q & keep) ^ fill) & tail));
        if (is_xor) { while (p < q) *p++ ^= fill; return; }
    }
    while (p < q) *p++ = fill;
}
void ref_inf_build(uint16_t *tree_buf, const uint8_t *lens, int num) {
    inf_build((inf_tree_t *)(void *)tree_buf, lens, num);
}
int ref_huff_decode(uint32_t *io_bit_buf, uint8_t *io_bit_cnt, const uint8_t *src,
                    uint32_t *io_pos, uint32_t src_n, const uint16_t *tree_buf) {
    static coproc_infs_t s;
    s.hold_pos = 0; s.hold_n = 0;
    s.bit_buf = *io_bit_buf; s.bit_cnt = *io_bit_cnt;
    s.src = src; s.src_pos = *io_pos; s.src_n = src_n;
    int sym = infs_sym(&s, (const inf_tree_t *)(const void *)tree_buf);
    *io_bit_buf = s.bit_buf; *io_bit_cnt = s.bit_cnt; *io_pos = s.src_pos;
    return sym;
}
int16_t ref_ima4_dec_nib(int16_t *io_pred, uint8_t *io_idx, uint8_t nib) {
    static coproc_apu_state_t a;
    a.premix_pred = *io_pred; a.premix_idx = *io_idx;
    int16_t r = apu_ima4_dec_nib(&a, nib);
    *io_pred = a.premix_pred; *io_idx = a.premix_idx;
    return r;
}
#include "un_voice_core.c"
uint8_t ref_ima4_enc_sample(int16_t *io_pred, uint8_t *io_idx, int16_t sample) {
    un_voice_adpcm_t st;
    st.pred = *io_pred; st.step_index = *io_idx;
    uint8_t d = uv_adpcm_enc(&st, sample);
    *io_pred = st.pred; *io_idx = st.step_index;
    return d;
}
const int16_t *ref_snes_gauss_ptr(void) { return k_snes_gauss; }
int16_t ref_apu_interp_sample(const int16_t hist[4], uint32_t phase, uint32_t interp) {
    static coproc_apu_voice_t v;
    v.hist[0] = hist[0]; v.hist[1] = hist[1]; v.hist[2] = hist[2]; v.hist[3] = hist[3];
    v.phase = phase; v.interp = (uint8_t)interp;
    return apu_interp_sample(&v);
}
int32_t ref_apu_blep(uint32_t ph, uint32_t inc) { return apu_blep(ph, inc); }
uint8_t ref_apu_lfsr_sid8(uint32_t st) { return apu_lfsr_sid8(st); }
int16_t ref_apu_lfsr_sample(uint32_t st, uint8_t width, uint8_t mode) {
    return apu_lfsr_sample(st, width, mode);
}
uint8_t ref_fb_blend_px(int16_t x, int16_t y, uint8_t dst, uint8_t src, uint32_t mft) {
    static coproc_ctx_t ctx;
    ctx.blend_mode = (uint8_t)(mft & 0xFFu);
    ctx.blend_flags = (uint8_t)((mft >> 8) & 0xFFu);
    ctx.blend_tint = (uint8_t)((mft >> 16) & 0xFFu);
    return fb_blend_px(&ctx, x, y, dst, src);
}
void ref_fb_put_packed(uint8_t *row, uint32_t x, uint32_t y, uint32_t c, uint32_t mode_bpp, uint32_t tint) {
    uint8_t mode = (uint8_t)(mode_bpp & 0xFFu);
    if (mode_bpp & 0x100u) {
        uint32_t bi = x >> 2;
        uint8_t sh = (uint8_t)(6u - ((uint8_t)x & 3u) * 2u);
        uint8_t v = (uint8_t)(c & 3u);
        if (mode == COPROC_BLEND_BAYER50) { if (((x ^ y) & 1u) != 0u) return; }
        else if (mode == COPROC_BLEND_XOR) { row[bi] ^= (uint8_t)(v << sh); return; }
        else if (mode == COPROC_BLEND_SILHOUETTE) { v = (uint8_t)(tint & 3u); }
        row[bi] = (uint8_t)((row[bi] & ~(3u << sh)) | (v << sh));
    } else {
        uint32_t bi = x >> 1;
        uint8_t v = (uint8_t)(c & 0x0Fu);
        if (mode == COPROC_BLEND_BAYER50) { if (((x ^ y) & 1u) != 0u) return; }
        else if (mode == COPROC_BLEND_XOR) {
            if (x & 1u) row[bi] ^= v; else row[bi] ^= (uint8_t)(v << 4);
            return;
        } else if (mode == COPROC_BLEND_SILHOUETTE) { v = (uint8_t)(tint & 0x0Fu); }
        if (x & 1u) row[bi] = (uint8_t)((row[bi] & 0xF0u) | v);
        else        row[bi] = (uint8_t)((row[bi] & 0x0Fu) | (uint8_t)(v << 4));
    }
}
uint32_t ref_fb_tilemap_4bpp_row(uint8_t *dst_row, const uint8_t *trow,
                                 uint32_t ix, uint32_t px, uint32_t run, uint32_t transp) {
    uint32_t touched = 0u;
    for (uint32_t k = 0; k < run; k++) {
        uint8_t sx = (uint8_t)(ix + k);
        uint8_t tb = trow[sx >> 1];
        uint8_t c  = (sx & 1u) ? (uint8_t)(tb & 0x0Fu) : (uint8_t)(tb >> 4);
        if (transp && c == 0u) continue;
        uint32_t dx = px + k;
        uint32_t bi = dx >> 1;
        if (dx & 1u) dst_row[bi] = (uint8_t)((dst_row[bi] & 0xF0u) | c);
        else         dst_row[bi] = (uint8_t)((dst_row[bi] & 0x0Fu) | (uint8_t)(c << 4));
        touched = 1u;
    }
    return touched;
}
uint8_t ref_planar_px(const uint8_t *row, uint8_t fmt, uint8_t bit) {
    return planar_px(row, fmt, bit);
}
int8_t ref_apu_adpcm_fast16_step(uint8_t state, uint8_t code, uint8_t *ns, uint32_t is_2bit) {
    return is_2bit ? apu_adpcm2_fast16_step(state, code, ns) : apu_adpcm4_fast16_step(state, code, ns);
}
int16_t ref_apu_lfo_step(uint16_t *phase, uint8_t shape, uint8_t rate) {
    return apu_lfo_step(phase, shape, rate);
}
void ref_rot2_q14(int32_t *a, int32_t *b, int32_t c, int32_t s) { rot2_q14(a, b, c, s); }
void ref_mesh_view(const int32_t m[12], const int16_t v[3], int32_t out[3]) {
    mesh_vert_t mv = { v[0], v[1], v[2], 0 };
    cp_v3_t o;
    mesh_view((const cp_v3_t *)(const void *)m, &mv, &o);
    out[0] = o.x; out[1] = o.y; out[2] = o.z;
}
void ref_mat3_rot5(int32_t m[15], const int32_t cs[10]) {
    mat3_rot5((cp_v3_t *)(void *)m, cs);
}
int ref_clip_tri_near(const int32_t in[9], int32_t near_z, int32_t out[12]) {
    return clip_tri_near((const cp_v3_t *)(const void *)in, near_z, (cp_v3_t *)(void *)out);
}
void ref_mesh_proj_batch(const int32_t m[12], const void *verts, uint32_t nv_stride,
                         const int32_t proj[5], void *vt_out, int32_t zmm[2]) {
    mesh_proj_batch((const cp_v3_t *)(const void *)m, verts, (uint16_t)(nv_stride & 0xFFFFu),
                    (uint8_t)(nv_stride >> 16), proj, (mesh_vtx_t *)vt_out, zmm);
}
void ref_fb_edge_init(void *e, const int16_t *a, const int16_t *b, int32_t y) {
    fb_edge_init((fb_edge_t *)e, a, b, y);
}
void ref_fb_rows_fast(uint8_t *const ptrs[3], void *e, uint32_t y_end, uint32_t clip_x,
                      uint32_t stride_mode, uint32_t fill_cd) {
    fb_edge_t *ed = (fb_edge_t *)e;
    uint8_t *row = ptrs[0], *dirty_rows = ptrs[1], *zrow = ptrs[2];
    int32_t y = (int32_t)(y_end & 0xFFFFu), end = (int32_t)(y_end >> 16);
    int32_t bx0 = (int32_t)(clip_x & 0xFFFFu), bx1 = (int32_t)(clip_x >> 16);
    uint32_t stride = stride_mode & 0xFFFFu;
    uint32_t mode = stride_mode >> 16;
    uint8_t fill = (uint8_t)(fill_cd & 0xFFu);
    uint8_t depth = (uint8_t)(fill_cd >> 8);
    int32_t lx = ed[0].x, rx = ed[1].x;
    uint32_t lr = ed[0].r, rr = ed[1].r;
    for (; y < end; y++, row += stride, zrow = zrow ? (zrow + stride) : NULL) {
        int32_t x0 = lx < bx0 ? bx0 : lx, x1 = rx > bx1 ? bx1 : rx;
        lx += ed[0].dx; lr += ed[0].dr; if (lr >= ed[0].d) { lr -= ed[0].d; lx++; }
        rx += ed[1].dx; rr += ed[1].dr; if (rr >= ed[1].d) { rr -= ed[1].d; rx++; }
        if (x0 >= x1) continue;
        if (mode & 8u) {
            uint32_t touched = 0u;
            for (int32_t x = x0; x < x1; x++) {
                if (depth >= zrow[x]) continue;
                zrow[x] = depth; row[x] = fill; touched = 1u;
            }
            if (touched && y < 256) dirty_rows[y >> 3] |= (uint8_t)(1u << (y & 7));
        } else {
            if (y < 256) dirty_rows[y >> 3] |= (uint8_t)(1u << (y & 7));
            ref_fb_fill_span(row, (uint32_t)x0, (uint32_t)x1, mode, fill);
        }
    }
    ed[0].x = lx; ed[1].x = rx; ed[0].r = lr; ed[1].r = rr;
}
void ref_raster_tex_col(uint8_t *dst, const uint8_t *src, const uint8_t *lt,
                        uint32_t v, uint32_t dv, uint32_t pk) {
    uint32_t cnt = pk & 511u, fbw = (pk >> 9) & 1023u, hm = (pk >> 19) & 255u;
    int tr = (pk >> 27) & 1;
    for (uint32_t i = 0; i < cnt; i++, dst += fbw, v += dv) {
        uint8_t px = src[(v >> 16) & hm];
        if (tr && px == 0u) continue;
        *dst = lt ? lt[px] : px;
    }
}
void ref_raster_tex_span(uint8_t *dst, const uint8_t *tex, const uint8_t *lt,
                         const uint32_t uvs[4], uint32_t cft, uint32_t masks) {
    uint32_t cnt = cft & 0xFFFFu, l2w = (cft >> 16) & 255u, tr = (cft >> 24) & 1u;
    uint32_t wm = masks & 0xFFFFu, hm = masks >> 16;
    uint32_t u = uvs[0], du = uvs[1], v = uvs[2], dv = uvs[3];
    for (uint32_t i = 0; i < cnt; i++, dst++, u += du, v += dv) {
        uint8_t px = tex[(((v >> 16) & hm) << l2w) | ((u >> 16) & wm)];
        if (tr && px == 0u) continue;
        *dst = lt ? lt[px] : px;
    }
}
uint8_t ref_portal_eff_light(uint8_t sec_light, int32_t dist_world, int32_t contrast) {
    return portal_eff_light(sec_light, dist_world, contrast);
}
uint8_t ref_portal_shade_px(const uint8_t *pal, uint32_t cfg, uint32_t raw_eff, uint32_t xyw) {
    static portal_state_t st;
    static coproc_ctx_t ctx;
    st.ctx = &ctx;
    st.pal = pal; st.pal_sz = (uint16_t)(cfg & 0xFFFFu);
    st.cmd.light_bands = (uint8_t)((cfg >> 16) & 0xFFu);
    st.cmd.flags = ((cfg >> 26) & 1u) ? COPROC_PORTAL_FLAG_DITHER : 0u;
    ctx.fb_flags = ((cfg >> 27) & 1u) ? COPROC_FB_FLAG_PACKED_2BPP : 0u;
    st.cmd.wire_color = (uint8_t)((xyw >> 8) & 0xFFu);
    return portal_shade_px(&st, (uint8_t)(raw_eff & 0xFFu), (uint8_t)(raw_eff >> 8),
                           (uint8_t)((cfg >> 24) & 3u),
                           (int16_t)(xyw & 3u), (int16_t)((xyw >> 2) & 3u));
}
void ref_portal_flat_step(const int32_t p[6], uint32_t inv, int32_t out[3]) {
    int32_t ratio_q8 = (int32_t)(((int64_t)p[0] * (int64_t)inv) >> 8);
    out[0] = p[1] + (int32_t)(((int64_t)ratio_q8 * p[3]) >> 11);
    out[1] = p[2] + (int32_t)(((int64_t)ratio_q8 * p[4]) >> 11);
    out[2] = (int32_t)(((int64_t)ratio_q8 * p[5]) >> 8);
}
uint8_t ref_sphere_shade_px(int32_t nx, int32_t ny, int32_t nz, const int32_t lhv[6], uint32_t cfx) {
    uint8_t col = (uint8_t)(cfx & 0xFFu);
    int use_spec = (cfx >> 8) & 1, use_dither = (cfx >> 9) & 1;
    int xx = (int)((cfx >> 10) & 3u), yy = (int)((cfx >> 12) & 3u);
    int32_t ndotl = (nx * lhv[0] + ny * lhv[1] + nz * lhv[2]) >> 7;
    int32_t lit = 56 + ((ndotl > 0) ? ((ndotl * 200) >> 7) : 0);
    int32_t spec = 0;
    if (use_spec) {
        int32_t ndoth = (nx * lhv[3] + ny * lhv[4] + nz * lhv[5]) >> 7;
        if (ndoth > 105) { int32_t s = ndoth - 105; spec = (s * s * 3) >> 2; if (spec > 255) spec = 255; }
    }
    int32_t rv, gv, bv;
    if (col == 0u) {
        rv = ((26 * lit) >> 8) + spec; gv = rv; bv = ((34 * lit) >> 8) + spec;
    } else {
        rv = ((((int32_t)(col & 7u) * 36) * lit) >> 8) + spec;
        gv = ((((int32_t)((col >> 3) & 7u) * 36) * lit) >> 8) + spec;
        bv = ((((int32_t)((col >> 6) & 3u) * 85) * lit) >> 8) + spec;
    }
    if (use_dither) {
        int32_t d = (int32_t)coproc_bayer4(xx, yy) - 8;
        rv += d * 2; gv += d * 2; bv += d * 5;
    }
    if (rv < 0) rv = 0; else if (rv > 255) rv = 255;
    if (gv < 0) gv = 0; else if (gv > 255) gv = 255;
    if (bv < 0) bv = 0; else if (bv > 255) bv = 255;
    return (uint8_t)(((bv >> 6) << 6) | ((gv >> 5) << 3) | (rv >> 5));
}
uint16_t ref_atan2_u16(int16_t y, int16_t x) { return atan2_u16(y, x); }
void ref_apu_echo(void *echo_blk, int32_t *e, uint32_t n, uint32_t mv) {
    static coproc_apu_state_t a;
    memset(&a, 0, sizeof(a));
    memcpy(&a.echo_buf, echo_blk, 24u);
    a.master_vol = (uint8_t)mv;
    apu_echo(&a, e, n);
    memcpy(echo_blk, &a.echo_buf, 24u);
}
void ref_apu_finish(int32_t *out, const void *const ptrs[3], void *z, const void *apu_hdr, uint32_t n_flags) {
    static coproc_ctx_t ctx;
    static coproc_apu_state_t a;
    static apu_mix_t mx;
    uint32_t n = n_flags & 0xFFu;
    memset(&ctx, 0, sizeof(ctx));
    memset(&a, 0, sizeof(a));
    memcpy(&a, apu_hdr, 20u);
    if (!(n_flags & 0x100u) && a.filt_mode == COPROC_APU_FILT_SVF2) a.filt_mode = 0u;
    memcpy(&a.filt[0], z, sizeof(coproc_apu_filt_t));
    ctx.apu = &a;
    const uint8_t *lut = (const uint8_t *)ptrs[2];
    if (lut) {
        a.flags |= COPROC_APU_FLAG_USE_LUT;
        a.lut_slot = 0u;
        ctx.arena = (uint8_t *)(uintptr_t)lut;
        ctx.arena_cap = 256u;
        ctx.slots[0].allocated = 1u; ctx.slots[0].offset = 0u; ctx.slots[0].size = 256u;
    } else {
        a.flags &= (uint8_t)~COPROC_APU_FLAG_USE_LUT;
    }
    memcpy(mx.bus[0], out, n * sizeof(int32_t));
    memcpy(mx.bus[2], ptrs[0], n * sizeof(int32_t));
    apu_finish(&ctx, &mx, 0u, (const int32_t *)ptrs[1], n);
    memcpy(out, mx.bus[0], n * sizeof(int32_t));
    memcpy(z, &a.filt[0], sizeof(coproc_apu_filt_t));
}
int32_t ref_apu_sine(uint32_t ph, uint32_t ws) { return apu_sine(ph, ws); }
uint8_t ref_apu_enc_fast16_sym(uint8_t *io_state, uint8_t *io_accum, uint8_t target, uint32_t is_2bit) {
    static coproc_apu_state_t a;
    a.enc_state = *io_state; a.enc_accum = *io_accum;
    uint8_t c = is_2bit ? apu_enc_adpcm2_fast16_sym(&a, target) : apu_enc_adpcm4_fast16_sym(&a, target);
    *io_state = a.enc_state; *io_accum = a.enc_accum;
    return c;
}
int16_t ref_apu_scale_mix(int16_t *o, void *bm, uint32_t m, uint32_t gm) {
    uint32_t mode = gm >> 16; int32_t gain = (int32_t)(gm & 0x1FFu), y = 0;
    if (mode == 0u) {
        int32_t *bus = (int32_t *)bm;
        for (uint32_t k = 0; k < m; k++) bus[k] += y = ((int32_t)o[k] * gain) >> 8;
        return (int16_t)y;
    } else if (mode == 1u) {
        for (uint32_t k = 0; k < m; k++) o[k] = (int16_t)(((int32_t)o[k] * gain) >> 8);
    } else {
        const int16_t *mv = (const int16_t *)bm;
        for (uint32_t k = 0; k < m; k++) o[k] = (int16_t)(((int32_t)o[k] * mv[k]) >> 15);
    }
    return 0;
}
uint32_t ref_apu_pinc_mod(uint32_t pinc, int32_t scale, uint32_t sh_add) {
    uint32_t sh = sh_add & 0xFFu;
    int32_t d = (int32_t)(((int64_t)pinc * (int64_t)scale) >> sh);
    if (!(sh_add & 0x100u)) return (uint32_t)d;
    int64_t np = (int64_t)pinc + d;
    return np < 0 ? 0u : np > 0xFFFFFFFFLL ? 0xFFFFFFFFu : (uint32_t)np;
}
int16_t ref_apu_brr4_step(int16_t *io_s1_s2, uint32_t hdr, uint32_t b, uint32_t odd) {
    int32_t nib = (odd & 1u) ? (int32_t)(b & 0x0Fu) : (int32_t)((b >> 4) & 0x0Fu);
    if (nib >= 8) nib -= 16;
    uint8_t shift = (uint8_t)((hdr >> 4) & 0x0Fu);
    uint8_t filt = (uint8_t)((hdr >> 2) & 3u);
    int32_t samp = (shift <= 12u) ? ((nib * (1 << shift)) >> 1) : ((nib < 0) ? -2048 : 0);
    int32_t s1 = io_s1_s2[0], s2 = io_s1_s2[1];
    switch (filt) {
        case 1: samp += s1 + ((-s1) >> 4); break;
        case 2: samp += (s1 * 2) + ((-s1 * 3) >> 5) - s2 + (s2 >> 4); break;
        case 3: samp += (s1 * 2) + ((-s1 * 13) >> 6) - s2 + ((s2 * 3) >> 4); break;
        default: break;
    }
    int16_t out15 = (int16_t)((int16_t)((uint16_t)apu_clamp_s16(samp) << 1) >> 1);
    io_s1_s2[1] = io_s1_s2[0];
    io_s1_s2[0] = out15;
    return (int16_t)((uint16_t)out15 << 1);
}
int16_t ref_apu_prec_step(uint8_t *st, uint32_t code, uint32_t mode) {
    static coproc_apu_voice_t v;
    v.accum = st[0]; v.slope = st[1]; v.up_cnt = st[2]; v.dn_cnt = st[3]; v.neut_cnt = st[4];
    if (mode == 0u) {
        (void)apu_prec_step_bit(&v, (uint8_t)(code & 1u), v.slope);
        if (++v.neut_cnt == 6u) { v.up_cnt = v.dn_cnt = v.neut_cnt = 0; if (v.slope) v.slope--; }
        if (v.up_cnt == 3u || v.dn_cnt == 3u) { v.up_cnt = v.dn_cnt = v.neut_cnt = 0; if (v.slope < 16u) v.slope = (uint8_t)(v.slope + 2u); }
    } else if (mode == 1u) {
        (void)apu_prec_step_bit(&v, (code & 2u) != 0, v.slope);
        (void)apu_prec_step_bit(&v, (code & 1u) != 0, (uint8_t)(v.slope / 2u));
        if (++v.neut_cnt == 4u) { v.up_cnt = v.dn_cnt = v.neut_cnt = 0; if (v.slope > 2u) v.slope--; }
        if (v.up_cnt == 2u || v.dn_cnt == 2u) { v.up_cnt = v.dn_cnt = v.neut_cnt = 0; if (v.slope < 16u) v.slope++; }
    } else {
        (void)apu_prec_step_bit(&v, (code & 8u) != 0, v.slope);
        (void)apu_prec_step_bit(&v, (code & 4u) != 0, (uint8_t)(v.slope / 2u));
        (void)apu_prec_step_bit(&v, (code & 2u) != 0, (uint8_t)(v.slope / 4u));
        (void)apu_prec_step_bit(&v, (code & 1u) != 0, (uint8_t)(v.slope / 8u));
        if (++v.neut_cnt > 2u) { v.up_cnt = v.dn_cnt = v.neut_cnt = 0; if (v.slope > 4u) v.slope--; }
        if (v.up_cnt > 3u || v.dn_cnt > 3u) { v.up_cnt = v.dn_cnt = v.neut_cnt = 0; if (v.slope < 24u) v.slope = (uint8_t)(v.slope + 2u); }
    }
    st[0] = v.accum; st[1] = v.slope; st[2] = v.up_cnt; st[3] = v.dn_cnt; st[4] = v.neut_cnt;
    return (int16_t)(((int32_t)v.accum - 128) * 256);
}
uint8_t ref_uv_ulaw_enc(int16_t s) { return uv_ulaw_enc(s); }
int16_t ref_uv_ulaw_dec(uint8_t u) { return uv_ulaw_dec(u); }
void ref_expand_1bpp(uint8_t *dst, uint32_t bits, uint32_t fg, uint32_t bg, uint32_t count) {
    for (uint32_t b = 0; b < count; b++) dst[b] = (bits & (0x80u >> b)) ? (uint8_t)fg : (uint8_t)bg;
}
void ref_expand_1bpp_mask(uint8_t *dst, uint8_t *mask, uint32_t bits, uint32_t fg, uint32_t bg) {
    for (uint32_t px = 0; px < 8u; px++) {
        if ((bits >> (7u - px)) & 1u) { dst[px] = (uint8_t)fg; mask[px] = 1u; }
        else { dst[px] = (uint8_t)bg; mask[px] = 0u; }
    }
}
uint32_t ref_rotozoom_span(uint8_t *dst, const uint8_t *sh_base, const int32_t uv_step[4],
                           uint32_t cnt_stride, uint32_t wh_flags, int32_t key_or_neg) {
    uint32_t cnt = cnt_stride & 0xFFFFu, stride = cnt_stride >> 16;
    uint32_t w = wh_flags & 0x7FFFu, wrap = (wh_flags >> 15) & 1u, h = wh_flags >> 16;
    int32_t u = uv_step[0], du = uv_step[1], v = uv_step[2], dv = uv_step[3];
    uint32_t drew = 0u;
    for (uint32_t i = 0; i < cnt; i++) {
        int32_t iu = u >> 16, iv = v >> 16;
        u += du; v += dv;
        if (wrap) { iu = (int32_t)((uint32_t)iu & w); iv = (int32_t)((uint32_t)iv & h); }
        else if (iu < 0 || iv < 0 || iu >= (int32_t)w || iv >= (int32_t)h) continue;
        uint8_t c = sh_base[(uint32_t)iv * stride + (uint32_t)iu];
        if (key_or_neg >= 0 && (int32_t)c == key_or_neg) continue;
        dst[i] = c; drew = 1u;
    }
    return drew;
}
void ref_fb_line_8bpp(uint8_t *fb_pixels, uint8_t *dirty_rows, uint32_t fb_w,
                      uint32_t x0_y0, uint32_t x1_y1, uint32_t color) {
    int16_t x0 = (int16_t)(x0_y0 & 0xFFFFu), y0 = (int16_t)(x0_y0 >> 16);
    int16_t x1 = (int16_t)(x1_y1 & 0xFFFFu), y1 = (int16_t)(x1_y1 >> 16);
    int16_t dx = (x1 > x0) ? (x1 - x0) : (x0 - x1);
    int16_t sx = (x0 < x1) ? 1 : -1;
    int16_t dy = (y1 > y0) ? (y0 - y1) : (y1 - y0);
    int16_t sy = (y0 < y1) ? 1 : -1;
    int16_t err = (int16_t)(dx + dy);
    for (;;) {
        fb_pixels[(uint32_t)y0 * fb_w + (uint32_t)x0] = (uint8_t)color;
        if (y0 >= 0 && y0 < 256) dirty_rows[y0 >> 3] |= (uint8_t)(1u << (y0 & 7));
        if (x0 == x1 && y0 == y1) break;
        int16_t e2 = (int16_t)(2 * err);
        if (e2 >= dy) { err = (int16_t)(err + dy); x0 = (int16_t)(x0 + sx); }
        if (e2 <= dx) { err = (int16_t)(err + dx); y0 = (int16_t)(y0 + sy); }
    }
}
void ref_btc4_encode_block(const uint8_t *fb, uint32_t wh, uint32_t bx_by, uint8_t out[4]) {
    btc4_encode_block(fb, (uint16_t)(wh & 0xFFFFu), (uint16_t)(wh >> 16),
                      (uint16_t)(bx_by & 0xFFFFu), (uint16_t)(bx_by >> 16), out);
}
uint16_t ref_rgb_err(uint32_t c1, uint32_t c2) { return rgb_err((uint8_t)c1, (uint8_t)c2); }
uint16_t ref_pack_scanline_124(const uint8_t *src, uint8_t *dst, uint32_t w, uint32_t fmt) {
    static coproc_ctx_t ctx;
    ctx.fb_w = (uint16_t)w; ctx.fb_fmt = (uint8_t)fmt;
    return pack_scanline(&ctx, src, dst);
}
uint32_t ref_xor_row(const uint8_t *row, const uint8_t *prev, uint8_t *dst, uint32_t n) {
    uint8_t diff = 0u;
    for (uint32_t k = 0; k < n; k++) { dst[k] = (uint8_t)(row[k] ^ prev[k]); diff |= dst[k]; }
    return diff;
}
uint8_t ref_bmscale_sample_px(const uint8_t *srow, uint32_t fmt_lsb, uint32_t plane_sz, uint32_t sx) {
    return bmscale_sample_px(srow, (uint8_t)(fmt_lsb & 0xFFu), (uint16_t)plane_sz, (int)((fmt_lsb >> 8) & 1u), (uint16_t)sx);
}
int ref_vm_cond_true(uint32_t alu_flags, uint32_t cond) {
    coproc_vm_state_t vm; memset(&vm, 0, sizeof(vm)); vm.alu_flags = (uint8_t)alu_flags;
    return vm_cond_true(&vm, (uint8_t)cond);
}
void ref_apu_env_tick(void *vp) {
    static coproc_apu_state_t a;
    coproc_apu_voice_t *v = (coproc_apu_voice_t *)vp;
    memset(&a, 0, sizeof(a));
    a.num_voices = 1u; a.voices = v;
    v->vib_depth = 0u;
    apu_tick_voices(&a);
}
uint16_t ref_uv_plc_lag(const int16_t *pcm, uint32_t rd, uint32_t mask) {
    uint16_t best_lag = 32u;
    uint32_t best_sad = 0xFFFFFFFFu;
    for (uint16_t lag = 12u; lag <= 64u; lag += 2u) {
        uint32_t sad = 0u;
        for (uint16_t k = 0u; k < 24u; ++k) {
            int32_t a = pcm[(uint16_t)((rd - 1u - k) & mask)];
            int32_t b = pcm[(uint16_t)((rd - 1u - k - lag) & mask)];
            int32_t d = a - b;
            sad += (uint32_t)(d < 0 ? -d : d);
        }
        if (sad < best_sad) { best_sad = sad; best_lag = lag; }
    }
    return best_lag;
}
uint32_t ref_uv_gain_peak(int16_t *mix, uint32_t n, uint32_t gain) {
    uint32_t peak = 0u;
    for (uint32_t i = 0u; i < n; i++) {
        int32_t s = ((int32_t)mix[i] * (int32_t)gain) >> 7;
        if (s > 32767) s = 32767; else if (s < -32768) s = -32768;
        mix[i] = (int16_t)s;
        uint32_t mag = (uint32_t)(s < 0 ? -s : s);
        if (mag > peak) peak = mag;
    }
    return peak;
}
const int16_t *ref_uv_sin_q_ptr(void) { return uv_sin_q; }
int16_t ref_uv_apply_fx(int16_t *fx3, uint32_t *mod_phase, int32_t s, uint32_t mode_div) {
    static un_voice_ctx_t v;
    v.fx_hpf_x = fx3[0]; v.fx_hpf_y = fx3[1]; v.fx_lpf_y = fx3[2];
    v.fx_mod_phase = *mod_phase;
    v.fx_mode = (uint8_t)(mode_div & 0xFFu);
    v.sample_div = (uint8_t)(mode_div >> 8);
    int16_t out = uv_apply_fx(&v, (int16_t)s);
    fx3[0] = v.fx_hpf_x; fx3[1] = v.fx_hpf_y; fx3[2] = v.fx_lpf_y;
    *mod_phase = v.fx_mod_phase;
    return out;
}
uint32_t ref_apu_voice_sizeof(void) { return (uint32_t)sizeof(coproc_apu_voice_t); }
void ref_apu_pulse_block(const uint32_t *pe, const uint32_t *inc, int16_t *s, uint32_t n, uint32_t duty_blep) {
    uint32_t duty = duty_blep & 0xFFu, is_blep = (duty_blep >> 8) & 1u;
    for (uint32_t k = 0u; k < n; k++) {
        uint32_t p = pe[k], pinc = inc[k], fall = p - (duty << 24);
        int32_t y = (p >> 24) < duty ? 24576 : -24576;
        if (is_blep) {
            if (pinc >= 0x80000000u) y = ((int32_t)duty - 128) * 192;
            else if (duty && (p + pinc < 2u * pinc || fall + pinc < 2u * pinc || !p || !fall)) {
                y += ((apu_blep(p, pinc) - apu_blep(fall, pinc)) * 3) / 4;
                y = y > 24576 ? 24576 : y < -24576 ? -24576 : y;
            }
        }
        s[k] = (int16_t)y;
    }
}
void ref_apu_trisaw_block(const uint32_t *pe, const uint32_t *inc, int16_t *s, uint32_t n, uint32_t duty_blep, const uint32_t inv[2]) {
    uint32_t duty = duty_blep & 0xFFu, is_blep = (duty_blep >> 8) & 1u;
    if (!duty) duty = 128u;
    uint32_t was = 256u; int32_t y = 0;
    for (uint32_t k = 0u; k < n; k++) {
        uint32_t p = pe[k], p8 = p >> 24;
        if (is_blep && duty == 255u)
            y = inc[k] >= 0x80000000u ? 0 : apu_clamp_s16((int32_t)(p >> 16) - 32768 - apu_blep(p, inc[k]));
        else if (p8 != was)
            y = p8 < duty ? -32768 + (int32_t)((p8 * inv[0]) >> 16)
                          : 32767 - (int32_t)(((p8 - duty) * inv[1]) >> 16);
        was = p8;
        s[k] = (int16_t)y;
    }
}
void ref_apu_sine_block(const uint32_t *pe, int16_t *s, uint32_t n, uint32_t ws) {
    for (uint32_t k = 0u; k < n; k++) s[k] = (int16_t)apu_sine(pe[k], ws);
}
void ref_apu_sid_combo(void *vp, const uint32_t *pe, const uint32_t *inc, int16_t *s, uint32_t sync_n) {
    coproc_apu_voice_t *v = (coproc_apu_voice_t *)vp;
    uint32_t sync = sync_n & 0xFFFFu, n = sync_n >> 16;
    uint32_t duty = v->duty_shape, pw = (duty & 0xF0u) ? (duty & 0xF0u) : 128u, p = v->phase;
    for (uint32_t k = 0u; k < n; k++) {
        uint32_t p8 = pe[k] >> 24, c = 0xFFu;
        if (sync >> k & 1u) p = 0u;
        if (duty & 1u) c &= p8 < 128u ? p8 * 2u : 255u - (p8 - 128u) * 2u;
        if (duty & 2u) c &= p8;
        if ((duty & 4u) && p8 >= pw) c = 0u;
        if (duty & 8u) {
            if (p + inc[k] < p) v->lfsr = apu_lfsr_step(v->lfsr, v->lfsr_width, v->lfsr_tap, 0u);
            c &= (v->lfsr_width >= 23u) ? apu_lfsr_sid8(v->lfsr) : v->lfsr & 0xFFu;
        }
        p += inc[k];
        s[k] = (int16_t)(((int32_t)c - 128) * 256);
    }
}
uint32_t ref_apu_phase_gen(uint32_t *pe, const uint32_t *inc, const int16_t *mv, uint32_t p, uint32_t dep, uint32_t sync_n) {
    uint32_t sync = sync_n & 0xFFFFu, n = sync_n >> 16;
    for (uint32_t k = 0u; k < n; k++) {
        if (sync >> k & 1u) p = 0u;
        pe[k] = dep ? p + (uint32_t)(int32_t)mv[k] * dep : p;
        p += inc[k];
    }
    return p;
}
void ref_apu_wraps_block(uint32_t p0, uint32_t phase_inc, const uint32_t *inc, uint32_t sync_n, uint32_t out_wh[2]) {
    uint32_t sync = sync_n & 0xFFFFu, n = sync_n >> 16, p = p0;
    uint32_t wb = (p < phase_inc) ? 1u : 0u;
    uint32_t hb = (p ^ (p - phase_inc)) >> 31;
    for (uint32_t k = 0u; k < n; k++) {
        if (sync >> k & 1u) p = 0u;
        p += inc[k];
        if (p < phase_inc) wb |= 1u << (k + 1u);
        if ((p ^ (p - phase_inc)) >> 31) hb |= 1u << (k + 1u);
    }
    out_wh[0] = wb; out_wh[1] = hb;
}
uint16_t ref_lz4_8_encode_lines(const uint8_t *src, uint32_t stride_lines,
                                uint8_t *dst, uint32_t cap,
                                uint16_t *out_lines_done) {
    return coproc_lz4_8_encode_lines(src, (uint16_t)(stride_lines & 0xFFFFu),
                                     (uint16_t)(stride_lines >> 16),
                                     dst, (uint16_t)cap, out_lines_done);
}
int ref_lz4_8_decode_block(const uint8_t *src, uint32_t src_len,
                           uint8_t *dst, uint32_t dst_cap) {
    return coproc_lz4_8_decode_block(src, src_len, dst, dst_cap);
}
void ref_vm_set_zn(coproc_vm_state_t *vm, int32_t v) { vm_set_zn(vm, v); }
void ref_vm_set_add(coproc_vm_state_t *vm, uint32_t ua, uint32_t ub, uint32_t ur) { vm_set_add(vm, ua, ub, ur); }
void ref_vm_set_sub(coproc_vm_state_t *vm, uint32_t ua, uint32_t ub, uint32_t ur) { vm_set_sub(vm, ua, ub, ur); }
uint32_t ref_uv_mix_peer(int16_t *ps, int16_t *mix, uint32_t want, uint32_t pg_mask) {
    uint32_t pg = pg_mask & 0xFFu, mask = pg_mask >> 8, und = 0u;
    int16_t last = ps[0]; uint16_t wr = (uint16_t)ps[1], rd = (uint16_t)ps[2];
    const int16_t *pcm = ps + 3;
    for (uint32_t i = 0u; i < want; i++) {
        int16_t s;
        if (rd != wr) { s = pcm[rd]; rd = (uint16_t)((rd + 1u) & mask); last = s; }
        else { s = (int16_t)((last * 7) >> 3); last = s; und = 1u; }
        int32_t sp = (pg == 128u) ? (int32_t)s : (((int32_t)s * (int32_t)pg) >> 7);
        int32_t acc = (int32_t)mix[i] + sp;
        if (acc > 32767) acc = 32767; else if (acc < -32768) acc = -32768;
        mix[i] = (int16_t)acc;
    }
    ps[0] = last; ps[2] = (int16_t)rd;
    return und;
}
void ref_lut_remap(const uint8_t *src, const uint8_t *lut, uint8_t *dst, uint32_t n) {
    for (uint32_t i = 0; i < n; i++) dst[i] = src[lut[i]];
}
void ref_uv_pack_pcm8(const int16_t *mix, uint8_t *dst, uint32_t n, uint32_t xor_mask) {
    for (uint32_t i = 0; i < n; i++) dst[i] = (uint8_t)(((uint16_t)mix[i] >> 8) ^ xor_mask);
}
'''

REF_CPU_C = r'''
#define UN_COPROC_C_REF 1
#include "uzenet_coproc_cpu.c"
void ref_p65_adc(coproc_6502_t *c, uint8_t m) { p65_adc(c, m); }
void ref_p65_sbc(coproc_6502_t *c, uint8_t m) { p65_sbc(c, m); }
void ref_p65_cmp(coproc_6502_t *c, uint8_t reg, uint8_t m) { p65_cmp(c, reg, m); }
void ref_p65_bit(coproc_6502_t *c, uint8_t a, uint8_t v) { p65_bit(c, a, v); }
void ref_p65_alu_rd(coproc_6502_t *c, uint8_t op, uint8_t m) { p65_alu_rd(c, op, m); }
void ref_z80_alu(coproc_z80_t *c, uint8_t op, uint8_t v) { z80_alu(c, op, v); }
uint8_t ref_z80_inc8(coproc_z80_t *c, uint8_t v) { return z80_inc8(c, v); }
uint8_t ref_z80_dec8(coproc_z80_t *c, uint8_t v) { return z80_dec8(c, v); }
uint8_t ref_z80_cb_shift(coproc_z80_t *c, uint8_t y, uint8_t v) { return z80_cb_shift(c, y, v); }
uint8_t ref_z80_cc(const coproc_z80_t *c, uint8_t y) { return z80_cc(c, y); }
uint16_t ref_z80_rd_rp(const coproc_z80_t *c, uint8_t p) { return z80_rd_rp(c, p); }
void ref_z80_wr_rp(coproc_z80_t *c, uint8_t p, uint16_t v) { z80_wr_rp(c, p, v); }
void ref_z80_daa(coproc_z80_t *c) {
    uint8_t a = c->a;
    if (c->sm83_mode) {
        uint8_t cy = (c->f & SM83_C) ? 1u : 0u;
        if (!(c->f & SM83_N)) {
            if (cy || a > 0x99u) { a = (uint8_t)(a + 0x60u); cy = 1u; }
            if ((c->f & SM83_H) || (a & 0x0Fu) > 0x09u) a = (uint8_t)(a + 0x06u);
        } else {
            if (cy) a = (uint8_t)(a - 0x60u);
            if (c->f & SM83_H) a = (uint8_t)(a - 0x06u);
        }
        c->f = (uint8_t)((c->f & SM83_N) | (a == 0u ? SM83_Z : 0u) | (cy ? SM83_C : 0u));
    } else {
        uint8_t adj = 0u, cy = (c->f & Z80_C) ? 1u : 0u, nh = 0u;
        if ((c->f & Z80_H) || (a & 0x0Fu) > 0x09u) adj |= 0x06u;
        if (cy || a > 0x99u) { adj |= 0x60u; cy = 1u; }
        if (c->f & Z80_N) {
            nh = ((c->f & Z80_H) && (a & 0x0Fu) < 0x06u) ? 1u : 0u;
            a = (uint8_t)(a - adj);
        } else {
            nh = ((a & 0x0Fu) > 0x09u) ? 1u : 0u;
            a = (uint8_t)(a + adj);
        }
        c->f = (uint8_t)((c->f & Z80_N) | (a & Z80_S) | (a == 0u ? Z80_Z : 0u) |
                         (nh ? Z80_H : 0u) | z80_parity(a) | (cy ? Z80_C : 0u));
    }
    c->a = a;
}
uint16_t ref_cp16_addsub(coproc_cp1610_t *c, uint16_t a, uint16_t b, uint32_t is_sub) {
    return is_sub ? cp16_sub(c, a, b) : cp16_add(c, a, b);
}
int ref_cp16_cond(uint8_t flags, uint8_t cc) {
    uint8_t S = (flags & CP16_S) ? 1u : 0u;
    uint8_t Z = (flags & CP16_Z) ? 1u : 0u;
    uint8_t O = (flags & CP16_O) ? 1u : 0u;
    uint8_t C = (flags & CP16_C) ? 1u : 0u;
    int taken = 0;
    switch (cc & 7u) {
        case 0u: taken = 1; break; case 1u: taken = C; break; case 2u: taken = O; break;
        case 3u: taken = !S; break; case 4u: taken = Z; break; case 5u: taken = (S != O); break;
        case 6u: taken = (Z || (S != O)); break; case 7u: taken = (S != C); break;
    }
    if (cc & 8u) taken = !taken;
    return taken;
}
uint32_t ref_cp16_shift(coproc_cp1610_t *c, uint32_t op) {
    uint8_t d = (uint8_t)(op & 3u), m2 = (uint8_t)((op >> 2) & 1u), sub = (uint8_t)((op >> 3) & 7u);
    uint16_t v = c->r[d];
    uint32_t cyc = m2 ? 8u : 6u;
    switch (sub) {
        case 0u:
            v = !m2 ? (uint16_t)(((v & 0x00FFu) << 8) | ((v >> 8) & 0x00FFu))
                    : (uint16_t)(((v & 0x00FFu) << 8) | (v & 0x00FFu));
            c->r[d] = v;
            c->flags = (uint8_t)((c->flags & ~(CP16_S | CP16_Z)) | ((v & 0x0080u) ? CP16_S : 0u) | ((v == 0u) ? CP16_Z : 0u));
            break;
        case 1u: v = (uint16_t)(v << (m2 ? 2u : 1u)); c->r[d] = v; cp16_set_sz(c, v); break;
        case 2u: {
            uint8_t old_c = (c->flags & CP16_C) ? 1u : 0u, old_o = (c->flags & CP16_O) ? 1u : 0u;
            if (!m2) {
                uint8_t nc = (uint8_t)((v >> 15) & 1u);
                v = (uint16_t)((v << 1) | old_c);
                c->flags = (uint8_t)((c->flags & ~CP16_C) | (nc ? CP16_C : 0u));
            } else {
                uint8_t nc = (uint8_t)((v >> 15) & 1u), no = (uint8_t)((v >> 14) & 1u);
                v = (uint16_t)((v << 2) | (old_c << 1) | old_o);
                c->flags = (uint8_t)((c->flags & ~(CP16_C | CP16_O)) | (nc ? CP16_C : 0u) | (no ? CP16_O : 0u));
            }
            c->r[d] = v; cp16_set_sz(c, v); break;
        }
        case 3u:
            if (!m2) {
                uint8_t nc = (uint8_t)((v >> 15) & 1u);
                v = (uint16_t)(v << 1);
                c->flags = (uint8_t)((c->flags & ~CP16_C) | (nc ? CP16_C : 0u));
            } else {
                uint8_t nc = (uint8_t)((v >> 15) & 1u), no = (uint8_t)((v >> 14) & 1u);
                v = (uint16_t)(v << 2);
                c->flags = (uint8_t)((c->flags & ~(CP16_C | CP16_O)) | (nc ? CP16_C : 0u) | (no ? CP16_O : 0u));
            }
            c->r[d] = v; cp16_set_sz(c, v); break;
        case 4u:
            v = (uint16_t)(v >> (m2 ? 2u : 1u)); c->r[d] = v;
            c->flags = (uint8_t)((c->flags & ~(CP16_S | CP16_Z)) | ((v & 0x0080u) ? CP16_S : 0u) | ((v == 0u) ? CP16_Z : 0u));
            break;
        case 5u:
            v = (uint16_t)((int16_t)v >> (m2 ? 2 : 1)); c->r[d] = v;
            c->flags = (uint8_t)((c->flags & ~(CP16_S | CP16_Z)) | ((v & 0x0080u) ? CP16_S : 0u) | ((v == 0u) ? CP16_Z : 0u));
            break;
        case 6u: {
            uint8_t old_c = (c->flags & CP16_C) ? 1u : 0u, old_o = (c->flags & CP16_O) ? 1u : 0u;
            if (!m2) {
                uint8_t nc = (uint8_t)(v & 1u);
                v = (uint16_t)((v >> 1) | ((uint16_t)old_c << 15));
                c->flags = (uint8_t)((c->flags & ~CP16_C) | (nc ? CP16_C : 0u));
            } else {
                uint8_t nc = (uint8_t)(v & 1u), no = (uint8_t)((v >> 1) & 1u);
                v = (uint16_t)((v >> 2) | ((uint16_t)old_o << 15) | ((uint16_t)old_c << 14));
                c->flags = (uint8_t)((c->flags & ~(CP16_C | CP16_O)) | (nc ? CP16_C : 0u) | (no ? CP16_O : 0u));
            }
            c->r[d] = v;
            c->flags = (uint8_t)((c->flags & ~(CP16_S | CP16_Z)) | ((v & 0x0080u) ? CP16_S : 0u) | ((v == 0u) ? CP16_Z : 0u));
            break;
        }
        case 7u: {
            int16_t sv = (int16_t)v;
            if (!m2) {
                uint8_t nc = (uint8_t)(v & 1u);
                v = (uint16_t)(sv >> 1);
                c->flags = (uint8_t)((c->flags & ~CP16_C) | (nc ? CP16_C : 0u));
            } else {
                uint8_t nc = (uint8_t)(v & 1u), no = (uint8_t)((v >> 1) & 1u);
                v = (uint16_t)(sv >> 2);
                c->flags = (uint8_t)((c->flags & ~(CP16_C | CP16_O)) | (nc ? CP16_C : 0u) | (no ? CP16_O : 0u));
            }
            c->r[d] = v;
            c->flags = (uint8_t)((c->flags & ~(CP16_S | CP16_Z)) | ((v & 0x0080u) ? CP16_S : 0u) | ((v == 0u) ? CP16_Z : 0u));
            break;
        }
    }
    return cyc;
}
uint8_t ref_m09_add8(coproc_6809_t *c, uint8_t a, uint8_t b, uint8_t cin) { return m09_add8(c, a, b, cin); }
uint8_t ref_m09_sub8(coproc_6809_t *c, uint8_t a, uint8_t b, uint8_t cin) { return m09_sub8(c, a, b, cin); }
uint16_t ref_m09_addsub16(coproc_6809_t *c, uint16_t a, uint16_t b, uint32_t is_sub) {
    return is_sub ? m09_sub16(c, a, b) : m09_add16(c, a, b);
}
uint8_t ref_m09_unary(coproc_6809_t *c, uint8_t low, uint8_t v, int *wb) { return m09_unary(c, low, v, wb); }
int ref_m09_cond(uint8_t cc, uint8_t code) { return m09_cond(cc, code); }
uint16_t ref_m09_tfr_get(const coproc_6809_t *c, uint8_t code) { return m09_tfr_get(c, code); }
void ref_m09_tfr_set(coproc_6809_t *c, uint8_t code, uint16_t v) { m09_tfr_set(c, code, v); }
uint32_t ref_p65_huc_cyc(uint8_t op, uint32_t cyc) { return p65_huc_cyc(op, cyc); }
void ref_z80_set_szp(coproc_z80_t *c, uint8_t v) { z80_set_szp(c, v); }
uint16_t ref_z80_add16(coproc_z80_t *c, uint16_t a, uint16_t b, uint32_t mode) {
    if (mode == 0u) {
        uint32_t sum = (uint32_t)a + b;
        if (c->sm83_mode) {
            c->f = (uint8_t)((c->f & SM83_Z) | ((((a & 0x0FFFu) + (b & 0x0FFFu)) > 0x0FFFu) ? SM83_H : 0u) | (sum > 0xFFFFu ? SM83_C : 0u));
        } else {
            c->f = (uint8_t)((c->f & (Z80_S | Z80_Z | Z80_P)) | (sum > 0xFFFFu ? Z80_C : 0u));
        }
        return (uint16_t)sum;
    } else if (mode == 1u) {
        uint32_t sum = (uint32_t)a + b;
        c->f = (uint8_t)((c->f & (Z80_S | Z80_Z | Z80_P)) | ((((a & 0x0FFFu) + (b & 0x0FFFu)) > 0x0FFFu) ? Z80_H : 0u) | (sum > 0xFFFFu ? Z80_C : 0u));
        return (uint16_t)sum;
    } else if (mode == 2u) {
        uint32_t ci = c->f & 1u, sum = (uint32_t)a + b + ci;
        uint16_t r16 = (uint16_t)sum;
        uint8_t ov = ((~(a ^ b) & (a ^ r16)) & 0x8000u) != 0u;
        uint8_t hc = (((a & 0x0FFFu) + (b & 0x0FFFu) + ci) > 0x0FFFu) ? 1u : 0u;
        c->f = (uint8_t)(((r16 >> 8) & Z80_S) | (r16 == 0u ? Z80_Z : 0u) | (hc ? Z80_H : 0u) | (ov ? Z80_P : 0u) | (sum > 0xFFFFu ? Z80_C : 0u));
        return r16;
    } else {
        uint32_t ci = c->f & 1u, diff = (uint32_t)a - b - ci;
        uint16_t r16 = (uint16_t)diff;
        uint8_t ov = (((a ^ b) & (a ^ r16)) & 0x8000u) != 0u;
        uint8_t hc = ((a & 0x0FFFu) < (b & 0x0FFFu) + ci) ? 1u : 0u;
        c->f = (uint8_t)(((r16 >> 8) & Z80_S) | (r16 == 0u ? Z80_Z : 0u) | (hc ? Z80_H : 0u) | (ov ? Z80_P : 0u) | Z80_N | (diff > 0xFFFFu ? Z80_C : 0u));
        return r16;
    }
}
void ref_m09_daa(coproc_6809_t *c) {
    uint16_t t = c->a;
    uint8_t msn = (uint8_t)(c->a & 0xF0u), lsn = (uint8_t)(c->a & 0x0Fu);
    if ((c->cc & M6809_CC_H) || lsn > 9u) t += 0x06u;
    if ((c->cc & M6809_CC_C) || msn > 0x90u || (msn > 0x80u && lsn > 9u)) t += 0x60u;
    c->a = (uint8_t)t;
    c->cc = (uint8_t)((c->cc & ~(M6809_CC_N | M6809_CC_Z)) | ((c->a & 0x80u) ? M6809_CC_N : 0u) | (c->a == 0u ? M6809_CC_Z : 0u) | ((t & 0x100u) ? M6809_CC_C : 0u));
}
void ref_p65_set_zn(coproc_6502_t *c, uint8_t v) { p65_set_zn(c, v); }
uint8_t ref_p65_rmw(coproc_6502_t *c, uint8_t op, uint8_t v) {
    uint8_t ci = c->p & P65_C, out = ci;
    switch (op) {
        case 0u: out = v >> 7; v = (uint8_t)(v << 1); break;
        case 1u: out = v >> 7; v = (uint8_t)((v << 1) | ci); break;
        case 2u: out = v & 1u; v >>= 1; break;
        case 3u: out = v & 1u; v = (uint8_t)((v >> 1) | (ci ? 0x80u : 0u)); break;
        case 4u: v--; break;
        default: v++; break;
    }
    c->p = (uint8_t)((c->p & ~P65_C) | out);
    p65_set_zn(c, v);
    return v;
}
void ref_z80_rot_a(coproc_z80_t *c, uint8_t idx) {
    uint8_t ci = z80_get_c(c), co;
    if (idx == 0u) { co = (c->a >> 7) & 1u; c->a = (uint8_t)((c->a << 1) | co); }
    else if (idx == 1u) { co = c->a & 1u; c->a = (uint8_t)((c->a >> 1) | (co << 7)); }
    else if (idx == 2u) { co = (c->a >> 7) & 1u; c->a = (uint8_t)((c->a << 1) | ci); }
    else { co = c->a & 1u; c->a = (uint8_t)((c->a >> 1) | (ci << 7)); }
    c->f = c->sm83_mode ? (uint8_t)(co ? SM83_C : 0u) : (uint8_t)((c->f & (Z80_S | Z80_Z | Z80_P)) | co);
}
uint16_t ref_z80_add_sp(coproc_z80_t *c, int8_t d) {
    uint8_t u = (uint8_t)d;
    c->f = (uint8_t)((((c->sp & 0x0Fu) + (u & 0x0Fu)) > 0x0Fu ? SM83_H : 0u) |
                     (((c->sp & 0xFFu) + u) > 0xFFu ? SM83_C : 0u));
    return (uint16_t)(c->sp + d);
}
uint8_t ref_z80_rd_reg(const coproc_z80_t *c, uint8_t idx) {
    switch (idx & 7u) {
        case 0: return c->b; case 1: return c->c; case 2: return c->d; case 3: return c->e;
        case 4: return c->h; case 5: return c->l; default: return c->a;
    }
}
void ref_z80_wr_reg(coproc_z80_t *c, uint8_t idx, uint8_t v) {
    switch (idx & 7u) {
        case 0: c->b = v; break; case 1: c->c = v; break; case 2: c->d = v; break; case 3: c->e = v; break;
        case 4: c->h = v; break; case 5: c->l = v; break; default: c->a = v; break;
    }
}
void ref_z80_bit(coproc_z80_t *c, uint8_t y, uint8_t v) {
    y &= 7u;
    if (c->sm83_mode) {
        c->f = (uint8_t)((c->f & SM83_C) | SM83_H | (((v & (uint8_t)(1u << y)) == 0u) ? SM83_Z : 0u));
    } else {
        c->f = (uint8_t)((c->f & Z80_C) | Z80_H | (((v & (uint8_t)(1u << y)) == 0u) ? Z80_Z : 0u));
    }
}
uint8_t ref_z80_ed_rot(coproc_z80_t *c, uint8_t m, uint32_t is_rld) {
    uint8_t a_lo = (uint8_t)(c->a & 0x0Fu), nm;
    if (!is_rld) {
        c->a = (uint8_t)((c->a & 0xF0u) | (m & 0x0Fu));
        nm = (uint8_t)((a_lo << 4) | (m >> 4));
    } else {
        c->a = (uint8_t)((c->a & 0xF0u) | (m >> 4));
        nm = (uint8_t)((m << 4) | a_lo);
    }
    z80_set_szp(c, c->a);
    return nm;
}
uint8_t ref_z80_cpi_flags(coproc_z80_t *c, uint8_t m, uint16_t bc) {
    uint8_t r = (uint8_t)(c->a - m);
    c->f = (uint8_t)((c->f & Z80_C) | (r & Z80_S) | (r == 0u ? Z80_Z : 0u) |
                     (((c->a & 0x0Fu) < (m & 0x0Fu)) ? Z80_H : 0u) |
                     (bc ? Z80_P : 0u) | Z80_N);
    return r;
}
'''

HARNESS_C = r'''
#include <stdint.h>
#include <stddef.h>
#include "uzenet_coproc.h"

extern void sim_write(const void *buf, uint32_t len);
extern uint32_t rd_ccount(void);

/* Minimal freestanding libc stubs for bare-metal QEMU */
void *memcpy(void *dst, const void *src, size_t n) {
    uint8_t *d = (uint8_t *)dst;
    const uint8_t *s = (const uint8_t *)src;
    while (n--) *d++ = *s++;
    return dst;
}
void *memmove(void *dst, const void *src, size_t n) {
    uint8_t *d = (uint8_t *)dst;
    const uint8_t *s = (const uint8_t *)src;
    if (d < s) { while (n--) *d++ = *s++; }
    else { d += n; s += n; while (n--) *--d = *--s; }
    return dst;
}
void *memset(void *dst, int c, size_t n) {
    uint8_t *d = (uint8_t *)dst;
    while (n--) *d++ = (uint8_t)c;
    return dst;
}
int memcmp(const void *a, const void *b, size_t n) {
    const uint8_t *p = (const uint8_t *)a, *q = (const uint8_t *)b;
    while (n--) { if (*p != *q) return (int)*p - (int)*q; p++; q++; }
    return 0;
}
void *malloc(size_t n) { (void)n; return NULL; }
void free(void *p) { (void)p; }
void *calloc(size_t a, size_t b) { (void)a; (void)b; return NULL; }

static void puts_s(const char *s) {
    uint32_t n = 0; while (s[n]) n++;
    sim_write(s, n);
}
static void put_u32(uint32_t v) {
    char buf[12]; int i = 0;
    if (!v) { sim_write("0", 1); return; }
    while (v) { buf[i++] = (char)('0' + (v % 10u)); v /= 10u; }
    while (i--) sim_write(&buf[i], 1);
}
static void put_hex32(uint32_t v) {
    static const char hx[] = "0123456789abcdef";
    char buf[8];
    for (int i = 7; i >= 0; i--) { buf[i] = hx[v & 15u]; v >>= 4; }
    sim_write(buf, 8);
}

/* Crypto C ref vs ASM */
extern void ref_un_compact_sha1_block(uint32_t state[5], const unsigned char data[64]);
extern void ref_un_compact_md5_block(uint32_t state[4], const unsigned char data[64]);
extern int  ref_un_compact_aes_expand(uint8_t rk[240], const uint8_t *key, unsigned keybits);
extern void ref_un_compact_aes_encrypt_block(const uint8_t rk[240], int nr, const uint8_t in[16], uint8_t out[16]);
extern void ref_un_compact_aes_decrypt_block(const uint8_t rk[240], int nr, const uint8_t in[16], uint8_t out[16]);
extern void un_compact_sha1_block(uint32_t state[5], const unsigned char data[64]);
extern void un_compact_md5_block(uint32_t state[4], const unsigned char data[64]);
extern void un_compact_aes_encrypt_block(const uint8_t rk[240], int nr, const uint8_t in[16], uint8_t out[16]);
extern void un_compact_aes_decrypt_block(const uint8_t rk[240], int nr, const uint8_t in[16], uint8_t out[16]);

/* Coprocessor C ref vs ASM */
extern uint32_t ref_fnv1a_32(const uint8_t *d, uint32_t n);
extern uint32_t un_asm_fnv1a_32(const uint8_t *d, uint32_t n);
extern uint32_t ref_crc32_ieee_update(uint32_t c, const uint8_t *d, uint32_t n);
extern uint32_t un_asm_crc32_ieee_update(uint32_t c, const uint8_t *d, uint32_t n);
extern int      ref_lz4_decompress_block(const uint8_t *src, uint32_t src_len, uint8_t *dst, uint32_t dst_cap);
extern int      un_asm_lz4_decompress_block(const uint8_t *src, uint32_t src_len, uint8_t *dst, uint32_t dst_cap);
extern uint16_t ref_run4_encode_line(const uint8_t *src, uint16_t len, uint8_t *dst, uint16_t cap);
extern uint16_t un_asm_run4_encode_line(const uint8_t *src, uint16_t len, uint8_t *dst, uint16_t cap);
extern void     ref_apu_to_bus(int32_t *l, int32_t *r, int32_t *e, const int16_t *o, uint32_t n, int32_t pan);
extern void     un_asm_apu_to_bus(int32_t *l, int32_t *r, int32_t *e, const int16_t *o, uint32_t n, int32_t pan);
extern uint32_t ref_apu_fm0(uint32_t p, uint32_t pinc, uint32_t dep, int32_t gain, const int16_t *m1, int16_t *o, uint32_t n);
extern uint32_t un_asm_apu_fm0(uint32_t p, uint32_t pinc, uint32_t dep, int32_t gain, const int16_t *m1, int16_t *o, uint32_t n);
extern void     ref_apu_enc_brr4_f01_block(const int8_t blk[16], int8_t *io_s1, uint8_t dst[9]);
extern void     un_asm_apu_enc_brr4_f01_block(const int8_t blk[16], int8_t *io_s1, uint8_t dst[9]);
extern void     ref_apu_enc_brr4_8_block(int8_t *io_s1, int8_t *io_s2, const int16_t blk[16], uint8_t out9[9]);
extern void     un_asm_apu_enc_brr4_8_block(int8_t *io_s1, int8_t *io_s2, const int16_t blk[16], uint8_t out9[9]);
extern uint32_t ref_vm_run_fast(coproc_vm_state_t *vm, const uint16_t *code, uint32_t cwords, uint8_t *data, uint32_t dsz, uint32_t fuel);
extern uint32_t un_asm_vm_run_fast(coproc_vm_state_t *vm, const uint16_t *code, uint32_t cwords, uint8_t *data, uint32_t dsz, uint32_t fuel);
extern uint16_t ref_rle_encode_line(const uint8_t *src, uint16_t len, uint8_t *dst, uint16_t cap);
extern uint16_t un_asm_rle_encode_line(const uint8_t *src, uint16_t len, uint8_t *dst, uint16_t cap);
extern int      ref_rle_decode_packbits(const uint8_t *src, uint32_t src_len, uint8_t *dst, uint32_t dst_cap);
extern int      un_asm_rle_decode_packbits(const uint8_t *src, uint32_t src_len, uint8_t *dst, uint32_t dst_cap);
extern uint32_t ref_adler32_update(uint32_t c, const uint8_t *d, uint32_t n);
extern uint32_t un_asm_adler32_update(uint32_t c, const uint8_t *d, uint32_t n);
extern uint32_t ref_isqrt32(uint32_t x);
extern uint32_t un_asm_isqrt32(uint32_t x);
extern int16_t  ref_sin_q14(uint16_t angle);
extern int16_t  un_asm_sin_q14(uint16_t angle);
extern uint32_t ref_apu_lfsr_step(uint32_t st, uint8_t width, uint32_t tap_mask, uint8_t mode);
extern uint32_t un_asm_apu_lfsr_step(uint32_t st, uint8_t width, uint32_t tap_mask, uint8_t mode);
extern int      ref_coproc_apply_patch(uint8_t *dst, uint16_t dst_cap, const uint8_t *src, uint16_t src_len, uint8_t mode);
extern int      un_asm_coproc_apply_patch(uint8_t *dst, uint16_t dst_cap, const uint8_t *src, uint16_t src_len, uint8_t mode);
extern void     ref_inf_build(uint16_t *tree_buf, const uint8_t *lens, int num);
extern int      ref_huff_decode(uint32_t *io_bit_buf, uint8_t *io_bit_cnt, const uint8_t *src, uint32_t *io_pos, uint32_t src_n, const uint16_t *tree_buf);
extern int      un_asm_huff_decode(uint32_t *io_bit_buf, uint8_t *io_bit_cnt, const uint8_t *src, uint32_t *io_pos, uint32_t src_n, const uint16_t *tree_buf);
extern int16_t  ref_ima4_dec_nib(int16_t *io_pred, uint8_t *io_idx, uint8_t nib);
extern int16_t  un_asm_ima4_dec_nib(int16_t *io_pred, uint8_t *io_idx, uint8_t nib);
extern uint8_t  ref_ima4_enc_sample(int16_t *io_pred, uint8_t *io_idx, int16_t sample);
extern uint8_t  un_asm_ima4_enc_sample(int16_t *io_pred, uint8_t *io_idx, int16_t sample);
extern const int16_t *ref_snes_gauss_ptr(void);
extern int16_t  ref_apu_interp_sample(const int16_t hist[4], uint32_t phase, uint32_t interp);
extern int16_t  un_asm_apu_interp_sample(const int16_t hist[4], uint32_t phase, uint32_t interp, const int16_t *gauss);
extern int32_t  ref_apu_blep(uint32_t ph, uint32_t inc);
extern int32_t  un_asm_apu_blep(uint32_t ph, uint32_t inc);
extern uint8_t  ref_apu_lfsr_sid8(uint32_t st);
extern uint8_t  un_asm_apu_lfsr_sid8(uint32_t st);
extern int16_t  ref_apu_lfsr_sample(uint32_t st, uint8_t width, uint8_t mode);
extern int16_t  un_asm_apu_lfsr_sample(uint32_t st, uint8_t width, uint8_t mode);
extern uint8_t  ref_fb_blend_px(int16_t x, int16_t y, uint8_t dst, uint8_t src, uint32_t mft);
extern uint8_t  un_asm_fb_blend_px(int16_t x, int16_t y, uint8_t dst, uint8_t src, uint32_t mft);
extern void     ref_fb_put_packed(uint8_t *row, uint32_t x, uint32_t y, uint32_t c, uint32_t mode_bpp, uint32_t tint);
extern void     un_asm_fb_put_packed(uint8_t *row, uint32_t x, uint32_t y, uint32_t c, uint32_t mode_bpp, uint32_t tint);
extern uint32_t ref_fb_tilemap_4bpp_row(uint8_t *dst_row, const uint8_t *trow, uint32_t ix, uint32_t px, uint32_t run, uint32_t transp);
extern uint32_t un_asm_fb_tilemap_4bpp_row(uint8_t *dst_row, const uint8_t *trow, uint32_t ix, uint32_t px, uint32_t run, uint32_t transp);
extern uint8_t  ref_planar_px(const uint8_t *row, uint8_t fmt, uint8_t bit);
extern uint8_t  un_asm_planar_px(const uint8_t *row, uint8_t fmt, uint8_t bit);
extern void     ref_p65_adc(coproc_6502_t *c, uint8_t m);
extern void     un_asm_p65_adc(coproc_6502_t *c, uint8_t m);
extern void     ref_p65_sbc(coproc_6502_t *c, uint8_t m);
extern void     un_asm_p65_sbc(coproc_6502_t *c, uint8_t m);
extern void     ref_z80_alu(coproc_z80_t *c, uint8_t op, uint8_t v);
extern void     un_asm_z80_alu(coproc_z80_t *c, uint8_t op, uint8_t v);
extern uint8_t  ref_z80_inc8(coproc_z80_t *c, uint8_t v);
extern uint8_t  un_asm_z80_inc8(coproc_z80_t *c, uint8_t v);
extern uint8_t  ref_z80_dec8(coproc_z80_t *c, uint8_t v);
extern uint8_t  un_asm_z80_dec8(coproc_z80_t *c, uint8_t v);
extern uint8_t  ref_z80_cb_shift(coproc_z80_t *c, uint8_t y, uint8_t v);
extern uint8_t  un_asm_z80_cb_shift(coproc_z80_t *c, uint8_t y, uint8_t v);
extern uint8_t  ref_z80_cc(const coproc_z80_t *c, uint8_t y);
extern uint8_t  un_asm_z80_cc(const coproc_z80_t *c, uint8_t y);
extern uint16_t ref_z80_rd_rp(const coproc_z80_t *c, uint8_t p);
extern uint16_t un_asm_z80_rd_rp(const coproc_z80_t *c, uint8_t p);
extern void     ref_z80_wr_rp(coproc_z80_t *c, uint8_t p, uint16_t v);
extern void     un_asm_z80_wr_rp(coproc_z80_t *c, uint8_t p, uint16_t v);
extern int8_t   ref_apu_adpcm_fast16_step(uint8_t state, uint8_t code, uint8_t *ns, uint32_t is_2bit);
extern int8_t   un_asm_apu_adpcm_fast16_step(uint8_t state, uint8_t code, uint8_t *ns, uint32_t is_2bit);
extern int16_t  ref_apu_lfo_step(uint16_t *phase, uint8_t shape, uint8_t rate);
extern int16_t  un_asm_apu_lfo_step(uint16_t *phase, uint8_t shape, uint8_t rate);
extern void     ref_rot2_q14(int32_t *a, int32_t *b, int32_t c, int32_t s);
extern void     un_asm_rot2_q14(int32_t *a, int32_t *b, int32_t c, int32_t s);
extern void     ref_mesh_view(const int32_t m[12], const int16_t v[3], int32_t out[3]);
extern void     un_asm_mesh_view(const int32_t m[12], const int16_t v[3], int32_t out[3]);
extern void     ref_mat3_rot5(int32_t m[15], const int32_t cs[10]);
extern void     un_asm_mat3_rot5(int32_t m[15], const int32_t cs[10]);
extern int      ref_clip_tri_near(const int32_t in[9], int32_t near_z, int32_t out[12]);
extern int      un_asm_clip_tri_near(const int32_t in[9], int32_t near_z, int32_t out[12]);
extern void     ref_mesh_proj_batch(const int32_t m[12], const void *verts, uint32_t nv_stride, const int32_t proj[5], void *vt_out, int32_t zmm[2]);
extern void     un_asm_mesh_proj_batch(const int32_t m[12], const void *verts, uint32_t nv_stride, const int32_t proj[5], void *vt_out, int32_t zmm[2]);
extern void     ref_fb_edge_init(void *e, const int16_t *a, const int16_t *b, int32_t y);
extern void     un_asm_fb_edge_init(void *e, const int16_t *a, const int16_t *b, int32_t y);
extern void     ref_fb_rows_fast(uint8_t *const ptrs[3], void *e, uint32_t y_end, uint32_t clip_x, uint32_t sm, uint32_t fcd);
extern void     un_asm_fb_rows_fast(uint8_t *const ptrs[3], void *e, uint32_t y_end, uint32_t clip_x, uint32_t sm, uint32_t fcd);
extern void     ref_raster_tex_col(uint8_t *dst, const uint8_t *src, const uint8_t *lt, uint32_t v, uint32_t dv, uint32_t pk);
extern void     un_asm_raster_tex_col(uint8_t *dst, const uint8_t *src, const uint8_t *lt, uint32_t v, uint32_t dv, uint32_t pk);
extern void     ref_raster_tex_span(uint8_t *dst, const uint8_t *tex, const uint8_t *lt, const uint32_t uvs[4], uint32_t cft, uint32_t masks);
extern void     un_asm_raster_tex_span(uint8_t *dst, const uint8_t *tex, const uint8_t *lt, const uint32_t uvs[4], uint32_t cft, uint32_t masks);
extern uint8_t  ref_portal_eff_light(uint8_t sec_light, int32_t dist_world, int32_t contrast);
extern uint8_t  un_asm_portal_eff_light(uint8_t sec_light, int32_t dist_world, int32_t contrast);
extern uint8_t  ref_portal_shade_px(const uint8_t *pal, uint32_t cfg, uint32_t raw_eff, uint32_t xyw);
extern uint8_t  un_asm_portal_shade_px(const uint8_t *pal, uint32_t cfg, uint32_t raw_eff, uint32_t xyw);
extern void     ref_portal_flat_step(const int32_t p[6], uint32_t inv, int32_t out[3]);
extern void     un_asm_portal_flat_step(const int32_t p[6], uint32_t inv, int32_t out[3]);
extern uint8_t  ref_sphere_shade_px(int32_t nx, int32_t ny, int32_t nz, const int32_t lhv[6], uint32_t cfx);
extern uint8_t  un_asm_sphere_shade_px(int32_t nx, int32_t ny, int32_t nz, const int32_t lhv[6], uint32_t cfx);
extern uint16_t ref_atan2_u16(int16_t y, int16_t x);
extern uint16_t un_asm_atan2_u16(int16_t y, int16_t x);
extern void     ref_apu_echo(void *echo_blk, int32_t *e, uint32_t n, uint32_t mv);
extern void     un_asm_apu_echo(void *echo_blk, int32_t *e, uint32_t n, uint32_t mv);
extern void     ref_apu_finish(int32_t *out, const void *const ptrs[3], void *z, const void *apu_hdr, uint32_t n_flags);
extern void     un_asm_apu_finish(int32_t *out, const void *const ptrs[3], void *z, const void *apu_hdr, uint32_t n_flags);
extern int32_t  ref_apu_sine(uint32_t ph, uint32_t ws);
extern int32_t  un_asm_apu_sine(uint32_t ph, uint32_t ws);
extern uint8_t  ref_apu_enc_fast16_sym(uint8_t *io_state, uint8_t *io_accum, uint8_t target, uint32_t is_2bit);
extern uint8_t  un_asm_apu_enc_fast16_sym(uint8_t *io_state, uint8_t *io_accum, uint8_t target, uint32_t is_2bit);
extern int16_t  ref_apu_scale_mix(int16_t *o, void *bm, uint32_t m, uint32_t gm);
extern int16_t  un_asm_apu_scale_mix(int16_t *o, void *bm, uint32_t m, uint32_t gm);
extern uint32_t ref_apu_pinc_mod(uint32_t pinc, int32_t scale, uint32_t sh_add);
extern uint32_t un_asm_apu_pinc_mod(uint32_t pinc, int32_t scale, uint32_t sh_add);
extern uint8_t  ref_m09_add8(coproc_6809_t *c, uint8_t a, uint8_t b, uint8_t cin);
extern uint8_t  un_asm_m09_add8(coproc_6809_t *c, uint8_t a, uint8_t b, uint8_t cin);
extern uint8_t  ref_m09_sub8(coproc_6809_t *c, uint8_t a, uint8_t b, uint8_t cin);
extern uint8_t  un_asm_m09_sub8(coproc_6809_t *c, uint8_t a, uint8_t b, uint8_t cin);
extern uint16_t ref_m09_addsub16(coproc_6809_t *c, uint16_t a, uint16_t b, uint32_t is_sub);
extern uint16_t un_asm_m09_addsub16(coproc_6809_t *c, uint16_t a, uint16_t b, uint32_t is_sub);
extern int16_t  ref_apu_brr4_step(int16_t *io_s1_s2, uint32_t hdr, uint32_t b, uint32_t odd);
extern int16_t  un_asm_apu_brr4_step(int16_t *io_s1_s2, uint32_t hdr, uint32_t b, uint32_t odd);
extern int16_t  ref_apu_prec_step(uint8_t *st, uint32_t code, uint32_t mode);
extern int16_t  un_asm_apu_prec_step(uint8_t *st, uint32_t code, uint32_t mode);
extern uint8_t  ref_uv_ulaw_enc(int16_t s);
extern uint8_t  un_asm_uv_ulaw_enc(int16_t s);
extern int16_t  ref_uv_ulaw_dec(uint8_t u);
extern int16_t  un_asm_uv_ulaw_dec(uint8_t u);
extern void     ref_expand_1bpp(uint8_t *dst, uint32_t bits, uint32_t fg, uint32_t bg, uint32_t count);
extern void     un_asm_expand_1bpp(uint8_t *dst, uint32_t bits, uint32_t fg, uint32_t bg, uint32_t count);
extern void     ref_expand_1bpp_mask(uint8_t *dst, uint8_t *mask, uint32_t bits, uint32_t fg, uint32_t bg);
extern void     un_asm_expand_1bpp_mask(uint8_t *dst, uint8_t *mask, uint32_t bits, uint32_t fg, uint32_t bg);
extern uint32_t ref_rotozoom_span(uint8_t *dst, const uint8_t *sh_base, const int32_t uv_step[4], uint32_t cnt_stride, uint32_t wh_flags, int32_t key_or_neg);
extern uint32_t un_asm_rotozoom_span(uint8_t *dst, const uint8_t *sh_base, const int32_t uv_step[4], uint32_t cnt_stride, uint32_t wh_flags, int32_t key_or_neg);
extern void     ref_fb_line_8bpp(uint8_t *fb_pixels, uint8_t *dirty_rows, uint32_t fb_w, uint32_t x0_y0, uint32_t x1_y1, uint32_t color);
extern void     un_asm_fb_line_8bpp(uint8_t *fb_pixels, uint8_t *dirty_rows, uint32_t fb_w, uint32_t x0_y0, uint32_t x1_y1, uint32_t color);
extern void     ref_p65_cmp(coproc_6502_t *c, uint8_t reg, uint8_t m);
extern void     un_asm_p65_cmp(coproc_6502_t *c, uint8_t reg, uint8_t m);
extern void     ref_p65_bit(coproc_6502_t *c, uint8_t a, uint8_t v);
extern void     un_asm_p65_bit(coproc_6502_t *c, uint8_t a, uint8_t v);
extern void     ref_p65_alu_rd(coproc_6502_t *c, uint8_t op, uint8_t m);
extern void     un_asm_p65_alu_rd(coproc_6502_t *c, uint8_t op, uint8_t m);
extern void     ref_z80_daa(coproc_z80_t *c);
extern void     un_asm_z80_daa(coproc_z80_t *c);
extern uint16_t ref_cp16_addsub(coproc_cp1610_t *c, uint16_t a, uint16_t b, uint32_t is_sub);
extern uint16_t un_asm_cp16_addsub(coproc_cp1610_t *c, uint16_t a, uint16_t b, uint32_t is_sub);
extern int      ref_cp16_cond(uint8_t flags, uint8_t cc);
extern int      un_asm_cp16_cond(uint8_t flags, uint8_t cc);
extern uint32_t ref_cp16_shift(coproc_cp1610_t *c, uint32_t op);
extern uint32_t un_asm_cp16_shift(coproc_cp1610_t *c, uint32_t op);
extern uint16_t ref_m09_tfr_get(const coproc_6809_t *c, uint8_t code);
extern uint16_t un_asm_m09_tfr_get(const coproc_6809_t *c, uint8_t code);
extern void     ref_m09_tfr_set(coproc_6809_t *c, uint8_t code, uint16_t v);
extern void     un_asm_m09_tfr_set(coproc_6809_t *c, uint8_t code, uint16_t v);
extern void     ref_btc4_encode_block(const uint8_t *fb, uint32_t wh, uint32_t bx_by, uint8_t out[4]);
extern void     un_asm_btc4_encode_block(const uint8_t *fb, uint32_t wh, uint32_t bx_by, uint8_t out[4]);
extern uint16_t ref_rgb_err(uint32_t c1, uint32_t c2);
extern uint16_t un_asm_rgb_err(uint32_t c1, uint32_t c2);
extern uint16_t ref_pack_scanline_124(const uint8_t *src, uint8_t *dst, uint32_t w, uint32_t fmt);
extern uint16_t un_asm_pack_scanline_124(const uint8_t *src, uint8_t *dst, uint32_t w, uint32_t fmt);
extern uint32_t ref_xor_row(const uint8_t *row, const uint8_t *prev, uint8_t *dst, uint32_t n);
extern uint32_t un_asm_xor_row(const uint8_t *row, const uint8_t *prev, uint8_t *dst, uint32_t n);
extern uint8_t  ref_bmscale_sample_px(const uint8_t *srow, uint32_t fmt_lsb, uint32_t plane_sz, uint32_t sx);
extern uint8_t  un_asm_bmscale_sample_px(const uint8_t *srow, uint32_t fmt_lsb, uint32_t plane_sz, uint32_t sx);
extern int      ref_vm_cond_true(uint32_t alu_flags, uint32_t cond);
extern int      un_asm_vm_cond_true(uint32_t alu_flags, uint32_t cond);
extern void     ref_apu_env_tick(void *vp);
extern void     un_asm_apu_env_tick(void *vp);
extern uint32_t ref_apu_voice_sizeof(void);
extern uint16_t ref_uv_plc_lag(const int16_t *pcm, uint32_t rd, uint32_t mask);
extern uint16_t un_asm_uv_plc_lag(const int16_t *pcm, uint32_t rd, uint32_t mask);
extern uint32_t ref_uv_gain_peak(int16_t *mix, uint32_t n, uint32_t gain);
extern uint32_t un_asm_uv_gain_peak(int16_t *mix, uint32_t n, uint32_t gain);
extern const int16_t *ref_uv_sin_q_ptr(void);
extern int16_t  ref_uv_apply_fx(int16_t *fx3, uint32_t *mod_phase, int32_t s, uint32_t mode_div);
extern int16_t  un_asm_uv_apply_fx(int16_t *fx3, uint32_t *mod_phase, int32_t s, uint32_t mode_div, const int16_t *sin_q);
extern uint32_t ref_p65_huc_cyc(uint8_t op, uint32_t cyc);
extern uint32_t un_asm_p65_huc_cyc(uint8_t op, uint32_t cyc);
extern void     ref_z80_set_szp(coproc_z80_t *c, uint8_t v);
extern void     un_asm_z80_set_szp(coproc_z80_t *c, uint8_t v);
extern uint16_t ref_z80_add16(coproc_z80_t *c, uint16_t a, uint16_t b, uint32_t mode);
extern uint16_t un_asm_z80_add16(coproc_z80_t *c, uint16_t a, uint16_t b, uint32_t mode);
extern void     ref_m09_daa(coproc_6809_t *c);
extern void     un_asm_m09_daa(coproc_6809_t *c);
extern uint8_t  ref_m09_unary(coproc_6809_t *c, uint8_t low, uint8_t v, int *wb);
extern uint8_t  un_asm_m09_unary(coproc_6809_t *c, uint8_t low, uint8_t v, int *wb);
extern int      ref_m09_cond(uint8_t cc, uint8_t code);
extern int      un_asm_m09_cond(uint8_t cc, uint8_t code);
extern void     ref_apu_pulse_block(const uint32_t *pe, const uint32_t *inc, int16_t *s, uint32_t n, uint32_t db);
extern void     un_asm_apu_pulse_fast(const uint32_t *pe, int16_t *s, uint32_t n, uint32_t duty);
extern void     un_asm_apu_pulse_blep(const uint32_t *pe, const uint32_t *inc, int16_t *s, uint32_t n, uint32_t duty);
extern void     ref_apu_trisaw_block(const uint32_t *pe, const uint32_t *inc, int16_t *s, uint32_t n, uint32_t db, const uint32_t inv[2]);
extern void     un_asm_apu_trisaw_fast(const uint32_t *pe, int16_t *s, uint32_t n, uint32_t duty, const uint32_t inv[2]);
extern void     un_asm_apu_trisaw_blep(const uint32_t *pe, const uint32_t *inc, int16_t *s, uint32_t n);
extern void     ref_apu_sine_block(const uint32_t *pe, int16_t *s, uint32_t n, uint32_t ws);
extern void     un_asm_apu_sine_block(const uint32_t *pe, int16_t *s, uint32_t n, uint32_t ws);
extern void     ref_apu_sid_combo(void *v, const uint32_t *pe, const uint32_t *inc, int16_t *s, uint32_t sync_n);
extern void     un_asm_apu_sid_combo(void *v, const uint32_t *pe, const uint32_t *inc, int16_t *s, uint32_t sync_n);
extern uint32_t ref_apu_phase_gen(uint32_t *pe, const uint32_t *inc, const int16_t *mv, uint32_t p, uint32_t dep, uint32_t sync_n);
extern uint32_t un_asm_apu_phase_gen(uint32_t *pe, const uint32_t *inc, const int16_t *mv, uint32_t p, uint32_t dep, uint32_t sync_n);
extern void     ref_apu_wraps_block(uint32_t p0, uint32_t pinc, const uint32_t *inc, uint32_t sync_n, uint32_t out_wh[2]);
extern void     un_asm_apu_wraps_block(uint32_t p0, uint32_t pinc, const uint32_t *inc, uint32_t sync_n, uint32_t out_wh[2]);
extern uint16_t ref_lz4_8_encode_lines(const uint8_t *src, uint32_t stride_lines, uint8_t *dst, uint32_t cap, uint16_t *out_lines_done);
extern uint16_t un_asm_lz4_8_encode_lines(const uint8_t *src, uint32_t stride_lines, uint8_t *dst, uint32_t cap, uint16_t *out_lines_done);
extern int      ref_lz4_8_decode_block(const uint8_t *src, uint32_t src_len, uint8_t *dst, uint32_t dst_cap);
extern void     ref_vm_set_zn(coproc_vm_state_t *vm, int32_t v);
extern void     un_asm_vm_set_zn(coproc_vm_state_t *vm, int32_t v);
extern void     ref_vm_set_add(coproc_vm_state_t *vm, uint32_t ua, uint32_t ub, uint32_t ur);
extern void     un_asm_vm_set_add(coproc_vm_state_t *vm, uint32_t ua, uint32_t ub, uint32_t ur);
extern void     ref_vm_set_sub(coproc_vm_state_t *vm, uint32_t ua, uint32_t ub, uint32_t ur);
extern void     un_asm_vm_set_sub(coproc_vm_state_t *vm, uint32_t ua, uint32_t ub, uint32_t ur);
extern uint32_t ref_uv_mix_peer(int16_t *ps, int16_t *mix, uint32_t want, uint32_t pg_mask);
extern uint32_t un_asm_uv_mix_peer(int16_t *ps, int16_t *mix, uint32_t want, uint32_t pg_mask);
extern void     ref_p65_set_zn(coproc_6502_t *c, uint8_t v);
extern void     un_asm_p65_set_zn(coproc_6502_t *c, uint8_t v);
extern uint8_t  ref_p65_rmw(coproc_6502_t *c, uint8_t op, uint8_t v);
extern uint8_t  un_asm_p65_rmw(coproc_6502_t *c, uint8_t op, uint8_t v);
extern void     ref_z80_rot_a(coproc_z80_t *c, uint8_t idx);
extern void     un_asm_z80_rot_a(coproc_z80_t *c, uint8_t idx);
extern uint16_t ref_z80_add_sp(coproc_z80_t *c, int8_t d);
extern uint16_t un_asm_z80_add_sp(coproc_z80_t *c, int8_t d);
extern void     ref_lut_remap(const uint8_t *src, const uint8_t *lut, uint8_t *dst, uint32_t n);
extern void     un_asm_lut_remap(const uint8_t *src, const uint8_t *lut, uint8_t *dst, uint32_t n);
extern void     ref_uv_pack_pcm8(const int16_t *mix, uint8_t *dst, uint32_t n, uint32_t xor_mask);
extern void     un_asm_uv_pack_pcm8(const int16_t *mix, uint8_t *dst, uint32_t n, uint32_t xor_mask);
extern uint8_t  ref_z80_rd_reg(const coproc_z80_t *c, uint8_t idx);
extern uint8_t  un_asm_z80_rd_reg(const coproc_z80_t *c, uint8_t idx);
extern void     ref_z80_wr_reg(coproc_z80_t *c, uint8_t idx, uint8_t v);
extern void     un_asm_z80_wr_reg(coproc_z80_t *c, uint8_t idx, uint8_t v);
extern void     ref_z80_bit(coproc_z80_t *c, uint8_t y, uint8_t v);
extern void     un_asm_z80_bit(coproc_z80_t *c, uint8_t y, uint8_t v);
extern uint8_t  ref_z80_ed_rot(coproc_z80_t *c, uint8_t m, uint32_t is_rld);
extern uint8_t  un_asm_z80_ed_rot(coproc_z80_t *c, uint8_t m, uint32_t is_rld);
extern uint8_t  ref_z80_cpi_flags(coproc_z80_t *c, uint8_t m, uint16_t bc);
extern uint8_t  un_asm_z80_cpi_flags(coproc_z80_t *c, uint8_t m, uint16_t bc);

static uint32_t rng_s = 0x13579BDFu;
static uint32_t rng32(void) {
    uint32_t x = rng_s;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    return (rng_s = x);
}
static void fill_rand(uint8_t *p, uint32_t n) {
    for (uint32_t i = 0; i < n; i++) p[i] = (uint8_t)rng32();
}

static void print_bench(const char *name, uint32_t c_cyc, uint32_t a_cyc) {
    puts_s("  "); puts_s(name); puts_s(": C="); put_u32(c_cyc);
    puts_s(" cyc, ASM="); put_u32(a_cyc);
    puts_s(" cyc (");
    uint32_t pct = a_cyc ? (c_cyc * 100u) / a_cyc : 0u;
    put_u32(pct / 100u); puts_s("."); put_u32((pct / 10u) % 10u); put_u32(pct % 10u);
    puts_s("x)\n");
}

static int test_crypto(void) {
    uint8_t buf[80];
    uint32_t c_sha = 0, a_sha = 0;
    for (uint32_t it = 0; it < 32u; it++) {
        uint32_t s_ref[5], s_asm[5];
        for (int k = 0; k < 5; k++) s_ref[k] = s_asm[k] = rng32();
        fill_rand(buf, sizeof(buf));
        const uint8_t *p = buf + (it & 3u);
        uint32_t t0 = rd_ccount(); ref_un_compact_sha1_block(s_ref, p);
        uint32_t t1 = rd_ccount(); un_compact_sha1_block(s_asm, p);
        uint32_t t2 = rd_ccount();
        if (memcmp(s_ref, s_asm, sizeof(s_ref)) != 0) { puts_s("FAIL: sha1\n"); return 1; }
        if ((it & 3u) == 0u) { c_sha += (t1 - t0); a_sha += (t2 - t1); }
    }
    print_bench("sha1_block  (8x) ", c_sha, a_sha);

    uint32_t c_md5 = 0, a_md5 = 0;
    for (uint32_t it = 0; it < 32u; it++) {
        uint32_t s_ref[4], s_asm[4];
        for (int k = 0; k < 4; k++) s_ref[k] = s_asm[k] = rng32();
        fill_rand(buf, sizeof(buf));
        const uint8_t *p = buf + (it & 3u);
        uint32_t t0 = rd_ccount(); ref_un_compact_md5_block(s_ref, p);
        uint32_t t1 = rd_ccount(); un_compact_md5_block(s_asm, p);
        uint32_t t2 = rd_ccount();
        if (memcmp(s_ref, s_asm, sizeof(s_ref)) != 0) { puts_s("FAIL: md5\n"); return 2; }
        if ((it & 3u) == 0u) { c_md5 += (t1 - t0); a_md5 += (t2 - t1); }
    }
    print_bench("md5_block   (8x) ", c_md5, a_md5);

    uint8_t rk_buf[244], out_ref[20], out_asm[20], dec_asm[20];
    uint32_t c_enc = 0, a_enc = 0, c_dec = 0, a_dec = 0;
    static const unsigned kbits[3] = { 128u, 192u, 256u };
    for (uint32_t it = 0; it < 36u; it++) {
        uint8_t key[32];
        fill_rand(key, 32u); fill_rand(buf, 32u);
        uint32_t rk_off = (it >> 2) & 3u, io_off = it & 3u;
        int nr = ref_un_compact_aes_expand(rk_buf + rk_off, key, kbits[it % 3u]);
        uint32_t t0 = rd_ccount(); ref_un_compact_aes_encrypt_block(rk_buf + rk_off, nr, buf + io_off, out_ref + io_off);
        uint32_t t1 = rd_ccount(); un_compact_aes_encrypt_block(rk_buf + rk_off, nr, buf + io_off, out_asm + io_off);
        uint32_t t2 = rd_ccount();
        if (memcmp(out_ref + io_off, out_asm + io_off, 16u) != 0) { puts_s("FAIL: aes enc\n"); return 3; }
        uint32_t t3 = rd_ccount(); ref_un_compact_aes_decrypt_block(rk_buf + rk_off, nr, out_ref + io_off, dec_asm);
        uint32_t t4 = rd_ccount(); un_compact_aes_decrypt_block(rk_buf + rk_off, nr, out_asm + io_off, dec_asm + io_off);
        uint32_t t5 = rd_ccount();
        if (memcmp(dec_asm + io_off, buf + io_off, 16u) != 0) { puts_s("FAIL: aes dec\n"); return 4; }
        if (io_off == 0u && rk_off == 0u && (it % 3u) == 0u) {
            c_enc += (t1 - t0); a_enc += (t2 - t1);
            c_dec += (t4 - t3); a_dec += (t5 - t4);
        }
    }
    print_bench("aes128_enc  (3x) ", c_enc, a_enc);
    print_bench("aes128_dec  (3x) ", c_dec, a_dec);
    return 0;
}

static int test_hash_lz4_run4(void) {
    uint8_t buf[300];
    fill_rand(buf, sizeof(buf));
    /* FNV-1a & CRC-32 */
    static const uint32_t lens[] = { 0, 1, 2, 3, 4, 7, 15, 64, 257 };
    uint32_t c_fnv = 0, a_fnv = 0, c_crc = 0, a_crc = 0;
    for (uint32_t i = 0; i < sizeof(lens)/sizeof(lens[0]); i++) {
        uint32_t n = lens[i], off = i & 3u;
        uint32_t t0 = rd_ccount(); uint32_t fr = ref_fnv1a_32(buf + off, n);
        uint32_t t1 = rd_ccount(); uint32_t fa = un_asm_fnv1a_32(buf + off, n);
        uint32_t t2 = rd_ccount();
        if (fr != fa) { puts_s("FAIL: fnv1a\n"); return 10; }
        uint32_t seed = rng32();
        uint32_t t3 = rd_ccount(); uint32_t cr = ref_crc32_ieee_update(seed, buf + off, n);
        uint32_t t4 = rd_ccount(); uint32_t ca = un_asm_crc32_ieee_update(seed, buf + off, n);
        uint32_t t5 = rd_ccount();
        if (cr != ca) { puts_s("FAIL: crc32\n"); return 11; }
        if (n == 257u) { c_fnv = t1 - t0; a_fnv = t2 - t1; c_crc = t4 - t3; a_crc = t5 - t4; }
    }
    if (~un_asm_crc32_ieee_update(0xFFFFFFFFu, (const uint8_t *)"123456789", 9u) != 0xCBF43926u) {
        puts_s("FAIL: crc32 check value\n"); return 12;
    }
    print_bench("fnv1a_32  (257B) ", c_fnv, a_fnv);
    print_bench("crc32_upd (257B) ", c_crc, a_crc);

    /* LZ4 valid + edge + malformed streams */
    uint8_t src[512], dst_r[1024], dst_a[1024];
    /* Build a rich valid LZ4 block: 20 literals + RLE match(off=1,len=300) + overlap(off=3,len=25) + tail 17 literals */
    uint32_t sp = 0;
    src[sp++] = 0xFFu; src[sp++] = 5u; /* lit_len = 20 */
    for (int k = 0; k < 20; k++) src[sp++] = (uint8_t)(0x41 + k);
    src[sp++] = 1u; src[sp++] = 0u;    /* off = 1 */
    src[sp++] = 255u; src[sp++] = 26u; /* match_len = 19 + 255 + 26 = 300 */
    src[sp++] = 0x4Fu;                 /* lit=4, match_nib=15 */
    src[sp++] = 'X'; src[sp++] = 'Y'; src[sp++] = 'Z'; src[sp++] = 'W';
    src[sp++] = 3u; src[sp++] = 0u;    /* off = 3 */
    src[sp++] = 6u;                    /* match_len = 19 + 6 = 25 */
    src[sp++] = 0xF0u; src[sp++] = 2u; /* final 17 literals */
    for (int k = 0; k < 17; k++) src[sp++] = (uint8_t)(0xA0 + k);

    uint32_t c_lz4 = 0, a_lz4 = 0;
    for (uint32_t off = 0; off < 4u; off++) {
        memset(dst_r, 0xCC, sizeof(dst_r));
        memset(dst_a, 0xCC, sizeof(dst_a));
        uint32_t t0 = rd_ccount(); int rr = ref_lz4_decompress_block(src, sp, dst_r + off, 900u);
        uint32_t t1 = rd_ccount(); int ra = un_asm_lz4_decompress_block(src, sp, dst_a + off, 900u);
        uint32_t t2 = rd_ccount();
        if (rr != ra || rr <= 0 || memcmp(dst_r + off, dst_a + off, (uint32_t)rr) != 0) {
            puts_s("FAIL: lz4 valid\n"); return 13;
        }
        if (off == 0u) { c_lz4 = t1 - t0; a_lz4 = t2 - t1; }
    }
    /* Error & boundary cases */
    static const uint8_t bad1[] = { 0xF0u }; /* truncated lit ext */
    static const uint8_t bad2[] = { 0x40u, 1, 2 }; /* lit past src_end */
    static const uint8_t bad3[] = { 0x10u, 0xAAu, 0x00u, 0x00u }; /* off == 0 */
    static const uint8_t bad4[] = { 0x10u, 0xAAu, 0x05u, 0x00u }; /* off > op */
    static const uint8_t bad5[] = { 0x10u, 0xAAu, 0x01u }; /* truncated off */
    static const uint8_t bad6[] = { 0x1Fu, 0xAAu, 0x01u, 0x00u }; /* truncated match ext */
    const uint8_t *bads[] = { bad1, bad2, bad3, bad4, bad5, bad6 };
    const uint32_t blens[] = { sizeof(bad1), sizeof(bad2), sizeof(bad3), sizeof(bad4), sizeof(bad5), sizeof(bad6) };
    for (uint32_t i = 0; i < 6u; i++) {
        if (ref_lz4_decompress_block(bads[i], blens[i], dst_r, 64u) != -1 ||
            un_asm_lz4_decompress_block(bads[i], blens[i], dst_a, 64u) != -1) {
            puts_s("FAIL: lz4 bad\n"); return 14;
        }
    }
    /* dst_cap too small & empty input */
    if (ref_lz4_decompress_block(src, sp, dst_r, 100u) != un_asm_lz4_decompress_block(src, sp, dst_a, 100u) ||
        ref_lz4_decompress_block(src, 0u, dst_r, 0u) != un_asm_lz4_decompress_block(src, 0u, dst_a, 0u)) {
        puts_s("FAIL: lz4 cap/empty\n"); return 15;
    }
    print_bench("lz4_decomp(366B) ", c_lz4, a_lz4);

    /* RUN4 scanline encoder */
    uint8_t r4_r[256], r4_a[256], line[200];
    uint32_t c_r4 = 0, a_r4 = 0;
    for (uint32_t it = 0; it < 64u; it++) {
        uint16_t len = (it == 0) ? 0u : (it == 1) ? 1u : (it == 2) ? 160u : (uint16_t)(1u + (rng32() % 120u));
        uint16_t cap = (it == 0) ? 0u : (it == 3) ? 1u : (it == 4) ? (uint16_t)(len + 1u) : 250u;
        if (it == 2) {
            /* Long >255 pixel run + tail */
            memset(line, 0x77, 150u);
            memset(line + 150, 0x3A, 10u);
        } else if ((it & 3u) == 0u) {
            /* Sparse runs (typical game scanline) */
            uint8_t col = (uint8_t)(rng32() & 15u);
            for (uint32_t k = 0; k < len; k++) {
                if ((rng32() & 7u) == 0u) col = (uint8_t)(rng32() & 15u);
                uint8_t c2 = ((rng32() & 7u) == 0u) ? (uint8_t)(rng32() & 15u) : col;
                line[k] = (uint8_t)((col << 4) | c2);
                col = c2;
            }
        } else {
            fill_rand(line, len);
        }
        memset(r4_r, 0xEE, sizeof(r4_r));
        memset(r4_a, 0xEE, sizeof(r4_a));
        uint32_t t0 = rd_ccount(); uint16_t rr = ref_run4_encode_line(line, len, r4_r, cap);
        uint32_t t1 = rd_ccount(); uint16_t ra = un_asm_run4_encode_line(line, len, r4_a, cap);
        uint32_t t2 = rd_ccount();
        if (rr != ra || (rr != 0xFFFFu && memcmp(r4_r, r4_a, rr) != 0)) {
            puts_s("FAIL: run4 iter "); put_u32(it); puts_s("\n"); return 16;
        }
        if ((it & 3u) == 0u && len > 0u) { c_r4 += (t1 - t0); a_r4 += (t2 - t1); }
    }
    print_bench("run4_encode(16x) ", c_r4, a_r4);
    return 0;
}

static int test_apu(void) {
    /* 1. apu_to_bus: mono, stereo center, stereo +/- pan (incl extremes), echo on/off */
    static const int32_t pans[] = { 0, 1, 25, 50, 73, 99, 100, 127, -1, -33, -50, -99, -100, -128 };
    int16_t samp[16];
    int32_t lr[16], rr[16], er[16], la[16], ra[16], ea[16];
    uint32_t c_bus = 0, a_bus = 0;
    for (uint32_t pi = 0; pi < sizeof(pans)/sizeof(pans[0]); pi++) {
        for (int st = 0; st < 2; st++) {
            for (int ec = 0; ec < 2; ec++) {
                samp[0] = -32768; samp[1] = -32767; samp[2] = -1; samp[3] = 0;
                samp[4] = 1; samp[5] = 32766; samp[6] = 32767;
                for (int k = 7; k < 16; k++) samp[k] = (int16_t)rng32();
                for (int k = 0; k < 16; k++) {
                    lr[k] = la[k] = (int32_t)(rng32() & 0xFFFFu) - 32768;
                    rr[k] = ra[k] = (int32_t)(rng32() & 0xFFFFu) - 32768;
                    er[k] = ea[k] = (int32_t)(rng32() & 0xFFFFu) - 32768;
                }
                uint32_t t0 = rd_ccount();
                ref_apu_to_bus(lr, st ? rr : NULL, ec ? er : NULL, samp, 16u, pans[pi]);
                uint32_t t1 = rd_ccount();
                un_asm_apu_to_bus(la, st ? ra : NULL, ec ? ea : NULL, samp, 16u, pans[pi]);
                uint32_t t2 = rd_ccount();
                if (memcmp(lr, la, sizeof(lr)) != 0 ||
                    (st && memcmp(rr, ra, sizeof(rr)) != 0) ||
                    (ec && memcmp(er, ea, sizeof(er)) != 0)) {
                    puts_s("FAIL: apu_to_bus pan="); put_u32((uint32_t)(pans[pi] + 200)); puts_s("\n");
                    return 20;
                }
                if (st && pans[pi] == 25 && ec) { c_bus = t1 - t0; a_bus = t2 - t1; }
            }
        }
    }
    /* Direct cycle comparison for panned stereo (note ref_apu_to_bus has memcpy wrapper overhead;
     * still shows huge __divsi3 elimination!). */
    print_bench("apu_to_bus (st)  ", c_bus, a_bus);

    /* 2. apu_fm0 */
    int16_t m1[32], fo_r[32], fo_a[32];
    uint32_t c_fm = 0, a_fm = 0;
    for (uint32_t it = 0; it < 32u; it++) {
        for (int k = 0; k < 32; k++) m1[k] = (int16_t)rng32();
        uint32_t p = (it == 0) ? 0x40000000u : (it == 1) ? 0xC0000000u : rng32();
        uint32_t pinc = (it == 0) ? 0u : rng32();
        uint32_t dep = (it & 3u) == 0u ? 0u : ((rng32() & 0xFFu) << 10);
        int32_t gain = (it == 0) ? 255 : (int32_t)(rng32() & 0xFFu);
        uint32_t t0 = rd_ccount(); uint32_t pr = ref_apu_fm0(p, pinc, dep, gain, m1, fo_r, 32u);
        uint32_t t1 = rd_ccount(); uint32_t pa = un_asm_apu_fm0(p, pinc, dep, gain, m1, fo_a, 32u);
        uint32_t t2 = rd_ccount();
        if (pr != pa || memcmp(fo_r, fo_a, sizeof(fo_r)) != 0) {
            puts_s("FAIL: apu_fm0 iter "); put_u32(it); puts_s("\n"); return 21;
        }
        c_fm += (t1 - t0); a_fm += (t2 - t1);
    }
    print_bench("apu_fm0   (32x32)", c_fm, a_fm);

    /* 3. apu_enc_brr4_f01_block */
    uint32_t c_f01 = 0, a_f01 = 0;
    for (uint32_t it = 0; it < 48u; it++) {
        int8_t blk[16];
        if (it == 0) memset(blk, 0, 16u);
        else if (it == 1) { for (int k = 0; k < 16; k++) blk[k] = (k & 1) ? 127 : -128; }
        else if (it == 2) { for (int k = 0; k < 16; k++) blk[k] = (int8_t)(-64 + k * 8); }
        else { for (int k = 0; k < 16; k++) blk[k] = (int8_t)rng32(); }
        int8_t s1_r = (int8_t)((it == 0) ? 0 : (it == 1) ? -128 : (it == 2) ? 127 : (int8_t)rng32());
        int8_t s1_a = s1_r;
        uint8_t d_r[9], d_a[9];
        uint32_t t0 = rd_ccount(); ref_apu_enc_brr4_f01_block(blk, &s1_r, d_r);
        uint32_t t1 = rd_ccount(); un_asm_apu_enc_brr4_f01_block(blk, &s1_a, d_a);
        uint32_t t2 = rd_ccount();
        if (s1_r != s1_a || memcmp(d_r, d_a, 9u) != 0) {
            puts_s("FAIL: brr4_f01 iter "); put_u32(it); puts_s("\n"); return 22;
        }
        c_f01 += (t1 - t0); a_f01 += (t2 - t1);
    }
    print_bench("brr4_f01  (48blk)", c_f01, a_f01);

    /* 4. apu_enc_brr4_8_block */
    uint32_t c_b8 = 0, a_b8 = 0;
    for (uint32_t it = 0; it < 48u; it++) {
        int16_t blk[16];
        if (it == 0) memset(blk, 0, sizeof(blk));
        else if (it == 1) { for (int k = 0; k < 16; k++) blk[k] = (k & 1) ? 32767 : -32768; }
        else { for (int k = 0; k < 16; k++) blk[k] = (int16_t)rng32(); }
        int8_t s1_r = (int8_t)rng32(), s2_r = (int8_t)rng32();
        int8_t s1_a = s1_r, s2_a = s2_r;
        uint8_t d_r[9], d_a[9];
        uint32_t t0 = rd_ccount(); ref_apu_enc_brr4_8_block(&s1_r, &s2_r, blk, d_r);
        uint32_t t1 = rd_ccount(); un_asm_apu_enc_brr4_8_block(&s1_a, &s2_a, blk, d_a);
        uint32_t t2 = rd_ccount();
        if (s1_r != s1_a || s2_r != s2_a || memcmp(d_r, d_a, 9u) != 0) {
            puts_s("FAIL: brr4_8 iter "); put_u32(it); puts_s("\n"); return 23;
        }
        c_b8 += (t1 - t0); a_b8 += (t2 - t1);
    }
    print_bench("brr4_8    (48blk)", c_b8, a_b8);
    return 0;
}

/* VM instruction encoders */
#define INS(op, rd, ra, rb) ((uint16_t)(((op)<<12)|(((rd)&15u)<<8)|(((ra)&15u)<<4)|((rb)&15u)))
#define INS8(op, rd, imm8)  ((uint16_t)(((op)<<12)|(((rd)&15u)<<8)|((uint8_t)(imm8))))

static int check_vm_case(const char *tag, const coproc_vm_state_t *init_vm,
                         const uint16_t *code, uint32_t cwords,
                         const uint8_t *init_data, uint32_t dsz, uint32_t fuel,
                         uint32_t *c_cyc, uint32_t *a_cyc) {
    coproc_vm_state_t vr = *init_vm, va = *init_vm;
    static uint8_t dr[512] __attribute__((aligned(4)));
    static uint8_t da[512] __attribute__((aligned(4)));
    memcpy(dr, init_data, dsz);
    memcpy(da, init_data, dsz);
    uint32_t t0 = rd_ccount();
    uint32_t sr = ref_vm_run_fast(&vr, code, cwords, dr, dsz, fuel);
    uint32_t t1 = rd_ccount();
    uint32_t sa = un_asm_vm_run_fast(&va, code, cwords, da, dsz, fuel);
    uint32_t t2 = rd_ccount();
    if (c_cyc) *c_cyc += (t1 - t0);
    if (a_cyc) *a_cyc += (t2 - t1);
    if (sr != sa || memcmp(&vr, &va, sizeof(vr)) != 0 || memcmp(dr, da, dsz) != 0) {
        puts_s("FAIL: vm "); puts_s(tag);
        puts_s(" sr="); put_u32(sr); puts_s(" sa="); put_u32(sa);
        puts_s(" pc_r="); put_u32((uint32_t)vr.r[15]); puts_s(" pc_a="); put_u32((uint32_t)va.r[15]);
        puts_s(" fl_r="); put_hex32(vr.alu_flags); puts_s(" fl_a="); put_hex32(va.alu_flags);
        puts_s("\n");
        for (int i = 0; i < 16; i++) {
            if (vr.r[i] != va.r[i]) {
                puts_s("  r"); put_u32((uint32_t)i);
                puts_s(" ref="); put_hex32((uint32_t)vr.r[i]);
                puts_s(" asm="); put_hex32((uint32_t)va.r[i]); puts_s("\n");
            }
        }
        return 1;
    }
    return 0;
}

static int test_vm(void) {
    coproc_vm_state_t vm;
    uint8_t data[256] __attribute__((aligned(4)));
    uint16_t code[128];

    /* 1. Comprehensive deterministic program covering EVERY opcode, BIT subop, LD/ST, EXT, CALL/RET, BR */
    memset(&vm, 0, sizeof(vm));
    fill_rand(data, sizeof(data));
    vm.r[13] = 240; /* SP */
    uint32_t n = 0;
    code[n++] = INS8(COPROC_VM_OP_LDI8, 1, 100);
    code[n++] = INS8(COPROC_VM_OP_LDI8, 2, -37);
    code[n++] = INS8(COPROC_VM_OP_LDI8, 0, 55);   /* rd=0 leaves flags untouched */
    code[n++] = INS8(COPROC_VM_OP_SYS, 1, -120);  /* ADDI8 -> odd=2 */
    code[n++] = INS8(COPROC_VM_OP_BR, COPROC_VM_BR_MI, 1); /* test odd=2 branch */
    code[n++] = INS8(COPROC_VM_OP_LDI8, 3, 99);   /* skipped */
    code[n++] = INS(COPROC_VM_OP_LDI16, 3, 0, 0); code[n++] = (uint16_t)0x8001u;
    code[n++] = INS(COPROC_VM_OP_ADD, 4, 1, 3);   /* signed overflow + odd=2 */
    code[n++] = INS8(COPROC_VM_OP_BR, COPROC_VM_BR_VS, 0);
    code[n++] = INS(COPROC_VM_OP_SUB, 5, 4, 2);   /* odd=0 */
    code[n++] = INS(COPROC_VM_OP_BIT, 5, 1, COPROC_VM_BIT_AND);
    code[n++] = INS(COPROC_VM_OP_BIT, 5, 2, COPROC_VM_BIT_OR);
    code[n++] = INS(COPROC_VM_OP_BIT, 5, 3, COPROC_VM_BIT_XOR);
    code[n++] = INS(COPROC_VM_OP_BIT, 6, 5, COPROC_VM_BIT_NOT);
    code[n++] = INS8(COPROC_VM_OP_LDI8, 7, 5);
    code[n++] = INS(COPROC_VM_OP_BIT, 6, 7, COPROC_VM_BIT_SHL);
    code[n++] = INS(COPROC_VM_OP_BIT, 6, 7, COPROC_VM_BIT_SHR);
    code[n++] = INS(COPROC_VM_OP_BIT, 6, 7, COPROC_VM_BIT_ASR);
    code[n++] = INS(COPROC_VM_OP_BIT, 8, 6, COPROC_VM_BIT_MOV);
    code[n++] = INS(COPROC_VM_OP_BIT, 8, 3, COPROC_VM_BIT_MUL);
    code[n++] = INS(COPROC_VM_OP_BIT, 9, 8, COPROC_VM_BIT_SXTB);
    code[n++] = INS(COPROC_VM_OP_BIT, 10, 8, COPROC_VM_BIT_ZXTH);
    code[n++] = INS8(COPROC_VM_OP_LDI8, 11, 16);
    code[n++] = INS(COPROC_VM_OP_ST8, 9, 11, 1);
    code[n++] = INS(COPROC_VM_OP_ST16, 10, 11, 2);
    code[n++] = INS(COPROC_VM_OP_ST32, 8, 11, 3);
    code[n++] = INS(COPROC_VM_OP_LD8, 1, 11, 1);
    code[n++] = INS(COPROC_VM_OP_LD16, 2, 11, 2);
    code[n++] = INS(COPROC_VM_OP_LD32, 3, 11, 3);
    /* EXT_LDI32 + EXT_LD/ST + EXT_BR16 + EXT_CALL16 + CALL_REL + RET */
    code[n++] = INS(COPROC_VM_OP_CALL, COPROC_VM_EXT_LDI32, 0, 12);
    code[n++] = 0xBEEFu; code[n++] = 0xDEADu;
    code[n++] = INS(COPROC_VM_OP_CALL, COPROC_VM_EXT_ST32, 12, 11); code[n++] = 16;
    code[n++] = INS(COPROC_VM_OP_CALL, COPROC_VM_EXT_LD32, 4, 11);  code[n++] = 16;
    code[n++] = INS(COPROC_VM_OP_CALL, COPROC_VM_EXT_ST16, 12, 11); code[n++] = 20;
    code[n++] = INS(COPROC_VM_OP_CALL, COPROC_VM_EXT_LD16U, 5, 11); code[n++] = 20;
    code[n++] = INS(COPROC_VM_OP_CALL, COPROC_VM_EXT_ST8, 12, 11);  code[n++] = 22;
    code[n++] = INS(COPROC_VM_OP_CALL, COPROC_VM_EXT_LD8S, 6, 11);  code[n++] = 22;
    code[n++] = INS(COPROC_VM_OP_BIT, 4, 5, COPROC_VM_BIT_CMP);
    code[n++] = INS(COPROC_VM_OP_CALL, COPROC_VM_EXT_BR16, 0, COPROC_VM_BR_HI); code[n++] = 1;
    code[n++] = INS8(COPROC_VM_OP_LDI8, 7, 11); /* skipped if HI */
    code[n++] = INS8(COPROC_VM_OP_CALL, COPROC_VM_CALL_REL, 3);
    code[n++] = INS(COPROC_VM_OP_CALL, COPROC_VM_EXT_CALL16, 0, 0); code[n++] = 1;
    code[n++] = INS8(COPROC_VM_OP_SYS, 0, COPROC_VM_SYS_HALT); /* undo! */
    /* Tiny subroutine: r7 += 1; RET */
    code[n++] = INS8(COPROC_VM_OP_SYS, 7, 1);
    code[n++] = INS8(COPROC_VM_OP_CALL, COPROC_VM_CALL_RET, 0);
    if (check_vm_case("all_ops", &vm, code, n, data, sizeof(data), 500u, NULL, NULL)) return 30;

    /* 2. Exhaustive branch condition check across all 16 conds x all 3 odd modes x all 16 alu_flags */
    for (uint32_t cond = 0; cond < 16u; cond++) {
        for (uint32_t fl = 0; fl < 16u; fl++) {
            memset(&vm, 0, sizeof(vm));
            vm.alu_flags = (uint8_t)fl;
            code[0] = INS8(COPROC_VM_OP_BR, cond, 2);
            code[1] = INS8(COPROC_VM_OP_LDI8, 1, 1);
            code[2] = INS8(COPROC_VM_OP_SYS, 0, 0);
            code[3] = INS8(COPROC_VM_OP_LDI8, 1, 2);
            code[4] = INS8(COPROC_VM_OP_SYS, 0, 0);
            if (check_vm_case("br_odd1", &vm, code, 5u, data, 64u, 10u, NULL, NULL)) return 31;
        }
        static const int32_t vals[5] = { -2147483647 - 1, -5, 0, 5, 2147483647 };
        for (int a = 0; a < 5; a++) {
            for (int b = 0; b < 5; b++) {
                memset(&vm, 0, sizeof(vm));
                vm.r[1] = vals[a]; vm.r[2] = vals[b];
                /* Test after SUB/CMP (odd=0) */
                code[0] = INS(COPROC_VM_OP_BIT, 1, 2, COPROC_VM_BIT_CMP);
                code[1] = INS8(COPROC_VM_OP_BR, cond, 1);
                code[2] = INS8(COPROC_VM_OP_LDI8, 3, 7);
                code[3] = INS8(COPROC_VM_OP_SYS, 0, 0);
                if (check_vm_case("br_sub", &vm, code, 4u, data, 64u, 10u, NULL, NULL)) return 32;
                /* Test after ADD (odd=2) */
                code[0] = INS(COPROC_VM_OP_ADD, 4, 1, 2);
                if (check_vm_case("br_add", &vm, code, 4u, data, 64u, 10u, NULL, NULL)) return 33;
            }
        }
    }

    /* 3. Randomized fuzz programs (32 programs x 64 words) hitting undo/bounds/misalign/flags */
    for (uint32_t it = 0; it < 32u; it++) {
        memset(&vm, 0, sizeof(vm));
        vm.alu_flags = (uint8_t)(rng32() & 15u);
        for (int k = 1; k < 15; k++) vm.r[k] = (int32_t)(rng32() % 300u) - 50;
        vm.r[13] = (int32_t)(128u + (rng32() & 60u));
        fill_rand(data, 256u);
        for (int k = 0; k < 64; k++) code[k] = (uint16_t)rng32();
        if (check_vm_case("fuzz", &vm, code, 64u, data, 256u, 200u, NULL, NULL)) return 34;
    }

    /* 4. Realistic compute loop benchmark (sum + mul-acc + mem ld/st over 64 ints, ~1000 VM insns) */
    memset(&vm, 0, sizeof(vm));
    for (int k = 0; k < 64; k++) {
        int32_t v = k * 3 - 50;
        memcpy(data + k * 4, &v, 4u);
    }
    n = 0;
    code[n++] = INS8(COPROC_VM_OP_LDI8, 1, 0);    /* ptr = 0 */
    code[n++] = INS8(COPROC_VM_OP_LDI8, 2, 0);    /* acc = 0 */
    code[n++] = INS8(COPROC_VM_OP_LDI8, 3, 64);   /* cnt = 64 */
    code[n++] = INS8(COPROC_VM_OP_LDI8, 6, 7);    /* mul k = 7 */
    /* loop (pc=4): */
    code[n++] = INS(COPROC_VM_OP_LD32, 4, 1, 0);  /* r4 = *(int32*)(ptr) */
    code[n++] = INS(COPROC_VM_OP_BIT, 4, 6, COPROC_VM_BIT_MUL); /* r4 *= 7 */
    code[n++] = INS(COPROC_VM_OP_ADD, 2, 2, 4);   /* acc += r4 */
    code[n++] = INS(COPROC_VM_OP_ST32, 2, 1, 0);  /* *ptr = acc */
    code[n++] = INS8(COPROC_VM_OP_SYS, 1, 4);     /* ptr += 4 */
    code[n++] = INS8(COPROC_VM_OP_SYS, 3, -1);    /* cnt -= 1 */
    code[n++] = INS8(COPROC_VM_OP_BR, COPROC_VM_BR_NE, -7); /* bne loop (pc=11-7=4) */
    code[n++] = INS8(COPROC_VM_OP_SYS, 0, 0);     /* HALT */
    uint32_t c_vm = 0, a_vm = 0;
    if (check_vm_case("bench_loop", &vm, code, n, data, 256u, 2000u, &c_vm, &a_vm)) return 35;
    print_bench("vm_run_fast(452i)", c_vm, a_vm);
    return 0;
}

static int test_phase2(void) {
    /* 1. rle_encode_line */
    uint8_t line[300], dr[400], da[400];
    uint32_t c_rle = 0, a_rle = 0;
    for (uint32_t it = 0; it < 48u; it++) {
        uint16_t len = (it == 0) ? 0u : (it == 1) ? 0u : (it == 2) ? 280u : (uint16_t)(1u + (rng32() % 200u));
        uint16_t cap = (it == 0) ? 0u : (it == 1) ? 1u : (it == 3) ? 5u : 380u;
        if (it == 2) { memset(line, 0x55, 200u); fill_rand(line + 200, 80u); }
        else if ((it & 1u) == 0u) {
            uint8_t v = (uint8_t)rng32();
            for (uint32_t k = 0; k < len; k++) {
                if ((rng32() & 7u) == 0u) v = (uint8_t)rng32();
                line[k] = v;
            }
        } else { fill_rand(line, len); }
        memset(dr, 0xAA, sizeof(dr)); memset(da, 0xAA, sizeof(da));
        uint32_t t0 = rd_ccount(); uint16_t rr = ref_rle_encode_line(line, len, dr, cap);
        uint32_t t1 = rd_ccount(); uint16_t ra = un_asm_rle_encode_line(line, len, da, cap);
        uint32_t t2 = rd_ccount();
        if (rr != ra || (rr != 0xFFFFu && memcmp(dr, da, rr) != 0)) {
            puts_s("FAIL: rle_encode_line iter "); put_u32(it); puts_s("\n"); return 40;
        }
        if ((it & 1u) == 0u && len > 0u) { c_rle += (t1 - t0); a_rle += (t2 - t1); }
    }
    print_bench("rle_encode (22x) ", c_rle, a_rle);

    /* 2. rle_decode_packbits */
    uint8_t pb[64];
    uint32_t sp = 0;
    pb[sp++] = 0x80u; /* nop */
    pb[sp++] = 5u; for (int k = 0; k < 6; k++) pb[sp++] = (uint8_t)(0x30 + k);
    pb[sp++] = 0x81u; pb[sp++] = 0xABu; /* repeat 128x */
    pb[sp++] = 0xFEu; pb[sp++] = 0xCDu; /* repeat 3x */
    pb[sp++] = 0u; pb[sp++] = 0x77u;    /* 1 literal */
    uint32_t t0 = rd_ccount(); int pr = ref_rle_decode_packbits(pb, sp, dr, sizeof(dr));
    uint32_t t1 = rd_ccount(); int pa = un_asm_rle_decode_packbits(pb, sp, da, sizeof(da));
    uint32_t t2 = rd_ccount();
    if (pr != pa || pr <= 0 || memcmp(dr, da, (uint32_t)pr) != 0) { puts_s("FAIL: packbits\n"); return 41; }
    if (ref_rle_decode_packbits(pb, sp, dr, 20u) != -1 || un_asm_rle_decode_packbits(pb, sp, da, 20u) != -1 ||
        ref_rle_decode_packbits(pb, sp - 1u, dr, 400u) != -1 || un_asm_rle_decode_packbits(pb, sp - 1u, da, 400u) != -1) {
        puts_s("FAIL: packbits err\n"); return 42;
    }
    print_bench("packbits  (138B) ", t1 - t0, t2 - t1);

    /* 3. adler32_update (incl. >3800B chunking & extreme seed) */
    static uint8_t big[4200];
    fill_rand(big, sizeof(big));
    if (un_asm_adler32_update(1u, (const uint8_t *)"Wikipedia", 9u) != 0x11E60398u) {
        puts_s("FAIL: adler32 vector\n"); return 43;
    }
    static const uint32_t alens[] = { 0u, 1u, 17u, 3799u, 3800u, 3801u, 4200u };
    uint32_t c_adl = 0, a_adl = 0;
    for (uint32_t i = 0; i < sizeof(alens)/sizeof(alens[0]); i++) {
        uint32_t seed = (i == 6u) ? 0xFFFFFFFFu : rng32();
        t0 = rd_ccount(); uint32_t ar = ref_adler32_update(seed, big, alens[i]);
        t1 = rd_ccount(); uint32_t aa = un_asm_adler32_update(seed, big, alens[i]);
        t2 = rd_ccount();
        if (ar != aa) { puts_s("FAIL: adler32 len="); put_u32(alens[i]); puts_s("\n"); return 44; }
        if (alens[i] == 4200u) { c_adl = t1 - t0; a_adl = t2 - t1; }
    }
    print_bench("adler32  (4200B) ", c_adl, a_adl);

    /* 4. isqrt32 */
    static const uint32_t sq_edge[] = {
        0u, 1u, 2u, 3u, 4u, 8u, 9u, 15u, 16u, 255u, 256u, 65535u, 65536u,
        0x3FFFFFFFu, 0x40000000u, 0x7FFFFFFFu, 0xFFFFFFFEu, 0xFFFFFFFFu
    };
    uint32_t c_sq = 0, a_sq = 0;
    for (uint32_t i = 0; i < sizeof(sq_edge)/sizeof(sq_edge[0]) + 100u; i++) {
        uint32_t v = (i < sizeof(sq_edge)/sizeof(sq_edge[0])) ? sq_edge[i] : (rng32() & ((i & 1u) ? 0xFFFFu : 0xFFFFFFFFu));
        t0 = rd_ccount(); uint32_t sr = ref_isqrt32(v);
        t1 = rd_ccount(); uint32_t sa = un_asm_isqrt32(v);
        t2 = rd_ccount();
        if (sr != sa) { puts_s("FAIL: isqrt32 v="); put_hex32(v); puts_s("\n"); return 45; }
        c_sq += (t1 - t0); a_sq += (t2 - t1);
    }
    print_bench("isqrt32  (118x)  ", c_sq, a_sq);

    /* 5. sin_q14: EXHAUSTIVE all 65,536 angles! */
    uint32_t c_sin = 0, a_sin = 0;
    for (uint32_t ang = 0; ang < 65536u; ang++) {
        int16_t sr = ref_sin_q14((uint16_t)ang);
        int16_t sa = un_asm_sin_q14((uint16_t)ang);
        if (sr != sa) { puts_s("FAIL: sin_q14 ang="); put_u32(ang); puts_s("\n"); return 46; }
    }
    t0 = rd_ccount(); volatile int32_t acc = 0;
    for (uint32_t ang = 0; ang < 256u; ang++) acc += ref_sin_q14((uint16_t)(ang * 257u));
    t1 = rd_ccount();
    for (uint32_t ang = 0; ang < 256u; ang++) acc += un_asm_sin_q14((uint16_t)(ang * 257u));
    t2 = rd_ccount();
    (void)acc;
    c_sin = t1 - t0; a_sin = t2 - t1;
    print_bench("sin_q14  (256x)  ", c_sin, a_sin);

    /* 6. apu_lfsr_step */
    static const uint8_t widths[] = { 0, 1, 2, 7, 15, 16, 17, 23, 31, 32, 33 };
    uint32_t c_lf = 0, a_lf = 0;
    for (uint32_t wi = 0; wi < sizeof(widths); wi++) {
        for (uint8_t mode = 0; mode < 4u; mode++) {
            uint32_t sr = (mode == 0) ? 0u : (mode == 1) ? 0xFFFFFFFFu : rng32();
            uint32_t sa = sr;
            uint32_t tap = (wi & 1u) ? 0u : rng32();
            for (int k = 0; k < 8; k++) {
                t0 = rd_ccount(); sr = ref_apu_lfsr_step(sr, widths[wi], tap, mode);
                t1 = rd_ccount(); sa = un_asm_apu_lfsr_step(sa, widths[wi], tap, mode);
                t2 = rd_ccount();
                if (sr != sa) { puts_s("FAIL: apu_lfsr_step\n"); return 47; }
                c_lf += (t1 - t0); a_lf += (t2 - t1);
            }
        }
    }
    print_bench("lfsr_step (352x) ", c_lf, a_lf);

    /* 7. coproc_apply_patch */
    uint8_t pat[64]; sp = 0;
    pat[sp++] = 3; pat[sp++] = 5; for (int k = 0; k < 5; k++) pat[sp++] = (uint8_t)(0x11 + k);
    pat[sp++] = 10; pat[sp++] = 0; /* pure skip */
    pat[sp++] = 2; pat[sp++] = 12; for (int k = 0; k < 12; k++) pat[sp++] = (uint8_t)(0xA0 + k);
    for (uint8_t mode = 1; mode <= 2u; mode++) {
        fill_rand(dr, 128u); memcpy(da, dr, 128u);
        int r1 = ref_coproc_apply_patch(dr, 128u, pat, (uint16_t)sp, mode);
        int r2 = un_asm_coproc_apply_patch(da, 128u, pat, (uint16_t)sp, mode);
        if (r1 != r2 || r1 != 0 || memcmp(dr, da, 128u) != 0) { puts_s("FAIL: apply_patch\n"); return 48; }
        if (ref_coproc_apply_patch(dr, 10u, pat, (uint16_t)sp, mode) != -1 ||
            un_asm_coproc_apply_patch(da, 10u, pat, (uint16_t)sp, mode) != -1 ||
            ref_coproc_apply_patch(dr, 128u, pat, (uint16_t)(sp - 1u), mode) != -1 ||
            un_asm_coproc_apply_patch(da, 128u, pat, (uint16_t)(sp - 1u), mode) != -1) {
            puts_s("FAIL: apply_patch err\n"); return 49;
        }
    }

    /* 8. huff_decode: fixed literal/len Huffman tree + EOF + invalid code */
    static uint16_t htree[16 + 320];
    static uint8_t hlens[288];
    memset(hlens, 8, 144); memset(hlens + 144, 9, 112);
    memset(hlens + 256, 7, 24); memset(hlens + 280, 8, 8);
    ref_inf_build(htree, hlens, 288);
    uint8_t hsrc[128]; fill_rand(hsrc, sizeof(hsrc));
    uint32_t bbr = 0, bba = 0, posr = 0, posa = 0;
    uint8_t bcr = 0, bca = 0;
    uint32_t c_hf = 0, a_hf = 0;
    for (int k = 0; k < 150; k++) {
        t0 = rd_ccount(); int sr = ref_huff_decode(&bbr, &bcr, hsrc, &posr, sizeof(hsrc), htree);
        t1 = rd_ccount(); int sa = un_asm_huff_decode(&bba, &bca, hsrc, &posa, sizeof(hsrc), htree);
        t2 = rd_ccount();
        if (sr != sa || bbr != bba || bcr != bca || posr != posa) {
            puts_s("FAIL: huff_decode k="); put_u32((uint32_t)k); puts_s("\n"); return 51;
        }
        c_hf += (t1 - t0); a_hf += (t2 - t1);
        if (sr < 0) break;
    }
    /* Test invalid-code (-2) on incomplete tree */
    memset(hlens, 0, 16); hlens[0] = 1;
    ref_inf_build(htree, hlens, 16);
    uint8_t ones[4] = { 0xFF, 0xFF, 0xFF, 0xFF };
    bbr = bba = posr = posa = 0; bcr = bca = 0;
    if (ref_huff_decode(&bbr, &bcr, ones, &posr, 4u, htree) != -2 ||
        un_asm_huff_decode(&bba, &bca, ones, &posa, 4u, htree) != -2 ||
        bbr != bba || bcr != bca || posr != posa) {
        puts_s("FAIL: huff_decode -2\n"); return 52;
    }
    print_bench("huff_decode(128B)", c_hf, a_hf);

    /* 10. Shared IMA-ADPCM enc + dec */
    int16_t pr_e = 0, pa_e = 0, pr_d = 0, pa_d = 0;
    uint8_t ir_e = 0, ia_e = 0, ir_d = 0, ia_d = 0;
    uint32_t c_ie = 0, a_ie = 0, c_id = 0, a_id = 0;
    for (int k = 0; k < 256; k++) {
        int16_t s = (k == 0) ? 32767 : (k == 1) ? -32768 : (int16_t)rng32();
        t0 = rd_ccount(); uint8_t nr = ref_ima4_enc_sample(&pr_e, &ir_e, s);
        t1 = rd_ccount(); uint8_t na = un_asm_ima4_enc_sample(&pa_e, &ia_e, s);
        t2 = rd_ccount();
        if (nr != na || pr_e != pa_e || ir_e != ia_e) { puts_s("FAIL: ima4_enc\n"); return 53; }
        c_ie += (t1 - t0); a_ie += (t2 - t1);
        t0 = rd_ccount(); int16_t dr1 = ref_ima4_dec_nib(&pr_d, &ir_d, nr);
        t1 = rd_ccount(); int16_t da1 = un_asm_ima4_dec_nib(&pa_d, &ia_d, na);
        t2 = rd_ccount();
        if (dr1 != da1 || pr_d != pa_d || ir_d != ia_d) { puts_s("FAIL: ima4_dec\n"); return 54; }
        c_id += (t1 - t0); a_id += (t2 - t1);
    }
    print_bench("ima4_enc  (256x) ", c_ie, a_ie);
    print_bench("ima4_dec  (256x) ", c_id, a_id);
    return 0;
}

static int test_phase3(void) {
    uint32_t t0, t1, t2;

    /* 1. 6502/HuC6280 ADC & SBC (binary + BCD decimal) */
    static const uint8_t b65[] = { 0x00, 0x01, 0x09, 0x0A, 0x0F, 0x10, 0x4F, 0x50,
                                   0x7F, 0x80, 0x89, 0x90, 0x99, 0x9A, 0xF0, 0xF9, 0xFF };
    uint32_t c_adc = 0, a_adc = 0, c_sbc = 0, a_sbc = 0;
    for (uint32_t ia = 0; ia < sizeof(b65); ia++) {
        for (uint32_t im = 0; im < sizeof(b65); im++) {
            for (uint32_t pf = 0; pf < 4u; pf++) {
                coproc_6502_t r, a;
                memset(&r, 0, sizeof(r));
                r.a = b65[ia];
                r.p = (uint8_t)(0x24u | ((pf & 1u) ? 0x01u : 0u) | ((pf & 2u) ? 0x08u : 0u));
                a = r;
                t0 = rd_ccount(); ref_p65_adc(&r, b65[im]);
                t1 = rd_ccount(); un_asm_p65_adc(&a, b65[im]);
                t2 = rd_ccount();
                if (r.a != a.a || r.p != a.p) {
                    puts_s("FAIL: p65_adc a="); put_hex32(b65[ia]); puts_s(" m="); put_hex32(b65[im]);
                    puts_s(" pf="); put_u32(pf); puts_s("\n"); return 60;
                }
                c_adc += (t1 - t0); a_adc += (t2 - t1);

                r.a = b65[ia];
                r.p = (uint8_t)(0x34u | ((pf & 1u) ? 0x01u : 0u) | ((pf & 2u) ? 0x08u : 0u));
                a = r;
                t0 = rd_ccount(); ref_p65_sbc(&r, b65[im]);
                t1 = rd_ccount(); un_asm_p65_sbc(&a, b65[im]);
                t2 = rd_ccount();
                if (r.a != a.a || r.p != a.p) {
                    puts_s("FAIL: p65_sbc a="); put_hex32(b65[ia]); puts_s(" m="); put_hex32(b65[im]);
                    puts_s(" pf="); put_u32(pf); puts_s("\n"); return 61;
                }
                c_sbc += (t1 - t0); a_sbc += (t2 - t1);
            }
        }
    }
    print_bench("p65_adc  (1156x) ", c_adc, a_adc);
    print_bench("p65_sbc  (1156x) ", c_sbc, a_sbc);

    /* 2. Z80 / SM83 ALU, INC8, DEC8, CB-SHIFT */
    uint32_t c_za = 0, a_za = 0, c_zs = 0, a_zs = 0;
    for (uint8_t sm = 0; sm < 2u; sm++) {
        for (int k = 0; k < 256; k++) {
            coproc_z80_t r, a;
            memset(&r, 0, sizeof(r));
            r.sm83_mode = sm;
            uint8_t va = (k < 17) ? b65[k] : (uint8_t)rng32();
            uint8_t vv = (k < 17) ? b65[16 - k] : (uint8_t)rng32();
            uint8_t vf = (uint8_t)rng32();
            uint8_t op = (uint8_t)(k & 7);
            r.a = va; r.f = vf; a = r;
            t0 = rd_ccount(); ref_z80_alu(&r, op, vv);
            t1 = rd_ccount(); un_asm_z80_alu(&a, op, vv);
            t2 = rd_ccount();
            if (r.a != a.a || r.f != a.f) {
                puts_s("FAIL: z80_alu sm="); put_u32(sm); puts_s(" op="); put_u32(op); puts_s("\n"); return 62;
            }
            c_za += (t1 - t0); a_za += (t2 - t1);

            r.f = vf; a = r;
            uint8_t ir = ref_z80_inc8(&r, va), ia = un_asm_z80_inc8(&a, va);
            if (ir != ia || r.f != a.f) { puts_s("FAIL: z80_inc8\n"); return 63; }

            r.f = vf; a = r;
            uint8_t dr1 = ref_z80_dec8(&r, va), da1 = un_asm_z80_dec8(&a, va);
            if (dr1 != da1 || r.f != a.f) { puts_s("FAIL: z80_dec8\n"); return 64; }

            r.f = vf; a = r;
            t0 = rd_ccount(); uint8_t sr = ref_z80_cb_shift(&r, op, vv);
            t1 = rd_ccount(); uint8_t sa = un_asm_z80_cb_shift(&a, op, vv);
            t2 = rd_ccount();
            if (sr != sa || r.f != a.f) {
                puts_s("FAIL: z80_cb_shift sm="); put_u32(sm); puts_s(" y="); put_u32(op); puts_s("\n"); return 65;
            }
            c_zs += (t1 - t0); a_zs += (t2 - t1);
        }
    }
    print_bench("z80_alu   (512x) ", c_za, a_za);
    print_bench("z80_shift (512x) ", c_zs, a_zs);

    /* 3. apu_interp_sample (NEAREST, LINEAR, GAUSS4 all 256 fracs) */
    const int16_t *gtab = ref_snes_gauss_ptr();
    uint32_t c_gi = 0, a_gi = 0;
    for (uint32_t interp = 0; interp <= 3u; interp++) {
        for (uint32_t f = 0; f < 256u; f++) {
            int16_t h[4];
            if (f == 0u) { h[0] = 32767; h[1] = 32767; h[2] = 32767; h[3] = 32767; }
            else if (f == 1u) { h[0] = -32768; h[1] = -32768; h[2] = -32768; h[3] = -32768; }
            else if (f == 2u) { h[0] = -32768; h[1] = 32767; h[2] = -32768; h[3] = 32767; }
            else { for (int j = 0; j < 4; j++) h[j] = (int16_t)rng32(); }
            uint32_t ph = (f << 8) | (rng32() & 0xFFFF00FFu);
            t0 = rd_ccount(); int16_t sr = ref_apu_interp_sample(h, ph, interp);
            t1 = rd_ccount(); int16_t sa = un_asm_apu_interp_sample(h, ph, interp, gtab);
            t2 = rd_ccount();
            if (sr != sa) {
                puts_s("FAIL: apu_interp i="); put_u32(interp); puts_s(" f="); put_u32(f); puts_s("\n"); return 66;
            }
            if (interp == 2u) { c_gi += (t1 - t0); a_gi += (t2 - t1); }
        }
    }
    print_bench("apu_gauss4(256x) ", c_gi, a_gi);

    /* 4. apu_blep (edge + fast-exit + extreme inc) */
    static const uint32_t binc[] = { 0u, 1u, 2u, 0x7FFFu, 0x8000u, 0x8001u, 0x123456u, 0x7FFFFFFFu, 0xFFFFFFFFu };
    uint32_t c_bl = 0, a_bl = 0;
    for (uint32_t ii = 0; ii < sizeof(binc)/sizeof(binc[0]); ii++) {
        uint32_t inc = binc[ii];
        uint32_t phs[8] = { 0u, 1u, inc ? inc - 1u : 0u, inc, 0u - 1u, 0u - inc, 0x40000000u, rng32() };
        for (uint32_t pi = 0; pi < 8u; pi++) {
            t0 = rd_ccount(); int32_t sr = ref_apu_blep(phs[pi], inc);
            t1 = rd_ccount(); int32_t sa = un_asm_apu_blep(phs[pi], inc);
            t2 = rd_ccount();
            if (sr != sa) {
                puts_s("FAIL: apu_blep ph="); put_hex32(phs[pi]); puts_s(" inc="); put_hex32(inc); puts_s("\n"); return 67;
            }
            c_bl += (t1 - t0); a_bl += (t2 - t1);
        }
    }
    print_bench("apu_blep   (72x) ", c_bl, a_bl);

    /* 5. apu_lfsr_sid8 & apu_lfsr_sample */
    static const uint8_t lw[] = { 0, 1, 2, 7, 15, 16, 17, 22, 23, 24, 31, 32, 33 };
    uint32_t c_ls = 0, a_ls = 0;
    for (uint32_t i = 0; i < 64u; i++) {
        uint32_t st = rng32();
        if (ref_apu_lfsr_sid8(st) != un_asm_apu_lfsr_sid8(st)) { puts_s("FAIL: lfsr_sid8\n"); return 68; }
        for (uint32_t wi = 0; wi < sizeof(lw); wi++) {
            uint8_t mode = (uint8_t)((i & 3u) << 1);
            t0 = rd_ccount(); int16_t sr = ref_apu_lfsr_sample(st, lw[wi], mode);
            t1 = rd_ccount(); int16_t sa = un_asm_apu_lfsr_sample(st, lw[wi], mode);
            t2 = rd_ccount();
            if (sr != sa) { puts_s("FAIL: lfsr_sample\n"); return 69; }
            c_ls += (t1 - t0); a_ls += (t2 - t1);
        }
    }
    print_bench("lfsr_samp (832x) ", c_ls, a_ls);

    /* 6. fb_blend_px (all 10 modes + exhaustive MUL_TINT) */
    uint32_t c_bp = 0, a_bp = 0;
    for (uint32_t mode = 0; mode <= 10u; mode++) {
        for (uint32_t k = 0; k < 48u; k++) {
            int16_t x = (int16_t)(k & 3u), y = (int16_t)((k >> 2) & 3u);
            uint8_t dst = (uint8_t)rng32(), src = (uint8_t)rng32(), tint = (uint8_t)rng32();
            uint32_t mft = mode | ((k & 1u) << 8) | ((uint32_t)tint << 16);
            t0 = rd_ccount(); uint8_t br = ref_fb_blend_px(x, y, dst, src, mft);
            t1 = rd_ccount(); uint8_t ba = un_asm_fb_blend_px(x, y, dst, src, mft);
            t2 = rd_ccount();
            if (br != ba) {
                puts_s("FAIL: fb_blend_px m="); put_u32(mode); puts_s("\n"); return 70;
            }
            if (mode == 6u) { c_bp += (t1 - t0); a_bp += (t2 - t1); }
        }
    }
    print_bench("fb_blend(mul48x) ", c_bp, a_bp);

    /* 7. fb_put_packed (2bpp & 4bpp x all modes) */
    static const uint8_t pmodes[] = { 0u, 1u, 7u, 8u, 9u };
    for (uint32_t bpp = 0; bpp < 2u; bpp++) {
        for (uint32_t mi = 0; mi < 5u; mi++) {
            uint8_t rr[16], ra[16];
            fill_rand(rr, 16u); memcpy(ra, rr, 16u);
            for (uint32_t x = 0; x < 32u; x++) {
                uint32_t y = x >> 1, c = rng32() & 0xFFu, t = rng32() & 0xFFu;
                uint32_t mb = pmodes[mi] | (bpp ? 0x100u : 0u);
                ref_fb_put_packed(rr, x, y, c, mb, t);
                un_asm_fb_put_packed(ra, x, y, c, mb, t);
            }
            if (memcmp(rr, ra, 16u) != 0) { puts_s("FAIL: fb_put_packed\n"); return 71; }
        }
    }

    /* 8. fb_tilemap_4bpp_row (aligned fast path + arbitrary ix/px/run/transp) */
    uint32_t c_tm = 0, a_tm = 0;
    for (uint32_t tr = 0; tr < 2u; tr++) {
        for (uint32_t ix = 0; ix < 8u; ix++) {
            for (uint32_t px = 0; px < 6u; px++) {
                for (uint32_t run = 0; run <= 8u - ix; run++) {
                    uint8_t trow[4], dr[16], da[16];
                    if (tr && ix == 0 && px == 0) { memset(trow, 0, 4); }
                    else { fill_rand(trow, 4); }
                    fill_rand(dr, 16); memcpy(da, dr, 16);
                    t0 = rd_ccount(); uint32_t tr_r = ref_fb_tilemap_4bpp_row(dr, trow, ix, px, run, tr);
                    t1 = rd_ccount(); uint32_t tr_a = un_asm_fb_tilemap_4bpp_row(da, trow, ix, px, run, tr);
                    t2 = rd_ccount();
                    if (tr_r != tr_a || memcmp(dr, da, 16u) != 0) {
                        puts_s("FAIL: tm4_row\n"); return 72;
                    }
                    if (!tr && ix == 0 && run == 8 && (px & 1u) == 0) {
                        t0 = rd_ccount();
                        for (int rep = 0; rep < 32; rep++) (void)ref_fb_tilemap_4bpp_row(dr, trow, 0u, px, 8u, 0u);
                        t1 = rd_ccount();
                        for (int rep = 0; rep < 32; rep++) (void)un_asm_fb_tilemap_4bpp_row(da, trow, 0u, px, 8u, 0u);
                        t2 = rd_ccount();
                        c_tm += (t1 - t0); a_tm += (t2 - t1);
                    }
                }
            }
        }
    }
    print_bench("tm4_row(fast96x) ", c_tm, a_tm);

    /* 9. planar_px (all 3 fmts x 8 bits) */
    static const uint8_t pfmts[] = { 0u, 1u, 3u };
    uint32_t c_px = 0, a_px = 0;
    for (uint32_t fi = 0; fi < 3u; fi++) {
        for (uint32_t k = 0; k < 16u; k++) {
            uint8_t row[4]; fill_rand(row, 4);
            for (uint8_t b = 0; b < 8u; b++) {
                t0 = rd_ccount(); uint8_t pr = ref_planar_px(row, pfmts[fi], b);
                t1 = rd_ccount(); uint8_t pa = un_asm_planar_px(row, pfmts[fi], b);
                t2 = rd_ccount();
                if (pr != pa) { puts_s("FAIL: planar_px\n"); return 73; }
                c_px += (t1 - t0); a_px += (t2 - t1);
            }
        }
    }
    print_bench("planar_px (384x) ", c_px, a_px);

    /* 10. z80_cc, z80_rd_rp, z80_wr_rp */
    for (uint8_t sm = 0; sm < 2u; sm++) {
        coproc_z80_t r, a;
        memset(&r, 0, sizeof(r)); r.sm83_mode = sm;
        for (int k = 0; k < 64; k++) {
            r.f = (uint8_t)rng32();
            for (uint8_t y = 0; y < 8u; y++) {
                uint8_t cr = ref_z80_cc(&r, y) != 0u;
                uint8_t ca = un_asm_z80_cc(&r, y) != 0u;
                if (cr != ca) { puts_s("FAIL: z80_cc\n"); return 74; }
            }
            a = r;
            for (uint8_t p = 0; p < 4u; p++) {
                uint16_t val = (uint16_t)rng32();
                ref_z80_wr_rp(&r, p, val);
                un_asm_z80_wr_rp(&a, p, val);
                if (ref_z80_rd_rp(&r, p) != un_asm_z80_rd_rp(&a, p) ||
                    memcmp(&r, &a, sizeof(r)) != 0) {
                    puts_s("FAIL: z80_rp\n"); return 75;
                }
            }
        }
    }

    /* 11. apu_adpcm_fast16_step (EXHAUSTIVE: all 16 states x 16 codes x 4-bit & 2-bit!) */
    uint32_t c_f16 = 0, a_f16 = 0;
    for (uint32_t is2 = 0; is2 < 2u; is2++) {
        for (uint8_t st = 0; st < 16u; st++) {
            for (uint8_t code = 0; code < (is2 ? 4u : 16u); code++) {
                uint8_t nsr = 0xAAu, nsa = 0x55u;
                t0 = rd_ccount(); int8_t dr1 = ref_apu_adpcm_fast16_step(st, code, &nsr, is2);
                t1 = rd_ccount(); int8_t da1 = un_asm_apu_adpcm_fast16_step(st, code, &nsa, is2);
                t2 = rd_ccount();
                if (dr1 != da1 || nsr != nsa) { puts_s("FAIL: adpcm_fast16\n"); return 76; }
                c_f16 += (t1 - t0); a_f16 += (t2 - t1);
            }
        }
    }
    print_bench("adpcm_f16 (320x) ", c_f16, a_f16);

    /* 12. apu_lfo_step (all 4 shapes x rate 0 + active rates) */
    uint32_t c_lfo = 0, a_lfo = 0;
    for (uint8_t sh = 0; sh < 5u; sh++) {
        uint16_t phr = (uint16_t)rng32(), pha = phr;
        for (int k = 0; k < 32; k++) {
            uint8_t rate = (k == 0) ? 0u : (uint8_t)(1u + (k * 7u));
            t0 = rd_ccount(); int16_t lr = ref_apu_lfo_step(&phr, sh, rate);
            t1 = rd_ccount(); int16_t la = un_asm_apu_lfo_step(&pha, sh, rate);
            t2 = rd_ccount();
            if (lr != la || phr != pha) { puts_s("FAIL: apu_lfo_step\n"); return 77; }
            c_lfo += (t1 - t0); a_lfo += (t2 - t1);
        }
    }
    print_bench("apu_lfo   (160x) ", c_lfo, a_lfo);
    return 0;
}

static int test_phase4_3d(void) {
    uint32_t t0, t1, t2;

    /* 1. rot2_q14 & mesh_view */
    int32_t m[12] = { 12345, -8192, 6543, -4321, 14000, -3210, 7777, 2222, -13500, 1000, -2000, 5000 };
    uint32_t c_mv = 0, a_mv = 0;
    for (int k = 0; k < 128; k++) {
        int32_t ar = (int32_t)(int16_t)rng32() * 3, br = (int32_t)(int16_t)rng32() * 3;
        int32_t aa = ar, ba = br;
        int32_t c = (int16_t)(rng32() & 0x7FFFu) - 16384;
        int32_t s = (int16_t)(rng32() & 0x7FFFu) - 16384;
        ref_rot2_q14(&ar, &br, c, s);
        un_asm_rot2_q14(&aa, &ba, c, s);
        if (ar != aa || br != ba) { puts_s("FAIL: rot2_q14\n"); return 80; }

        int16_t v[3] = { (int16_t)rng32(), (int16_t)rng32(), (int16_t)rng32() };
        int32_t or_[3], oa[3];
        t0 = rd_ccount(); ref_mesh_view(m, v, or_);
        t1 = rd_ccount(); un_asm_mesh_view(m, v, oa);
        t2 = rd_ccount();
        if (memcmp(or_, oa, 12) != 0) { puts_s("FAIL: mesh_view\n"); return 81; }
        c_mv += (t1 - t0); a_mv += (t2 - t1);
    }
    print_bench("mesh_view (128x) ", c_mv, a_mv);

    /* 1b. mat3_rot5 (identity skips + full 5-angle rotations) */
    uint32_t c_mr = 0, a_mr = 0;
    for (int k = 0; k < 64; k++) {
        int32_t mr[15], ma[15], cs[10];
        for (int j = 0; j < 15; j++) mr[j] = ma[j] = (int32_t)(int16_t)rng32();
        for (int j = 0; j < 5; j++) {
            if ((k + j) % 3 == 0) { cs[2*j] = 16384; cs[2*j+1] = 0; }
            else { cs[2*j] = (int16_t)(rng32() & 0x7FFFu) - 16384; cs[2*j+1] = (int16_t)(rng32() & 0x7FFFu) - 16384; }
        }
        t0 = rd_ccount(); ref_mat3_rot5(mr, cs);
        t1 = rd_ccount(); un_asm_mat3_rot5(ma, cs);
        t2 = rd_ccount();
        if (memcmp(mr, ma, sizeof(mr)) != 0) { puts_s("FAIL: mat3_rot5\n"); return 88; }
        c_mr += (t1 - t0); a_mr += (t2 - t1);
    }
    print_bench("mat3_rot5 (64x)  ", c_mr, a_mr);

    /* 1c. clip_tri_near (all-in, all-out, 1-in, 2-in, extreme 64-bit borrow) */
    uint32_t c_ct = 0, a_ct = 0;
    for (int k = 0; k < 128; k++) {
        int32_t in[9], out_r[12], out_a[12];
        int32_t nz = (k & 1) ? 16 : 1;
        for (int j = 0; j < 9; j++) {
            if (k < 4) in[j] = (j % 3 == 2) ? ((j / 3 == (k & 1)) ? -0x40000000 : 0x40000000) : (int32_t)(int16_t)rng32() * 8;
            else in[j] = (int32_t)(int16_t)rng32();
        }
        memset(out_r, 0xA5, sizeof(out_r));
        memset(out_a, 0xA5, sizeof(out_a));
        t0 = rd_ccount(); int nr = ref_clip_tri_near(in, nz, out_r);
        t1 = rd_ccount(); int na = un_asm_clip_tri_near(in, nz, out_a);
        t2 = rd_ccount();
        if (nr != na || (nr > 0 && memcmp(out_r, out_a, (size_t)nr * 12u) != 0)) {
            puts_s("FAIL: clip_tri_near k="); put_u32((uint32_t)k); puts_s("\n"); return 89;
        }
        c_ct += (t1 - t0); a_ct += (t2 - t1);
    }
    print_bench("clip_tri  (128x) ", c_ct, a_ct);

    /* 1d. mesh_proj_batch (stride 6 & 8, scaled > 32768 axes, near-z mix, nv=0) */
    uint32_t c_mp = 0, a_mp = 0;
    int32_t m_big[12] = { 49152, -12000, 9000, -14000, 42000, -6000, 11000, 5000, -38000, 200, -100, 240 };
    int32_t proj[5] = { 82, 82, 64, 40, 16 };
    for (int st_i = 0; st_i < 2; st_i++) {
        uint32_t stride = st_i ? 8u : 6u;
        uint8_t vbuf[32 * 8];
        uint32_t vr[32 * 2], va[32 * 2];
        int32_t zmr[2], zma[2];
        memset(vr, 0x5A, sizeof(vr)); memset(va, 0x5A, sizeof(va));
        for (int j = 0; j < 32; j++) {
            int16_t *p = (int16_t *)(void *)(vbuf + (uint32_t)j * stride);
            p[0] = (int16_t)((int32_t)(rng32() % 500u) - 250);
            p[1] = (int16_t)((int32_t)(rng32() % 500u) - 250);
            p[2] = (int16_t)((int32_t)(rng32() % 600u) - 300);
        }
        t0 = rd_ccount(); ref_mesh_proj_batch(m_big, vbuf, 32u | (stride << 16), proj, vr, zmr);
        t1 = rd_ccount(); un_asm_mesh_proj_batch(m_big, vbuf, 32u | (stride << 16), proj, va, zma);
        t2 = rd_ccount();
        if (zmr[0] != zma[0] || zmr[1] != zma[1] || memcmp(vr, va, sizeof(vr)) != 0) {
            puts_s("FAIL: mesh_proj_batch st="); put_u32(stride); puts_s("\n"); return 90;
        }
        c_mp += (t1 - t0); a_mp += (t2 - t1);
    }
    print_bench("proj_bat  (64v)  ", c_mp, a_mp);

    /* 2. fb_edge_init (m==0 fast path + m>0 clipped top + pos/neg/zero slopes) */
    uint32_t c_ei = 0, a_ei = 0;
    for (int k = 0; k < 256; k++) {
        int16_t a[2], b[2];
        a[0] = (int16_t)((int32_t)(rng32() % 600u) - 300);
        b[0] = (int16_t)((int32_t)(rng32() % 600u) - 300);
        if (k == 0) b[0] = a[0];
        a[1] = (int16_t)((int32_t)(rng32() % 200u) - 50);
        b[1] = (int16_t)(a[1] + 1 + (int32_t)(rng32() % 180u));
        int32_t y = (k & 3) ? a[1] : (a[1] + (int32_t)(rng32() % (uint32_t)(b[1] - a[1])));
        uint32_t er[5], ea[5];
        t0 = rd_ccount(); ref_fb_edge_init(er, a, b, y);
        t1 = rd_ccount(); un_asm_fb_edge_init(ea, a, b, y);
        t2 = rd_ccount();
        if (memcmp(er, ea, 20) != 0) {
            puts_s("FAIL: fb_edge_init k="); put_u32((uint32_t)k); puts_s("\n"); return 82;
        }
        c_ei += (t1 - t0); a_ei += (t2 - t1);
    }
    print_bench("edge_init (256x) ", c_ei, a_ei);

    /* 3. fb_rows_fast (8bpp, 4bpp, 2bpp, XOR, AND 8bpp Z-buffer + clipped edges + dirty_rows) */
    static uint8_t fbr[64 * 48], fba[64 * 48], zbr[64 * 48], zba[64 * 48];
    uint8_t drty_r[32], drty_a[32];
    static const uint32_t rmodes[] = { 0u, 1u, 2u, 5u, 6u, 8u };
    uint32_t c_rf = 0, a_rf = 0, c_rz = 0, a_rz = 0;
    for (uint32_t mi = 0; mi < 6u; mi++) {
        uint32_t stride = (mi == 0 || mi == 5) ? 64u : (mi == 1 || mi == 3) ? 32u : 16u;
        int16_t top[2] = { 28, 2 }, left[2] = { -6, 42 }, right[2] = { 70, 42 };
        uint32_t er[10], ea[10];
        ref_fb_edge_init(er,     top, left,  4);
        ref_fb_edge_init(er + 5, top, right, 4);
        memcpy(ea, er, sizeof(er));
        fill_rand(fbr, sizeof(fbr)); memcpy(fba, fbr, sizeof(fbr));
        fill_rand(zbr, sizeof(zbr));
        /* Force one row fully occluded (z=0) to verify untouched row stays clean in dirty_rows! */
        memset(zbr + 10u * 64u, 0, 64u);
        memcpy(zba, zbr, sizeof(zbr));
        memset(drty_r, 0, 32); memset(drty_a, 0, 32);
        uint32_t y_end = 4u | (42u << 16);
        uint32_t clip_x = 3u | (61u << 16);
        uint32_t sm = stride | (rmodes[mi] << 16);
        uint32_t fcd = (mi == 5) ? (0x7Au | (0x80u << 8)) : 0xA5u;
        uint8_t *pr[3] = { fbr + 4u * stride, drty_r, (mi == 5) ? (zbr + 4u * stride) : NULL };
        uint8_t *pa[3] = { fba + 4u * stride, drty_a, (mi == 5) ? (zba + 4u * stride) : NULL };
        t0 = rd_ccount(); ref_fb_rows_fast(pr, er, y_end, clip_x, sm, fcd);
        t1 = rd_ccount(); un_asm_fb_rows_fast(pa, ea, y_end, clip_x, sm, fcd);
        t2 = rd_ccount();
        if (memcmp(fbr, fba, sizeof(fbr)) != 0 || memcmp(drty_r, drty_a, 32) != 0 ||
            memcmp(er, ea, sizeof(er)) != 0 || (mi == 5 && memcmp(zbr, zba, sizeof(zbr)) != 0)) {
            puts_s("FAIL: fb_rows_fast m="); put_u32(rmodes[mi]); puts_s("\n"); return 83;
        }
        if (mi == 0) { c_rf = t1 - t0; a_rf = t2 - t1; }
        if (mi == 5) { c_rz = t1 - t0; a_rz = t2 - t1; }
    }
    print_bench("fb_rows8  (38row)", c_rf, a_rf);
    print_bench("fb_rows_z (38row)", c_rz, a_rz);

    uint8_t fr[128], fa[128];

    /* 4. raster_tex_col & raster_tex_span (raw, lit, transparent) */
    uint8_t tex[256], ltab[256];
    fill_rand(tex, 256); fill_rand(ltab, 256);
    tex[0] = 0; tex[17] = 0;
    uint32_t c_tc = 0, a_tc = 0, c_ts = 0, a_ts = 0;
    for (int mode = 0; mode < 4; mode++) {
        const uint8_t *lt = (mode & 1) ? ltab : NULL;
        uint32_t tr = (mode & 2) ? 1u : 0u;
        fill_rand(fbr, 64 * 48); memcpy(fba, fbr, 64 * 48);
        uint32_t pk = 44u | (64u << 9) | (63u << 19) | (tr << 27);
        t0 = rd_ccount(); ref_raster_tex_col(fbr + 10, tex, lt, 0x12345u, 0x18ABCu, pk);
        t1 = rd_ccount(); un_asm_raster_tex_col(fba + 10, tex, lt, 0x12345u, 0x18ABCu, pk);
        t2 = rd_ccount();
        if (memcmp(fbr, fba, 64 * 48) != 0) { puts_s("FAIL: tex_col\n"); return 85; }
        c_tc += (t1 - t0); a_tc += (t2 - t1);

        fill_rand(fr, 128); memcpy(fa, fr, 128);
        uint32_t uvs[4] = { 0x12345u, 0x15555u, 0x23456u, 0x09999u };
        uint32_t cft = 120u | (4u << 16) | (tr << 24);
        t0 = rd_ccount(); ref_raster_tex_span(fr, tex, lt, uvs, cft, 15u | (15u << 16));
        t1 = rd_ccount(); un_asm_raster_tex_span(fa, tex, lt, uvs, cft, 15u | (15u << 16));
        t2 = rd_ccount();
        if (memcmp(fr, fa, 128) != 0) { puts_s("FAIL: tex_span\n"); return 86; }
        c_ts += (t1 - t0); a_ts += (t2 - t1);
    }
    print_bench("tex_col  (176px) ", c_tc, a_tc);
    print_bench("tex_span (480px) ", c_ts, a_ts);

    /* 6. portal_eff_light, portal_shade_px, portal_flat_step */
    static uint8_t pal[512]; fill_rand(pal, sizeof(pal));
    uint32_t c_ps = 0, a_ps = 0, c_pf = 0, a_pf = 0;
    for (int k = 0; k < 128; k++) {
        uint8_t sl = (uint8_t)rng32();
        int32_t dw = (int32_t)(rng32() % 2000u) - 200;
        int32_t ct = (int32_t)(rng32() % 120u) - 60;
        if (ref_portal_eff_light(sl, dw, ct) != un_asm_portal_eff_light(sl, dw, ct)) {
            puts_s("FAIL: portal_eff_light\n"); return 87;
        }
        const uint8_t *pptr = (k & 3) == 0 ? pal : NULL;
        uint32_t bpp = (uint32_t)(k & 3);
        uint32_t cfg = (uint32_t)sizeof(pal) | (2u << 16) | (bpp << 24) |
                       (((uint32_t)(k >> 2) & 1u) << 26) | (((uint32_t)(k >> 3) & 1u) << 27);
        uint32_t re = (rng32() & 0xFFu) | ((rng32() & 0xFFu) << 8);
        if (bpp == 1u) re = (re & 0xFF00u) | (re & 3u);
        uint32_t xyw = (rng32() & 15u) | ((rng32() & 0xFFu) << 8);
        t0 = rd_ccount(); uint8_t sr = ref_portal_shade_px(pptr, cfg, re, xyw);
        t1 = rd_ccount(); uint8_t sa = un_asm_portal_shade_px(pptr, cfg, re, xyw);
        t2 = rd_ccount();
        if (sr != sa) { puts_s("FAIL: portal_shade_px k="); put_u32((uint32_t)k); puts_s("\n"); return 88; }
        if (bpp == 1u && !pptr) { c_ps += (t1 - t0); a_ps += (t2 - t1); }

        int32_t fp[6] = {
            (int32_t)(1u + (rng32() & 0x3FFFu)),
            (int32_t)(int16_t)rng32(), (int32_t)(int16_t)rng32(),
            (int32_t)(int16_t)rng32() >> 2, (int32_t)(int16_t)rng32() >> 2,
            (int32_t)(32u + (rng32() & 0x1FFu))
        };
        uint32_t inv = (k == 0) ? 65536u : (65536u / (1u + (rng32() % 200u)));
        int32_t ur[3], ua[3];
        t0 = rd_ccount(); ref_portal_flat_step(fp, inv, ur);
        t1 = rd_ccount(); un_asm_portal_flat_step(fp, inv, ua);
        t2 = rd_ccount();
        if (memcmp(ur, ua, 12) != 0) { puts_s("FAIL: portal_flat_step\n"); return 89; }
        c_pf += (t1 - t0); a_pf += (t2 - t1);
    }
    print_bench("portal_sh(2bpp)  ", c_ps, a_ps);
    print_bench("portal_fl(128x)  ", c_pf, a_pf);

    /* 7. sphere_shade_px (regular, black 8-ball, spec, dither) */
    int32_t lhv[6] = { -38, -56, 108, -22, -32, 121 };
    uint32_t c_ss = 0, a_ss = 0;
    for (int k = 0; k < 256; k++) {
        int32_t nx = (int32_t)(rng32() % 255u) - 127;
        int32_t ny = (int32_t)(rng32() % 255u) - 127;
        int32_t nz = (int32_t)(rng32() % 128u);
        uint8_t col = (k < 32) ? 0u : (uint8_t)rng32();
        uint32_t cfx = (uint32_t)col | ((uint32_t)(k & 3) << 8) | ((uint32_t)(k & 15) << 10);
        t0 = rd_ccount(); uint8_t sr = ref_sphere_shade_px(nx, ny, nz, lhv, cfx);
        t1 = rd_ccount(); uint8_t sa = un_asm_sphere_shade_px(nx, ny, nz, lhv, cfx);
        t2 = rd_ccount();
        if (sr != sa) { puts_s("FAIL: sphere_shade_px\n"); return 90; }
        c_ss += (t1 - t0); a_ss += (t2 - t1);
    }
    print_bench("sphere_sh (256x) ", c_ss, a_ss);

    /* 8. atan2_u16 */
    uint32_t c_at = 0, a_at = 0;
    static const int16_t aedge[] = { 0, 1, -1, 127, -127, 1000, -1000, 32767, -32768 };
    for (uint32_t i = 0; i < 9u; i++) {
        for (uint32_t j = 0; j < 9u; j++) {
            t0 = rd_ccount(); uint16_t ar = ref_atan2_u16(aedge[i], aedge[j]);
            t1 = rd_ccount(); uint16_t aa = un_asm_atan2_u16(aedge[i], aedge[j]);
            t2 = rd_ccount();
            if (ar != aa) { puts_s("FAIL: atan2_u16 edge\n"); return 91; }
            c_at += (t1 - t0); a_at += (t2 - t1);
        }
    }
    for (int k = 0; k < 128; k++) {
        int16_t y = (int16_t)rng32(), x = (int16_t)rng32();
        t0 = rd_ccount(); uint16_t ar = ref_atan2_u16(y, x);
        t1 = rd_ccount(); uint16_t aa = un_asm_atan2_u16(y, x);
        t2 = rd_ccount();
        if (ar != aa) { puts_s("FAIL: atan2_u16 rand\n"); return 92; }
        c_at += (t1 - t0); a_at += (t2 - t1);
    }
    print_bench("atan2_u16 (209x) ", c_at, a_at);
    return 0;
}

static int test_phase5_apu_m09(void) {
    uint32_t t0, t1, t2;

    /* 1. apu_echo (normal + half-rate, damp=0 & nonzero, negative /256, wrap) */
    typedef struct {
        int8_t *buf; uint16_t len, pos; int32_t lp, last;
        uint8_t flags, wet, fb, damp, div; uint16_t pad;
    } echo_blk_t;
    int8_t ebufr[32], ebufa[32];
    int32_t er[16], ea[16];
    uint32_t c_ec = 0, a_ec = 0;
    for (uint32_t k = 0; k < 8u; k++) {
        fill_rand((uint8_t *)ebufr, 32u); memcpy(ebufa, ebufr, 32u);
        for (int j = 0; j < 16; j++) er[j] = ea[j] = (int32_t)(int16_t)rng32() * 3;
        echo_blk_t br = { ebufr, 23u, (uint16_t)(k * 3u % 23u), (int32_t)(int16_t)rng32(), (int32_t)(int16_t)rng32(),
                          (uint8_t)((k & 1u) ? 3u : 1u), (uint8_t)(80u + k * 20u), (uint8_t)(160u),
                          (uint8_t)((k & 2u) ? 0u : 180u), (uint8_t)(k & 1u), 0u };
        echo_blk_t ba = br; ba.buf = ebufa;
        uint32_t mv = (k == 0) ? 255u : (uint32_t)(100u + k * 19u);
        t0 = rd_ccount(); ref_apu_echo(&br, er, 16u, mv);
        t1 = rd_ccount(); un_asm_apu_echo(&ba, ea, 16u, mv);
        t2 = rd_ccount();
        if (memcmp(er, ea, sizeof(er)) != 0 || memcmp(ebufr, ebufa, 32u) != 0 ||
            br.pos != ba.pos || br.lp != ba.lp || br.last != ba.last || br.div != ba.div) {
            puts_s("FAIL: apu_echo k="); put_u32(k); puts_s("\n"); return 95;
        }
        c_ec += (t1 - t0); a_ec += (t2 - t1);
    }
    print_bench("apu_echo (128sm) ", c_ec, a_ec);

    /* 2. apu_finish (all 8 filter modes + LUT + wet + soft_clip + 1M SVF2 skip) */
    uint8_t lut[256]; fill_rand(lut, 256u);
    uint8_t ahdr[20];
    int32_t out_r[16], out_a[16], dry[16], wet[16], zr[5], za[5];
    uint32_t c_ff = 0, a_ff = 0, c_fs = 0, a_fs = 0;
    for (uint32_t fm = 0; fm < 9u; fm++) {
        uint32_t mode = (fm == 8u) ? 7u : fm;
        uint32_t apu_new = (fm == 8u) ? 0u : 1u; /* fm==8 tests 1M SVF2 disabled */
        for (uint32_t sub = 0; sub < 4u; sub++) {
            memset(ahdr, 0, sizeof(ahdr));
            ahdr[1] = (uint8_t)((sub & 1u) ? 2u : 0u); /* SOFT_CLIP */
            ahdr[3] = (uint8_t)(sub == 0 ? 255u : 180u); /* master_vol */
            ahdr[5] = (uint8_t)mode;
            ahdr[6] = (uint8_t)((sub & 2u) ? 0u : 96u);  /* lp_alpha */
            ahdr[7] = (uint8_t)((sub & 2u) ? 0u : 230u); /* hp_alpha */
            ahdr[8] = (uint8_t)((sub & 2u) ? 0u : 48u);  /* svf_f */
            ahdr[9] = (uint8_t)(1u + (sub * 2u & 7u));   /* svf_mix */
            uint16_t sc[4] = { 12000u, 8500u, 6000u, 14000u };
            memcpy(ahdr + 10, sc, 8u);
            ahdr[18] = (uint8_t)((sub & 2u) ? 0u : 160u); /* svf_q */
            for (int j = 0; j < 16; j++) {
                out_r[j] = out_a[j] = (int32_t)(int16_t)rng32() * 5;
                dry[j] = (int32_t)(int16_t)rng32() * 2;
                wet[j] = (int32_t)(int16_t)rng32();
            }
            for (int j = 0; j < 5; j++) zr[j] = za[j] = (int32_t)(int16_t)rng32();
            const void *ptrs[3] = { dry, (sub & 1u) ? wet : NULL, (sub == 3u) ? lut : NULL };
            uint32_t nf = 16u | (apu_new << 8);
            t0 = rd_ccount(); ref_apu_finish(out_r, ptrs, zr, ahdr, nf);
            t1 = rd_ccount(); un_asm_apu_finish(out_a, ptrs, za, ahdr, nf);
            t2 = rd_ccount();
            if (memcmp(out_r, out_a, sizeof(out_r)) != 0 || memcmp(zr, za, sizeof(zr)) != 0) {
                puts_s("FAIL: apu_finish fm="); put_u32(fm); puts_s(" sub="); put_u32(sub); puts_s("\n"); return 96;
            }
            if (fm == 0u && sub < 2u) { c_ff += (t1 - t0); a_ff += (t2 - t1); }
            if (fm == 7u) { c_fs += (t1 - t0); a_fs += (t2 - t1); }
        }
    }
    print_bench("apu_fin(fast32)  ", c_ff, a_ff);
    print_bench("apu_fin(SVF2 64) ", c_fs, a_fs);

    /* 3. apu_sine (all 8 OPL waveforms x edge & random phases) */
    static const uint32_t ph_edge[] = {
        0u, 1u, 0x3FFFFFFFu, 0x40000000u, 0x7FFFFFFFu, 0x80000000u, 0xBFFFFFFFu, 0xC0000000u, 0xFFFFFFFFu
    };
    uint32_t c_as = 0, a_as = 0;
    for (uint32_t ws = 0; ws < 8u; ws++) {
        for (uint32_t k = 0; k < 48u; k++) {
            uint32_t ph = (k < 9u) ? ph_edge[k] : rng32();
            t0 = rd_ccount(); int32_t sr = ref_apu_sine(ph, ws);
            t1 = rd_ccount(); int32_t sa = un_asm_apu_sine(ph, ws);
            t2 = rd_ccount();
            if (sr != sa) { puts_s("FAIL: apu_sine ws="); put_u32(ws); puts_s("\n"); return 97; }
            c_as += (t1 - t0); a_as += (t2 - t1);
        }
    }
    print_bench("apu_sine (384x)  ", c_as, a_as);

    /* 4. apu_enc_fast16_sym (4-bit & 2-bit x all 16 states x edge/rand targets) */
    static const uint8_t ftgt[] = { 0u, 1u, 64u, 127u, 128u, 192u, 254u, 255u };
    uint32_t c_ef4 = 0, a_ef4 = 0, c_ef2 = 0, a_ef2 = 0;
    for (uint32_t is2 = 0; is2 < 2u; is2++) {
        for (uint8_t st = 0; st < 16u; st++) {
            for (uint32_t k = 0; k < 16u; k++) {
                uint8_t sr = st, sa = st;
                uint8_t ar = (k < 8u) ? ftgt[k] : (uint8_t)rng32(), aa = ar;
                uint8_t tgt = (k < 8u) ? ftgt[7u - k] : (uint8_t)rng32();
                t0 = rd_ccount(); uint8_t cr = ref_apu_enc_fast16_sym(&sr, &ar, tgt, is2);
                t1 = rd_ccount(); uint8_t ca = un_asm_apu_enc_fast16_sym(&sa, &aa, tgt, is2);
                t2 = rd_ccount();
                if (cr != ca || sr != sa || ar != aa) {
                    puts_s("FAIL: enc_fast16 is2="); put_u32(is2); puts_s(" st="); put_u32(st); puts_s("\n"); return 98;
                }
                if (is2) { c_ef2 += (t1 - t0); a_ef2 += (t2 - t1); }
                else     { c_ef4 += (t1 - t0); a_ef4 += (t2 - t1); }
            }
        }
    }
    print_bench("enc_f16_4 (256x) ", c_ef4, a_ef4);
    print_bench("enc_f16_2 (256x) ", c_ef2, a_ef2);

    /* 5. apu_scale_mix (all 3 modes) */
    int16_t or_[16], oa[16], mv[16];
    int32_t br[16], ba[16];
    uint32_t c_sm = 0, a_sm = 0;
    for (uint32_t md = 0; md < 3u; md++) {
        for (int j = 0; j < 16; j++) {
            or_[j] = oa[j] = (j == 0) ? -32768 : (j == 1) ? 32767 : (int16_t)rng32();
            mv[j] = (j == 0) ? -32768 : (int16_t)rng32();
            br[j] = ba[j] = (int32_t)(int16_t)rng32();
        }
        uint32_t gm = 213u | (md << 16);
        void *pr = (md == 0u) ? (void *)br : (void *)mv;
        void *pa = (md == 0u) ? (void *)ba : (void *)mv;
        t0 = rd_ccount(); int16_t yr = ref_apu_scale_mix(or_, pr, 16u, gm);
        t1 = rd_ccount(); int16_t ya = un_asm_apu_scale_mix(oa, pa, 16u, gm);
        t2 = rd_ccount();
        if (yr != ya || memcmp(or_, oa, sizeof(or_)) != 0 || memcmp(br, ba, sizeof(br)) != 0) {
            puts_s("FAIL: apu_scale_mix md="); put_u32(md); puts_s("\n"); return 99;
        }
        c_sm += (t1 - t0); a_sm += (t2 - t1);
    }
    print_bench("scale_mix (48sm) ", c_sm, a_sm);

    /* 6. apu_pinc_mod (edge & random 64-bit vibrato/pitch-mod) */
    static const uint32_t pe[] = { 0u, 1u, 0xFFFFu, 0x10000u, 0x7FFFFFFFu, 0x80000000u, 0xFFFFFFFFu };
    static const int32_t se[] = { 0, 1, -1, 32640, -32640, 8355840, -8355840 };
    static const uint32_t shs[] = { 16u, 18u, 23u };
    uint32_t c_pm = 0, a_pm = 0;
    for (uint32_t si = 0; si < 3u; si++) {
        for (uint32_t ac = 0; ac < 2u; ac++) {
            for (uint32_t i = 0; i < 7u; i++) {
                for (uint32_t j = 0; j < 7u; j++) {
                    uint32_t rr = ref_apu_pinc_mod(pe[i], se[j], shs[si] | (ac << 8));
                    uint32_t ra = un_asm_apu_pinc_mod(pe[i], se[j], shs[si] | (ac << 8));
                    if (rr != ra) { puts_s("FAIL: pinc_mod edge\n"); return 100; }
                }
            }
            for (int k = 0; k < 32; k++) {
                uint32_t p = rng32();
                int32_t sc = ((int32_t)(int16_t)rng32()) * (int32_t)(rng32() & 255u);
                t0 = rd_ccount(); uint32_t rr = ref_apu_pinc_mod(p, sc, shs[si] | (ac << 8));
                t1 = rd_ccount(); uint32_t ra = un_asm_apu_pinc_mod(p, sc, shs[si] | (ac << 8));
                t2 = rd_ccount();
                if (rr != ra) { puts_s("FAIL: pinc_mod rand\n"); return 101; }
                c_pm += (t1 - t0); a_pm += (t2 - t1);
            }
        }
    }
    print_bench("pinc_mod (192x)  ", c_pm, a_pm);

    /* 7. Motorola 6809 add8, sub8, addsub16, unary, cond */
    static const uint8_t b09[] = { 0x00, 0x01, 0x0F, 0x10, 0x7F, 0x80, 0xFE, 0xFF };
    uint32_t c_m9a = 0, a_m9a = 0, c_m9u = 0, a_m9u = 0;
    for (uint32_t ia = 0; ia < 8u; ia++) {
        for (uint32_t ib = 0; ib < 8u; ib++) {
            for (uint8_t cin = 0; cin < 2u; cin++) {
                coproc_6809_t cr, ca;
                memset(&cr, 0, sizeof(cr)); cr.cc = (uint8_t)rng32(); ca = cr;
                t0 = rd_ccount(); uint8_t r1 = ref_m09_add8(&cr, b09[ia], b09[ib], cin);
                t1 = rd_ccount(); uint8_t r2 = un_asm_m09_add8(&ca, b09[ia], b09[ib], cin);
                t2 = rd_ccount();
                if (r1 != r2 || cr.cc != ca.cc) { puts_s("FAIL: m09_add8\n"); return 102; }
                c_m9a += (t1 - t0); a_m9a += (t2 - t1);

                cr.cc = (uint8_t)rng32(); ca = cr;
                if (ref_m09_sub8(&cr, b09[ia], b09[ib], cin) != un_asm_m09_sub8(&ca, b09[ia], b09[ib], cin) ||
                    cr.cc != ca.cc) { puts_s("FAIL: m09_sub8\n"); return 103; }
            }
        }
    }
    static const uint16_t w09[] = { 0x0000, 0x0001, 0x7FFF, 0x8000, 0xFFFE, 0xFFFF };
    for (uint32_t is_sub = 0; is_sub < 2u; is_sub++) {
        for (uint32_t ia = 0; ia < 6u; ia++) {
            for (uint32_t ib = 0; ib < 6u; ib++) {
                coproc_6809_t cr, ca;
                memset(&cr, 0, sizeof(cr)); cr.cc = (uint8_t)rng32(); ca = cr;
                if (ref_m09_addsub16(&cr, w09[ia], w09[ib], is_sub) != un_asm_m09_addsub16(&ca, w09[ia], w09[ib], is_sub) ||
                    cr.cc != ca.cc) { puts_s("FAIL: m09_addsub16\n"); return 104; }
            }
        }
    }
    for (uint8_t low = 0; low < 16u; low++) {
        for (uint32_t iv = 0; iv < 8u; iv++) {
            for (uint8_t cin = 0; cin < 2u; cin++) {
                coproc_6809_t cr, ca;
                memset(&cr, 0, sizeof(cr)); cr.cc = (uint8_t)((rng32() & 0xFEu) | cin); ca = cr;
                int wbr = -1, wba = -2;
                t0 = rd_ccount(); uint8_t r1 = ref_m09_unary(&cr, low, b09[iv], &wbr);
                t1 = rd_ccount(); uint8_t r2 = un_asm_m09_unary(&ca, low, b09[iv], &wba);
                t2 = rd_ccount();
                if (r1 != r2 || cr.cc != ca.cc || wbr != wba) {
                    puts_s("FAIL: m09_unary low="); put_u32(low); puts_s("\n"); return 105;
                }
                c_m9u += (t1 - t0); a_m9u += (t2 - t1);
            }
        }
    }
    /* EXHAUSTIVE m09_cond: all 16 flag combos x all 16 branch codes */
    for (uint8_t fl = 0; fl < 16u; fl++) {
        for (uint8_t code = 0; code < 16u; code++) {
            uint8_t cc = (uint8_t)(0xA0u | fl);
            if ((ref_m09_cond(cc, code) != 0) != (un_asm_m09_cond(cc, code) != 0)) {
                puts_s("FAIL: m09_cond\n"); return 106;
            }
        }
    }
    print_bench("m09_add8  (128x) ", c_m9a, a_m9a);
    print_bench("m09_unary (256x) ", c_m9u, a_m9u);
    return 0;
}

static int test_phase6(void) {
    uint32_t t0, t1, t2;
    /* 1. SNES BRR4 sample decoder (all 4 filters x shifts 0..15 x both nibbles) */
    uint32_t c_brr = 0, a_brr = 0;
    for (uint32_t filt = 0; filt < 4u; filt++) {
        for (uint32_t sh = 0; sh < 16u; sh++) {
            uint8_t hdr = (uint8_t)((sh << 4) | (filt << 2));
            int16_t sr[2] = { (int16_t)((rng32() & 0x7FFFu) - 16384), (int16_t)((rng32() & 0x7FFFu) - 16384) };
            int16_t sa[2] = { sr[0], sr[1] };
            for (uint32_t k = 0; k < 8u; k++) {
                uint8_t b = (uint8_t)rng32();
                t0 = rd_ccount(); int16_t r1 = ref_apu_brr4_step(sr, hdr, b, k & 1u);
                t1 = rd_ccount(); int16_t r2 = un_asm_apu_brr4_step(sa, hdr, b, k & 1u);
                t2 = rd_ccount();
                if (r1 != r2 || sr[0] != sa[0] || sr[1] != sa[1]) {
                    puts_s("FAIL: brr4_step filt="); put_u32(filt); puts_s(" sh="); put_u32(sh); puts_s("\n"); return 110;
                }
                c_brr += (t1 - t0); a_brr += (t2 - t1);
            }
        }
    }
    print_bench("apu_brr4 (512s)  ", c_brr, a_brr);

    /* 2. Precision 1/2/4-bit ADPCM */
    uint32_t c_pr = 0, a_pr = 0;
    for (uint32_t mode = 0; mode < 3u; mode++) {
        uint8_t sr[5] = { 0x80u, (uint8_t)(mode == 2u ? 7u : 2u), 0u, 0u, 0u };
        uint8_t sa[5] = { sr[0], sr[1], 0u, 0u, 0u };
        for (uint32_t k = 0; k < 128u; k++) {
            uint32_t code = (k < 16u) ? 0xFu : (k < 32u) ? 0u : (rng32() & 15u);
            t0 = rd_ccount(); int16_t r1 = ref_apu_prec_step(sr, code, mode);
            t1 = rd_ccount(); int16_t r2 = un_asm_apu_prec_step(sa, code, mode);
            t2 = rd_ccount();
            if (r1 != r2 || memcmp(sr, sa, 5u) != 0) {
                puts_s("FAIL: apu_prec_step mode="); put_u32(mode); puts_s("\n"); return 111;
            }
            c_pr += (t1 - t0); a_pr += (t2 - t1);
        }
    }
    print_bench("apu_prec (384s)  ", c_pr, a_pr);

    /* 3. G.711 u-law encode & decode (exhaustive decode + 512 edge/rand encode) */
    for (uint32_t u = 0; u < 256u; u++) {
        if (ref_uv_ulaw_dec((uint8_t)u) != un_asm_uv_ulaw_dec((uint8_t)u)) {
            puts_s("FAIL: uv_ulaw_dec u="); put_u32(u); puts_s("\n"); return 112;
        }
    }
    static const int16_t ul_edges[] = { -32768, -32636, -32635, -16384, -256, -124, -123, -1, 0, 1, 123, 124, 255, 256, 16384, 32635, 32636, 32767 };
    uint32_t c_ul = 0, a_ul = 0;
    for (uint32_t i = 0; i < 18u; i++) {
        if (ref_uv_ulaw_enc(ul_edges[i]) != un_asm_uv_ulaw_enc(ul_edges[i])) {
            puts_s("FAIL: uv_ulaw_enc edge\n"); return 113;
        }
    }
    for (uint32_t i = 0; i < 256u; i++) {
        int16_t s = (int16_t)rng32();
        t0 = rd_ccount(); uint8_t e1 = ref_uv_ulaw_enc(s);
        t1 = rd_ccount(); uint8_t e2 = un_asm_uv_ulaw_enc(s);
        t2 = rd_ccount();
        if (e1 != e2) { puts_s("FAIL: uv_ulaw_enc rand\n"); return 114; }
        c_ul += (t1 - t0); a_ul += (t2 - t1);
    }
    print_bench("uv_ulaw_enc(256) ", c_ul, a_ul);

    /* 4. VDP 1bpp->8bpp expanders (TMS9918A & STIC) */
    uint8_t dr[16], da[16], mr[16], ma[16];
    uint32_t c_ex = 0, a_ex = 0;
    for (uint32_t bits = 0; bits < 256u; bits++) {
        uint8_t fg = (uint8_t)((bits * 7u) & 15u), bg = (uint8_t)((bits * 3u + 1u) & 15u);
        uint32_t cnt = (bits & 1u) ? 8u : 6u;
        memset(dr, 0xCC, sizeof(dr)); memset(da, 0xCC, sizeof(da));
        t0 = rd_ccount(); ref_expand_1bpp(dr, bits, fg, bg, cnt);
        t1 = rd_ccount(); un_asm_expand_1bpp(da, bits, fg, bg, cnt);
        t2 = rd_ccount();
        if (memcmp(dr, da, sizeof(dr)) != 0) { puts_s("FAIL: expand_1bpp\n"); return 115; }
        c_ex += (t1 - t0); a_ex += (t2 - t1);
        memset(mr, 0xAA, sizeof(mr)); memset(ma, 0xAA, sizeof(ma));
        ref_expand_1bpp_mask(dr, mr, bits, fg, bg);
        un_asm_expand_1bpp_mask(da, ma, bits, fg, bg);
        if (memcmp(dr, da, 8u) != 0 || memcmp(mr, ma, 8u) != 0) { puts_s("FAIL: expand_1bpp_mask\n"); return 116; }
    }
    print_bench("expand_1bpp(256) ", c_ex, a_ex);

    /* 5. Rotozoom scanline span (wrap + clip x key + nokey) */
    static uint8_t rz_sh[64 * 64], rz_dr[160], rz_da[160];
    for (uint32_t i = 0; i < sizeof(rz_sh); i++) rz_sh[i] = (uint8_t)(rng32() & 0xFFu);
    uint32_t c_rz = 0, a_rz = 0;
    for (uint32_t wrap = 0; wrap < 2u; wrap++) {
        for (uint32_t use_k = 0; use_k < 2u; use_k++) {
            int32_t uvs[4] = { -5 * 65536, 48000, -3 * 65536, 22000 };
            uint32_t cs = 160u | (64u << 16);
            uint32_t wh = wrap ? (63u | 0x8000u | (63u << 16)) : (48u | (40u << 16));
            int32_t key = use_k ? (int32_t)rz_sh[0] : -1;
            memset(rz_dr, 0x55, sizeof(rz_dr)); memset(rz_da, 0x55, sizeof(rz_da));
            t0 = rd_ccount(); uint32_t d1 = ref_rotozoom_span(rz_dr, rz_sh, uvs, cs, wh, key);
            t1 = rd_ccount(); uint32_t d2 = un_asm_rotozoom_span(rz_da, rz_sh, uvs, cs, wh, key);
            t2 = rd_ccount();
            if (d1 != d2 || memcmp(rz_dr, rz_da, sizeof(rz_dr)) != 0) {
                puts_s("FAIL: rotozoom_span\n"); return 117;
            }
            c_rz += (t1 - t0); a_rz += (t2 - t1);
        }
    }
    print_bench("rotozoom (4x160) ", c_rz, a_rz);

    /* 6. 8bpp Bresenham fb_line_8bpp (all 8 octants + horiz/vert/point + dirty_rows) */
    static uint8_t fb_r[128 * 96], fb_a[128 * 96];
    uint8_t dty_r[32], dty_a[32];
    static const uint16_t pts[12][4] = {
        {0,0,127,95}, {127,95,0,0}, {127,0,0,95}, {0,95,127,0},
        {10,20,120,20}, {120,20,10,20}, {50,5,50,90}, {50,90,50,5},
        {42,42,42,42}, {10,7,115,31}, {115,88,12,7}, {63,0,64,95}
    };
    uint32_t c_ln = 0, a_ln = 0;
    for (uint32_t i = 0; i < 12u; i++) {
        memset(fb_r, 0, sizeof(fb_r)); memset(fb_a, 0, sizeof(fb_a));
        memset(dty_r, 0, sizeof(dty_r)); memset(dty_a, 0, sizeof(dty_a));
        uint32_t p0 = (uint32_t)pts[i][0] | ((uint32_t)pts[i][1] << 16);
        uint32_t p1 = (uint32_t)pts[i][2] | ((uint32_t)pts[i][3] << 16);
        t0 = rd_ccount(); ref_fb_line_8bpp(fb_r, dty_r, 128u, p0, p1, 0xA5u + i);
        t1 = rd_ccount(); un_asm_fb_line_8bpp(fb_a, dty_a, 128u, p0, p1, 0xA5u + i);
        t2 = rd_ccount();
        if (memcmp(fb_r, fb_a, sizeof(fb_r)) != 0 || memcmp(dty_r, dty_a, sizeof(dty_r)) != 0) {
            puts_s("FAIL: fb_line_8bpp i="); put_u32(i); puts_s("\n"); return 118;
        }
        c_ln += (t1 - t0); a_ln += (t2 - t1);
    }
    print_bench("fb_line (12 oct) ", c_ln, a_ln);

    /* 7. 6502 cmp, bit, alu_rd */
    static const uint8_t b65[] = { 0x00, 0x01, 0x3F, 0x40, 0x7F, 0x80, 0xC0, 0xFF };
    for (uint32_t i = 0; i < 8u; i++) {
        for (uint32_t j = 0; j < 8u; j++) {
            coproc_6502_t cr, ca;
            memset(&cr, 0, sizeof(cr)); cr.a = b65[i]; cr.p = (uint8_t)rng32(); ca = cr;
            ref_p65_cmp(&cr, b65[i], b65[j]); un_asm_p65_cmp(&ca, b65[i], b65[j]);
            if (cr.p != ca.p) { puts_s("FAIL: p65_cmp\n"); return 119; }
            cr.p = (uint8_t)rng32(); ca = cr;
            ref_p65_bit(&cr, b65[i], b65[j]); un_asm_p65_bit(&ca, b65[i], b65[j]);
            if (cr.p != ca.p) { puts_s("FAIL: p65_bit\n"); return 120; }
            for (uint8_t op = 0; op < 8u; op++) {
                cr.a = b65[i]; cr.p = (uint8_t)rng32(); ca = cr;
                ref_p65_alu_rd(&cr, op, b65[j]); un_asm_p65_alu_rd(&ca, op, b65[j]);
                if (cr.a != ca.a || cr.p != ca.p) { puts_s("FAIL: p65_alu_rd\n"); return 121; }
            }
        }
    }

    /* 8. Z80 & SM83 DAA (exhaustive flags x representative A values) */
    uint32_t c_daa = 0, a_daa = 0;
    static const uint8_t daa_a[] = { 0x00, 0x05, 0x09, 0x0A, 0x0F, 0x60, 0x89, 0x8A, 0x99, 0x9A, 0xA0, 0xA9, 0xAA, 0xF9, 0xFA, 0xFF };
    for (uint8_t sm = 0; sm < 2u; sm++) {
        for (uint32_t ia = 0; ia < 16u; ia++) {
            for (uint32_t fl = 0; fl < 8u; fl++) {
                coproc_z80_t cr, ca;
                memset(&cr, 0, sizeof(cr));
                cr.a = daa_a[ia]; cr.sm83_mode = sm;
                cr.f = sm ? (uint8_t)(fl << 4)
                          : (uint8_t)(((fl & 1u) ? 1u : 0u) | ((fl & 2u) ? 2u : 0u) | ((fl & 4u) ? 0x10u : 0u));
                ca = cr;
                t0 = rd_ccount(); ref_z80_daa(&cr);
                t1 = rd_ccount(); un_asm_z80_daa(&ca);
                t2 = rd_ccount();
                if (cr.a != ca.a || cr.f != ca.f) {
                    puts_s("FAIL: z80_daa sm="); put_u32(sm); puts_s(" a="); put_u32(daa_a[ia]); puts_s("\n"); return 122;
                }
                c_daa += (t1 - t0); a_daa += (t2 - t1);
            }
        }
    }
    print_bench("z80_daa  (256x)  ", c_daa, a_daa);

    /* 9. CP1610 addsub, cond (exhaustive), shift (all 64 opcodes x edges) */
    static const uint16_t w16[] = { 0x0000, 0x0001, 0x007F, 0x0080, 0x00FF, 0x7FFF, 0x8000, 0xC001, 0xFFFE, 0xFFFF };
    for (uint32_t is_sub = 0; is_sub < 2u; is_sub++) {
        for (uint32_t ia = 0; ia < 10u; ia++) {
            for (uint32_t ib = 0; ib < 10u; ib++) {
                coproc_cp1610_t cr, ca;
                memset(&cr, 0, sizeof(cr)); cr.flags = 0xF0u; ca = cr;
                uint16_t r1 = ref_cp16_addsub(&cr, w16[ia], w16[ib], is_sub);
                uint16_t r2 = un_asm_cp16_addsub(&ca, w16[ia], w16[ib], is_sub);
                if (r1 != r2 || cr.flags != ca.flags) { puts_s("FAIL: cp16_addsub\n"); return 123; }
            }
        }
    }
    for (uint32_t fl = 0; fl < 16u; fl++) {
        for (uint32_t cc = 0; cc < 16u; cc++) {
            if ((ref_cp16_cond((uint8_t)(fl << 4), (uint8_t)cc) != 0) !=
                (un_asm_cp16_cond((uint8_t)(fl << 4), (uint8_t)cc) != 0)) {
                puts_s("FAIL: cp16_cond\n"); return 124;
            }
        }
    }
    uint32_t c_cs = 0, a_cs = 0;
    for (uint32_t op = 0x40u; op < 0x80u; op++) {
        for (uint32_t iv = 0; iv < 10u; iv++) {
            coproc_cp1610_t cr, ca;
            memset(&cr, 0, sizeof(cr));
            cr.r[op & 3u] = w16[iv];
            cr.flags = (uint8_t)((rng32() & 0xF0u));
            ca = cr;
            t0 = rd_ccount(); uint32_t cy1 = ref_cp16_shift(&cr, op);
            t1 = rd_ccount(); uint32_t cy2 = un_asm_cp16_shift(&ca, op);
            t2 = rd_ccount();
            if (cy1 != cy2 || cr.r[op & 3u] != ca.r[op & 3u] || cr.flags != ca.flags) {
                puts_s("FAIL: cp16_shift op="); put_u32(op); puts_s("\n"); return 125;
            }
            c_cs += (t1 - t0); a_cs += (t2 - t1);
        }
    }
    print_bench("cp16_sh  (640x)  ", c_cs, a_cs);

    /* 10. 6809 m09_tfr_get & m09_tfr_set (exhaustive all 16 codes) */
    for (uint8_t code = 0; code < 16u; code++) {
        coproc_6809_t cr, ca;
        memset(&cr, 0, sizeof(cr));
        cr.a = 0x12u; cr.b = 0x34u; cr.dp = 0x56u; cr.cc = 0x78u;
        cr.x = 0x1122u; cr.y = 0x3344u; cr.u = 0x5566u; cr.s = 0x7788u; cr.pc = 0x99AAu;
        ca = cr;
        if (ref_m09_tfr_get(&cr, code) != un_asm_m09_tfr_get(&ca, code)) {
            puts_s("FAIL: m09_tfr_get code="); put_u32(code); puts_s("\n"); return 126;
        }
        uint16_t val = (uint16_t)(0xBEEFu ^ (code * 0x1111u));
        ref_m09_tfr_set(&cr, code, val);
        un_asm_m09_tfr_set(&ca, code, val);
        if (memcmp(&cr, &ca, sizeof(cr)) != 0) {
            puts_s("FAIL: m09_tfr_set code="); put_u32(code); puts_s("\n"); return 127;
        }
    }
    return 0;
}

static int test_phase7(void) {
    uint32_t t0, t1, t2;
    /* 1. BTC4 4x4 block encoder (interior + right/bottom clipped edges) */
    static uint8_t btc_fb[35 * 27];
    for (uint32_t i = 0; i < sizeof(btc_fb); i++) btc_fb[i] = (uint8_t)rng32();
    uint32_t c_btc = 0, a_btc = 0;
    for (uint32_t by = 0; by < 27u; by += 4u) {
        for (uint32_t bx = 0; bx < 35u; bx += 4u) {
            uint8_t or_[4], oa[4];
            uint32_t wh = 35u | (27u << 16), bxy = bx | (by << 16);
            t0 = rd_ccount(); ref_btc4_encode_block(btc_fb, wh, bxy, or_);
            t1 = rd_ccount(); un_asm_btc4_encode_block(btc_fb, wh, bxy, oa);
            t2 = rd_ccount();
            if (memcmp(or_, oa, 4u) != 0) { puts_s("FAIL: btc4_encode_block\n"); return 130; }
            c_btc += (t1 - t0); a_btc += (t2 - t1);
        }
    }
    print_bench("btc4_enc  (63bl) ", c_btc, a_btc);

    /* 2. HAM4 rgb_err + pack_scanline_124 (1bpp/2bpp/4bpp incl. odd widths) + xor_row */
    uint32_t c_re = 0, a_re = 0;
    for (uint32_t i = 0; i < 256u; i++) {
        uint8_t c1 = (uint8_t)rng32(), c2 = (uint8_t)rng32();
        t0 = rd_ccount(); uint16_t e1 = ref_rgb_err(c1, c2);
        t1 = rd_ccount(); uint16_t e2 = un_asm_rgb_err(c1, c2);
        t2 = rd_ccount();
        if (e1 != e2) { puts_s("FAIL: rgb_err\n"); return 131; }
        c_re += (t1 - t0); a_re += (t2 - t1);
    }
    print_bench("rgb_err  (256x)  ", c_re, a_re);

    static uint8_t psrc[167], pd_r[167], pd_a[167], pprev[167];
    for (uint32_t i = 0; i < sizeof(psrc); i++) { psrc[i] = (uint8_t)rng32(); pprev[i] = psrc[i]; }
    static const uint32_t widths[] = { 0u, 1u, 3u, 7u, 8u, 9u, 15u, 160u, 167u };
    uint32_t c_pk = 0, a_pk = 0;
    for (uint32_t fmt = 1u; fmt <= 3u; fmt++) {
        for (uint32_t wi = 0; wi < 9u; wi++) {
            uint32_t w = widths[wi];
            memset(pd_r, 0xEE, sizeof(pd_r)); memset(pd_a, 0xEE, sizeof(pd_a));
            t0 = rd_ccount(); uint16_t s1 = ref_pack_scanline_124(psrc, pd_r, w, fmt);
            t1 = rd_ccount(); uint16_t s2 = un_asm_pack_scanline_124(psrc, pd_a, w, fmt);
            t2 = rd_ccount();
            if (s1 != s2 || memcmp(pd_r, pd_a, sizeof(pd_r)) != 0) {
                puts_s("FAIL: pack_scanline_124 fmt="); put_u32(fmt); puts_s("\n"); return 132;
            }
            c_pk += (t1 - t0); a_pk += (t2 - t1);
        }
    }
    print_bench("pack_124 (27row) ", c_pk, a_pk);

    /* xor_row identical + changed */
    for (uint32_t chg = 0; chg < 2u; chg++) {
        if (chg) pprev[99] ^= 0x5Au;
        uint32_t d1 = ref_xor_row(psrc, pprev, pd_r, 167u);
        uint32_t d2 = un_asm_xor_row(psrc, pprev, pd_a, 167u);
        if ((d1 != 0u) != (d2 != 0u) || memcmp(pd_r, pd_a, 167u) != 0) {
            puts_s("FAIL: xor_row\n"); return 133;
        }
    }

    /* 3. bmscale_sample_px (all 4 fmts x lsb 0/1 x sx 0..31 incl. OOB planar) */
    uint8_t srow[16];
    for (uint32_t i = 0; i < 16u; i++) srow[i] = (uint8_t)rng32();
    uint32_t c_bm = 0, a_bm = 0;
    for (uint32_t fmt = 0; fmt < 4u; fmt++) {
        for (uint32_t lsb = 0; lsb < 2u; lsb++) {
            for (uint32_t sx = 0; sx < 24u; sx++) {
                uint32_t fl = fmt | (lsb << 8);
                t0 = rd_ccount(); uint8_t r1 = ref_bmscale_sample_px(srow, fl, 2u, sx);
                t1 = rd_ccount(); uint8_t r2 = un_asm_bmscale_sample_px(srow, fl, 2u, sx);
                t2 = rd_ccount();
                if (r1 != r2) { puts_s("FAIL: bmscale_sample_px\n"); return 134; }
                c_bm += (t1 - t0); a_bm += (t2 - t1);
            }
        }
    }
    print_bench("bmscale  (192px) ", c_bm, a_bm);

    /* 4. vm_cond_true (EXHAUSTIVE: all 16 flag combos x all 17 conds) */
    for (uint32_t fl = 0; fl < 16u; fl++) {
        for (uint32_t cd = 0; cd < 17u; cd++) {
            if ((ref_vm_cond_true(fl, cd) != 0) != (un_asm_vm_cond_true(fl, cd) != 0)) {
                puts_s("FAIL: vm_cond_true\n"); return 135;
            }
        }
    }

    /* 5. apu_env_tick (all 7 env modes + ADSR stages 0..4 + sweep + len_cnt) */
    static uint8_t vr[256], va[256];
    uint32_t vsz = ref_apu_voice_sizeof();
    uint32_t c_ev = 0, a_ev = 0;
    for (uint32_t em = 0; em <= 7u; em++) {
        for (uint32_t k = 0; k < 24u; k++) {
            memset(vr, 0, vsz);
            vr[0] = 1u;                                  /* active */
            vr[7] = (uint8_t)(k & 1u);                   /* gate */
            vr[8] = (uint8_t)em;                         /* env_mode */
            vr[9] = (uint8_t)(k % 5u);                   /* env_stage */
            vr[10] = (uint8_t)((k * 37u) & 0xFFu);       /* env_a */
            vr[11] = (uint8_t)((k * 53u) & 0xFFu);       /* env_d */
            vr[12] = (uint8_t)((k * 71u) & 0xFFu);       /* env_s */
            vr[13] = (uint8_t)((k * 97u) & 0xFFu);       /* env_r */
            vr[14] = (uint8_t)((k * 19u) & 0xFFu);       /* gain_rate */
            uint16_t lvl = (uint16_t)((rng32() & 0xFFFFu) % 65281u);
            uint16_t lcnt = (k == 0u) ? 1u : (k == 1u) ? 2u : 0u;
            memcpy(vr + 16, &lvl, 2u);
            memcpy(vr + 18, &lcnt, 2u);
            vr[20] = (uint8_t)(k & 3u);                  /* sweep_flags */
            vr[21] = (uint8_t)(k & 7u);                  /* sweep_period */
            vr[22] = (uint8_t)((k % 4u) + 1u);           /* sweep_shift */
            vr[23] = (uint8_t)(k & 1u);                  /* sweep_cnt */
            uint32_t pinc = (k == 5u) ? 0xFFFFFF00u : (k == 6u) ? 5u : rng32();
            memcpy(vr + 36, &pinc, 4u);
            memcpy(va, vr, vsz);
            t0 = rd_ccount(); ref_apu_env_tick(vr);
            t1 = rd_ccount(); un_asm_apu_env_tick(va);
            t2 = rd_ccount();
            if (memcmp(vr, va, vsz) != 0) {
                puts_s("FAIL: apu_env_tick em="); put_u32(em); puts_s(" k="); put_u32(k); puts_s("\n"); return 136;
            }
            c_ev += (t1 - t0); a_ev += (t2 - t1);
        }
    }
    print_bench("apu_env  (192x)  ", c_ev, a_ev);

    /* 6. Voice DSP: uv_plc_lag, uv_gain_peak, uv_apply_fx */
    static int16_t vp_pcm[512], mix_r[160], mix_a[160];
    for (uint32_t i = 0; i < 512u; i++) vp_pcm[i] = (int16_t)(rng32() & 0xFFFFu);
    uint32_t c_pl = 0, a_pl = 0;
    for (uint32_t t = 0; t < 8u; t++) {
        uint32_t rd = (t * 73u) & 511u;
        t0 = rd_ccount(); uint16_t l1 = ref_uv_plc_lag(vp_pcm, rd, 511u);
        t1 = rd_ccount(); uint16_t l2 = un_asm_uv_plc_lag(vp_pcm, rd, 511u);
        t2 = rd_ccount();
        if (l1 != l2) { puts_s("FAIL: uv_plc_lag\n"); return 137; }
        c_pl += (t1 - t0); a_pl += (t2 - t1);
    }
    print_bench("uv_plc   (8x27)  ", c_pl, a_pl);

    uint32_t c_gp = 0, a_gp = 0;
    static const uint32_t gains[] = { 0u, 64u, 128u, 200u, 255u };
    for (uint32_t gi = 0; gi < 5u; gi++) {
        for (uint32_t i = 0; i < 160u; i++) mix_r[i] = mix_a[i] = (int16_t)rng32();
        t0 = rd_ccount(); uint32_t pk1 = ref_uv_gain_peak(mix_r, 160u, gains[gi]);
        t1 = rd_ccount(); uint32_t pk2 = un_asm_uv_gain_peak(mix_a, 160u, gains[gi]);
        t2 = rd_ccount();
        if (pk1 != pk2 || memcmp(mix_r, mix_a, sizeof(mix_r)) != 0) {
            puts_s("FAIL: uv_gain_peak\n"); return 138;
        }
        c_gp += (t1 - t0); a_gp += (t2 - t1);
    }
    print_bench("uv_gain  (800sm) ", c_gp, a_gp);

    const int16_t *sinq = ref_uv_sin_q_ptr();
    uint32_t c_fx = 0, a_fx = 0;
    static const uint32_t divs[] = { 1u, 2u, 4u };
    for (uint32_t fm = 0; fm < 4u; fm++) {
        for (uint32_t di = 0; di < 3u; di++) {
            int16_t fxr[3] = {0, 0, 0}, fxa[3] = {0, 0, 0};
            uint32_t phr = 0x12345678u, pha = 0x12345678u;
            uint32_t md = fm | (divs[di] << 8);
            for (uint32_t k = 0; k < 32u; k++) {
                int16_t s = (int16_t)rng32();
                t0 = rd_ccount(); int16_t y1 = ref_uv_apply_fx(fxr, &phr, s, md);
                t1 = rd_ccount(); int16_t y2 = un_asm_uv_apply_fx(fxa, &pha, s, md, sinq);
                t2 = rd_ccount();
                if (y1 != y2 || phr != pha || memcmp(fxr, fxa, sizeof(fxr)) != 0) {
                    puts_s("FAIL: uv_apply_fx fm="); put_u32(fm); puts_s("\n"); return 139;
                }
                c_fx += (t1 - t0); a_fx += (t2 - t1);
            }
        }
    }
    print_bench("uv_fx    (384sm) ", c_fx, a_fx);

    /* 7. Z80 add16 (all 4 modes + SM83) & set_szp; HuC6280 cyc; 6809 DAA */
    static const uint16_t zw[] = { 0x0000, 0x0001, 0x0FFF, 0x1000, 0x7FFF, 0x8000, 0xFFFE, 0xFFFF };
    uint32_t c_z16 = 0, a_z16 = 0;
    for (uint32_t mode = 0; mode < 4u; mode++) {
        for (uint32_t sm = 0; sm < (mode == 0u ? 2u : 1u); sm++) {
            for (uint32_t ia = 0; ia < 8u; ia++) {
                for (uint32_t ib = 0; ib < 8u; ib++) {
                    coproc_z80_t cr, ca;
                    memset(&cr, 0, sizeof(cr)); cr.sm83_mode = (uint8_t)sm; cr.f = (uint8_t)rng32(); ca = cr;
                    t0 = rd_ccount(); uint16_t r1 = ref_z80_add16(&cr, zw[ia], zw[ib], mode);
                    t1 = rd_ccount(); uint16_t r2 = un_asm_z80_add16(&ca, zw[ia], zw[ib], mode);
                    t2 = rd_ccount();
                    if (r1 != r2 || cr.f != ca.f) {
                        puts_s("FAIL: z80_add16 mode="); put_u32(mode); puts_s("\n"); return 140;
                    }
                    c_z16 += (t1 - t0); a_z16 += (t2 - t1);
                }
            }
        }
    }
    print_bench("z80_add16(320x)  ", c_z16, a_z16);

    for (uint32_t v = 0; v < 256u; v++) {
        coproc_z80_t cr, ca;
        memset(&cr, 0, sizeof(cr)); cr.f = (uint8_t)(v & 1u); ca = cr;
        ref_z80_set_szp(&cr, (uint8_t)v); un_asm_z80_set_szp(&ca, (uint8_t)v);
        if (cr.f != ca.f) { puts_s("FAIL: z80_set_szp\n"); return 141; }
    }
    for (uint32_t op = 0; op < 256u; op++) {
        for (uint32_t cyc = 2u; cyc <= 7u; cyc++) {
            if (ref_p65_huc_cyc((uint8_t)op, cyc) != un_asm_p65_huc_cyc((uint8_t)op, cyc)) {
                puts_s("FAIL: p65_huc_cyc\n"); return 142;
            }
        }
    }
    for (uint32_t a = 0; a < 256u; a += 3u) {
        for (uint32_t hc = 0; hc < 4u; hc++) {
            coproc_6809_t cr, ca;
            memset(&cr, 0, sizeof(cr));
            cr.a = (uint8_t)a;
            cr.cc = (uint8_t)(((hc & 1u) ? 0x01u : 0u) | ((hc & 2u) ? 0x20u : 0u) | 0x52u);
            ca = cr;
            ref_m09_daa(&cr); un_asm_m09_daa(&ca);
            if (cr.a != ca.a || cr.cc != ca.cc) { puts_s("FAIL: m09_daa\n"); return 143; }
        }
    }
    return 0;
}

static int test_phase8(void) {
    uint32_t t0, t1, t2;

    /* 1. APU pulse_block (fast + BLEP incl. Nyquist, duty=0, edge wrap) */
    uint32_t pe[16], inc[16];
    int16_t sr[16], sa[16];
    uint32_t c_pb = 0, a_pb = 0;
    static const uint32_t pduties[] = { 0u, 1u, 64u, 128u, 192u, 255u };
    for (uint32_t blep = 0; blep < 2u; blep++) {
        for (uint32_t di = 0; di < 6u; di++) {
            uint32_t p = (di == 1u) ? 0u : rng32();
            uint32_t pi = (di == 5u) ? 0x90000000u : (0x08000000u + (rng32() & 0x1FFFFFFFu));
            for (uint32_t k = 0; k < 16u; k++) { pe[k] = p; inc[k] = pi; p += pi; }
            if (di == 2u) pe[3] = pduties[di] << 24; /* exact fall == 0 */
            uint32_t db = pduties[di] | (blep << 8);
            t0 = rd_ccount(); ref_apu_pulse_block(pe, inc, sr, 16u, db);
            t1 = rd_ccount();
            if (blep) un_asm_apu_pulse_blep(pe, inc, sa, 16u, pduties[di]);
            else      un_asm_apu_pulse_fast(pe, sa, 16u, pduties[di]);
            t2 = rd_ccount();
            if (memcmp(sr, sa, sizeof(sr)) != 0) {
                puts_s("FAIL: apu_pulse_block blep="); put_u32(blep); puts_s(" di="); put_u32(di); puts_s("\n"); return 150;
            }
            c_pb += (t1 - t0); a_pb += (t2 - t1);
        }
    }
    print_bench("apu_pulse(192s)  ", c_pb, a_pb);

    /* 2. APU trisaw_block (duty 0/1/128/255 x fast & BLEP sawtooth) */
    uint32_t c_ts = 0, a_ts = 0;
    for (uint32_t blep = 0; blep < 2u; blep++) {
        for (uint32_t di = 0; di < 6u; di++) {
            uint32_t d = pduties[di] ? pduties[di] : 128u, d2 = 256u - d;
            uint32_t inv[2] = { ((65535u << 16) + d - 1u) / d, ((65535u << 16) + d2 - 1u) / d2 };
            uint32_t p = rng32(), pi = (di == 4u) ? 0x88000000u : (0x04000000u + (rng32() & 0x0FFFFFFFu));
            for (uint32_t k = 0; k < 16u; k++) { pe[k] = p; inc[k] = pi; p += pi; }
            uint32_t db = pduties[di] | (blep << 8);
            t0 = rd_ccount(); ref_apu_trisaw_block(pe, inc, sr, 16u, db, inv);
            t1 = rd_ccount();
            if (blep && d == 255u) un_asm_apu_trisaw_blep(pe, inc, sa, 16u);
            else                   un_asm_apu_trisaw_fast(pe, sa, 16u, d, inv);
            t2 = rd_ccount();
            if (memcmp(sr, sa, sizeof(sr)) != 0) {
                puts_s("FAIL: apu_trisaw_block\n"); return 151;
            }
            c_ts += (t1 - t0); a_ts += (t2 - t1);
        }
    }
    print_bench("apu_tri  (192s)  ", c_ts, a_ts);

    /* 3. APU sine_block (all 8 waveforms x 16 samples) */
    uint32_t c_sb = 0, a_sb = 0;
    for (uint32_t ws = 0; ws < 8u; ws++) {
        for (uint32_t k = 0; k < 16u; k++) pe[k] = rng32();
        t0 = rd_ccount(); ref_apu_sine_block(pe, sr, 16u, ws);
        t1 = rd_ccount(); un_asm_apu_sine_block(pe, sa, 16u, ws);
        t2 = rd_ccount();
        if (memcmp(sr, sa, sizeof(sr)) != 0) { puts_s("FAIL: apu_sine_block\n"); return 152; }
        c_sb += (t1 - t0); a_sb += (t2 - t1);
    }
    print_bench("apu_sineb(128s)  ", c_sb, a_sb);

    /* 4. APU sid_combo (all 16 waveform bitmasks x width 15 & 23 + sync) */
    static uint8_t svr[256], sva[256];
    uint32_t vsz = ref_apu_voice_sizeof();
    uint32_t c_sc = 0, a_sc = 0;
    for (uint32_t wm = 0; wm < 16u; wm++) {
        for (uint32_t w23 = 0; w23 < 2u; w23++) {
            memset(svr, 0, vsz);
            svr[2] = (uint8_t)(wm | ((wm & 3u) ? (wm << 4) : 0u)); /* duty_shape */
            uint32_t ph0 = rng32(), lfsr = 0x7FFFF8u, tap = w23 ? 0x420000u : 0x6000u;
            memcpy(svr + 32, &ph0, 4u);
            memcpy(svr + 44, &lfsr, 4u);
            memcpy(svr + 48, &tap, 4u);
            svr[52] = w23 ? 23u : 15u;
            memcpy(sva, svr, vsz);
            uint32_t p = ph0;
            for (uint32_t k = 0; k < 16u; k++) { pe[k] = p; inc[k] = 0x35000000u; p += inc[k]; }
            uint32_t sn = (16u << 16) | ((wm & 1u) ? 0x0104u : 0u);
            t0 = rd_ccount(); ref_apu_sid_combo(svr, pe, inc, sr, sn);
            t1 = rd_ccount(); un_asm_apu_sid_combo(sva, pe, inc, sa, sn);
            t2 = rd_ccount();
            if (memcmp(sr, sa, sizeof(sr)) != 0 || memcmp(svr, sva, vsz) != 0) {
                puts_s("FAIL: apu_sid_combo wm="); put_u32(wm); puts_s("\n"); return 153;
            }
            c_sc += (t1 - t0); a_sc += (t2 - t1);
        }
    }
    print_bench("apu_sidc (512s)  ", c_sc, a_sc);

    /* 5. APU phase_gen (fast + PM + sync) & wraps_block */
    uint32_t per[16], pea[16]; int16_t mv[16];
    uint32_t c_pg = 0, a_pg = 0, c_wb = 0, a_wb = 0;
    for (uint32_t k = 0; k < 16u; k++) { mv[k] = (int16_t)rng32(); inc[k] = 0x22000000u + (rng32() & 0x0FFFFFFFu); }
    for (uint32_t mode = 0; mode < 4u; mode++) {
        uint32_t dep = (mode & 1u) ? 0x00023400u : 0u;
        uint32_t sync = (mode & 2u) ? 0x0412u : 0u;
        uint32_t p0 = rng32();
        t0 = rd_ccount(); uint32_t pr = ref_apu_phase_gen(per, inc, mv, p0, dep, sync | (16u << 16));
        t1 = rd_ccount(); uint32_t pa = un_asm_apu_phase_gen(pea, inc, mv, p0, dep, sync | (16u << 16));
        t2 = rd_ccount();
        if (pr != pa || memcmp(per, pea, sizeof(per)) != 0) { puts_s("FAIL: apu_phase_gen\n"); return 154; }
        c_pg += (t1 - t0); a_pg += (t2 - t1);

        uint32_t whr[2], wha[2];
        t0 = rd_ccount(); ref_apu_wraps_block(p0, inc[0], inc, sync | (16u << 16), whr);
        t1 = rd_ccount(); un_asm_apu_wraps_block(p0, inc[0], inc, sync | (16u << 16), wha);
        t2 = rd_ccount();
        if (whr[0] != wha[0] || whr[1] != wha[1]) { puts_s("FAIL: apu_wraps_block\n"); return 155; }
        c_wb += (t1 - t0); a_wb += (t2 - t1);
    }
    print_bench("apu_pgen  (64s)  ", c_pg, a_pg);
    print_bench("apu_wraps (64s)  ", c_wb, a_wb);

    /* 6. VM flags: set_zn, set_add, set_sub */
    static const uint32_t ve[] = { 0u, 1u, 0x7FFFFFFFu, 0x80000000u, 0xFFFFFFFFu };
    for (uint32_t i = 0; i < 5u; i++) {
        coproc_vm_state_t vr, va;
        memset(&vr, 0, sizeof(vr)); va = vr;
        ref_vm_set_zn(&vr, (int32_t)ve[i]); un_asm_vm_set_zn(&va, (int32_t)ve[i]);
        if (vr.alu_flags != va.alu_flags) { puts_s("FAIL: vm_set_zn\n"); return 156; }
        for (uint32_t j = 0; j < 5u; j++) {
            uint32_t ua = ve[i], ub = ve[j];
            ref_vm_set_add(&vr, ua, ub, ua + ub); un_asm_vm_set_add(&va, ua, ub, ua + ub);
            if (vr.alu_flags != va.alu_flags) { puts_s("FAIL: vm_set_add\n"); return 157; }
            ref_vm_set_sub(&vr, ua, ub, ua - ub); un_asm_vm_set_sub(&va, ua, ub, ua - ub);
            if (vr.alu_flags != va.alu_flags) { puts_s("FAIL: vm_set_sub\n"); return 158; }
        }
    }

    /* 7. Voice peer mix (unity + scaled + ring wrap + underrun decay + saturation) */
    static int16_t psr[3 + 512], psa[3 + 512], umr[160], uma[160];
    for (uint32_t i = 0; i < 512u; i++) psr[3 + i] = (int16_t)rng32();
    static const uint32_t pgs[] = { 128u, 64u, 220u };
    uint32_t c_mp = 0, a_mp = 0;
    for (uint32_t pi = 0; pi < 3u; pi++) {
        for (uint32_t und = 0; und < 2u; und++) {
            psr[0] = (int16_t)rng32(); /* last_sample */
            psr[2] = 480;              /* rd (wraps across 512!) */
            psr[1] = und ? (int16_t)((480u + 40u) & 511u) : (int16_t)((480u + 200u) & 511u); /* wr */
            memcpy(psa, psr, sizeof(psr));
            for (uint32_t k = 0; k < 160u; k++) umr[k] = uma[k] = (int16_t)rng32();
            uint32_t pm = pgs[pi] | (511u << 8);
            t0 = rd_ccount(); uint32_t u1 = ref_uv_mix_peer(psr, umr, 160u, pm);
            t1 = rd_ccount(); uint32_t u2 = un_asm_uv_mix_peer(psa, uma, 160u, pm);
            t2 = rd_ccount();
            if (u1 != u2 || psr[0] != psa[0] || psr[2] != psa[2] || memcmp(umr, uma, sizeof(umr)) != 0) {
                puts_s("FAIL: uv_mix_peer\n"); return 159;
            }
            c_mp += (t1 - t0); a_mp += (t2 - t1);
        }
    }
    print_bench("uv_mixpr (960s)  ", c_mp, a_mp);

    /* 8. Retro CPUs: p65_set_zn, p65_rmw, z80_rot_a, z80_add_sp, m09_nzv0 */
    uint32_t c_pr = 0, a_pr = 0;
    for (uint32_t v = 0; v < 256u; v += 5u) {
        coproc_6502_t cr, ca;
        memset(&cr, 0, sizeof(cr)); cr.p = (uint8_t)rng32(); ca = cr;
        ref_p65_set_zn(&cr, (uint8_t)v); un_asm_p65_set_zn(&ca, (uint8_t)v);
        if (cr.p != ca.p) { puts_s("FAIL: p65_set_zn\n"); return 160; }
        for (uint8_t op = 0; op < 6u; op++) {
            for (uint8_t ci = 0; ci < 2u; ci++) {
                cr.p = (uint8_t)((rng32() & 0xFEu) | ci); ca = cr;
                t0 = rd_ccount(); uint8_t r1 = ref_p65_rmw(&cr, op, (uint8_t)v);
                t1 = rd_ccount(); uint8_t r2 = un_asm_p65_rmw(&ca, op, (uint8_t)v);
                t2 = rd_ccount();
                if (r1 != r2 || cr.p != ca.p) { puts_s("FAIL: p65_rmw\n"); return 161; }
                c_pr += (t1 - t0); a_pr += (t2 - t1);
            }
        }
    }
    print_bench("p65_rmw  (624x)  ", c_pr, a_pr);

    for (uint8_t sm = 0; sm < 2u; sm++) {
        for (uint8_t idx = 0; idx < 4u; idx++) {
            for (uint32_t k = 0; k < 32u; k++) {
                coproc_z80_t cr, ca;
                memset(&cr, 0, sizeof(cr)); cr.sm83_mode = sm;
                cr.a = (uint8_t)rng32(); cr.f = (uint8_t)rng32(); ca = cr;
                ref_z80_rot_a(&cr, idx); un_asm_z80_rot_a(&ca, idx);
                if (cr.a != ca.a || cr.f != ca.f) { puts_s("FAIL: z80_rot_a\n"); return 162; }
            }
        }
    }
    for (uint32_t k = 0; k < 128u; k++) {
        coproc_z80_t cr, ca;
        memset(&cr, 0, sizeof(cr)); cr.sm83_mode = 1u;
        cr.sp = (uint16_t)rng32(); cr.f = (uint8_t)rng32(); ca = cr;
        int8_t d = (int8_t)rng32();
        if (ref_z80_add_sp(&cr, d) != un_asm_z80_add_sp(&ca, d) || cr.f != ca.f) {
            puts_s("FAIL: z80_add_sp\n"); return 163;
        }
    }
    return 0;
}

static int test_phase9(void) {
    uint32_t t0, t1, t2;
    /* 1. VDP LUT remap */
    uint8_t lsrc[256], lut[256], lr[256], la[256];
    fill_rand(lsrc, 256u);
    for (uint32_t i = 0; i < 256u; i++) lut[i] = (uint8_t)((i * 256u) / 240u);
    t0 = rd_ccount(); ref_lut_remap(lsrc, lut, lr, 240u);
    t1 = rd_ccount(); un_asm_lut_remap(lsrc, lut, la, 240u);
    t2 = rd_ccount();
    if (memcmp(lr, la, 240u) != 0) { puts_s("FAIL: lut_remap\n"); return 170; }
    print_bench("lut_remap(240px) ", t1 - t0, t2 - t1);

    /* 2. Voice PCM8 U8/S8 pack */
    int16_t pmix[288]; uint8_t pr[288], pa[288];
    for (uint32_t i = 0; i < 288u; i++) pmix[i] = (int16_t)rng32();
    uint32_t c_p8 = 0, a_p8 = 0;
    for (uint32_t xm = 0u; xm <= 0x80u; xm += 0x80u) {
        t0 = rd_ccount(); ref_uv_pack_pcm8(pmix, pr, 288u, xm);
        t1 = rd_ccount(); un_asm_uv_pack_pcm8(pmix, pa, 288u, xm);
        t2 = rd_ccount();
        if (memcmp(pr, pa, 288u) != 0) { puts_s("FAIL: uv_pack_pcm8\n"); return 171; }
        c_p8 += (t1 - t0); a_p8 += (t2 - t1);
    }
    print_bench("uv_pcm8  (576s)  ", c_p8, a_p8);

    /* 3. Z80/SM83 rd_reg, wr_reg, bit, ed_rot, cpi_flags */
    static const uint8_t ridxs[7] = { 0, 1, 2, 3, 4, 5, 7 };
    uint32_t c_zr = 0, a_zr = 0, c_zb = 0, a_zb = 0;
    for (uint32_t k = 0; k < 64u; k++) {
        coproc_z80_t cr, ca;
        memset(&cr, 0, sizeof(cr));
        cr.a = (uint8_t)rng32(); cr.f = (uint8_t)rng32();
        cr.b = (uint8_t)rng32(); cr.c = (uint8_t)rng32();
        cr.d = (uint8_t)rng32(); cr.e = (uint8_t)rng32();
        cr.h = (uint8_t)rng32(); cr.l = (uint8_t)rng32();
        ca = cr;
        for (uint32_t ri = 0; ri < 7u; ri++) {
            uint8_t idx = ridxs[ri];
            t0 = rd_ccount(); uint8_t v1 = ref_z80_rd_reg(&cr, idx);
            t1 = rd_ccount(); uint8_t v2 = un_asm_z80_rd_reg(&ca, idx);
            t2 = rd_ccount();
            if (v1 != v2) { puts_s("FAIL: z80_rd_reg\n"); return 172; }
            c_zr += (t1 - t0); a_zr += (t2 - t1);
            uint8_t nv = (uint8_t)rng32();
            ref_z80_wr_reg(&cr, idx, nv); un_asm_z80_wr_reg(&ca, idx, nv);
            if (memcmp(&cr, &ca, sizeof(cr)) != 0) { puts_s("FAIL: z80_wr_reg\n"); return 173; }
        }
    }
    print_bench("z80_rdreg(448x)  ", c_zr, a_zr);

    for (uint8_t sm = 0; sm < 2u; sm++) {
        for (uint8_t y = 0; y < 8u; y++) {
            for (uint32_t k = 0; k < 16u; k++) {
                coproc_z80_t cr, ca;
                memset(&cr, 0, sizeof(cr)); cr.sm83_mode = sm;
                cr.f = (uint8_t)rng32(); ca = cr;
                uint8_t v = (k == 0u) ? 0u : (k == 1u) ? 0xFFu : (uint8_t)rng32();
                t0 = rd_ccount(); ref_z80_bit(&cr, y, v);
                t1 = rd_ccount(); un_asm_z80_bit(&ca, y, v);
                t2 = rd_ccount();
                if (cr.f != ca.f) { puts_s("FAIL: z80_bit\n"); return 174; }
                c_zb += (t1 - t0); a_zb += (t2 - t1);
            }
        }
    }
    print_bench("z80_bit  (256x)  ", c_zb, a_zb);

    for (uint32_t is_rld = 0; is_rld < 2u; is_rld++) {
        for (uint32_t k = 0; k < 64u; k++) {
            coproc_z80_t cr, ca;
            memset(&cr, 0, sizeof(cr));
            cr.a = (k == 0u) ? 0u : (uint8_t)rng32(); cr.f = (uint8_t)rng32(); ca = cr;
            uint8_t m = (k == 0u) ? 0u : (uint8_t)rng32();
            if (ref_z80_ed_rot(&cr, m, is_rld) != un_asm_z80_ed_rot(&ca, m, is_rld) ||
                cr.a != ca.a || cr.f != ca.f) {
                puts_s("FAIL: z80_ed_rot\n"); return 175;
            }
            uint16_t bc = (k & 1u) ? 0u : (uint16_t)(1u + (rng32() & 0xFFFFu));
            if (ref_z80_cpi_flags(&cr, m, bc) != un_asm_z80_cpi_flags(&ca, m, bc) ||
                cr.f != ca.f) {
                puts_s("FAIL: z80_cpi_flags\n"); return 176;
            }
        }
    }
    return 0;
}

static int test_phase10(void) {
    static uint8_t src[4096], out_r[4200], out_a[4200], dec[4096];
    /* Case 1: Dithered 2D pattern (80B x 32 lines = 2560B) */
    for (uint32_t y = 0; y < 32u; y++) {
        for (uint32_t x = 0; x < 80u; x++) {
            uint8_t b = (uint8_t)(((x ^ y) & 1u) + ((y & 1u) << 1));
            src[y * 80u + x] = (uint8_t)((((x / 10u) + (y / 8u)) << 3) | b);
        }
    }
    uint16_t lr = 0, la = 0;
    uint32_t t0 = rd_ccount();
    uint16_t nr = ref_lz4_8_encode_lines(src, 80u | (32u << 16), out_r, 4096u, &lr);
    uint32_t t1 = rd_ccount();
    uint16_t na = un_asm_lz4_8_encode_lines(src, 80u | (32u << 16), out_a, 4096u, &la);
    uint32_t t2 = rd_ccount();
    if (nr != na || lr != la || lr != 32u || memcmp(out_r, out_a, nr) != 0) {
        puts_s("FAIL: lz4_8_encode dither\n"); return 177;
    }
    int dn = ref_lz4_8_decode_block(out_a, na, dec, sizeof(dec));
    if (dn != 2560 || memcmp(dec, src, 2560u) != 0) {
        puts_s("FAIL: lz4_8_decode dither\n"); return 178;
    }
    print_bench("lz4_8_enc(2.5KB) ", t1 - t0, t2 - t1);

    /* Case 2: Tiny cap truncation + incompressible random + long literal (>270) + long RLE (>300) */
    for (uint32_t i = 0; i < 640u; i++) src[i] = (uint8_t)rng32();
    static const uint16_t caps[] = { 0u, 10u, 79u, 81u, 165u, 330u, 650u };
    for (uint32_t ci = 0; ci < 7u; ci++) {
        nr = ref_lz4_8_encode_lines(src, 80u | (8u << 16), out_r, caps[ci], &lr);
        na = un_asm_lz4_8_encode_lines(src, 80u | (8u << 16), out_a, caps[ci], &la);
        if (nr != na || lr != la || nr > caps[ci] || (nr && memcmp(out_r, out_a, nr) != 0)) {
            puts_s("FAIL: lz4_8_encode cap\n"); return 179;
        }
        if (lr > 0u) {
            dn = ref_lz4_8_decode_block(out_a, na, dec, sizeof(dec));
            if (dn != (int)(lr * 80u) || memcmp(dec, src, (size_t)dn) != 0) {
                puts_s("FAIL: lz4_8_decode cap\n"); return 180;
            }
        }
    }

    /* Case 3: Long match (>300B), dist==1, dist==255, dist==256, tiny stride (3B), 0 stride/lines */
    memset(src, 0x5A, 600u);
    nr = ref_lz4_8_encode_lines(src, 300u | (2u << 16), out_r, 64u, &lr);
    na = un_asm_lz4_8_encode_lines(src, 300u | (2u << 16), out_a, 64u, &la);
    if (nr != na || lr != la || lr != 2u || memcmp(out_r, out_a, nr) != 0 ||
        ref_lz4_8_decode_block(out_a, na, dec, sizeof(dec)) != 600 || memcmp(dec, src, 600u) != 0) {
        puts_s("FAIL: lz4_8_encode long_rle\n"); return 181;
    }
    /* dist == 256 vs dist == 257 boundary */
    for (uint32_t i = 0; i < 600u; i++) src[i] = (uint8_t)(i * 37u + 13u);
    memcpy(src + 256u, src, 16u); /* dist=256 -> MATCH */
    memcpy(src + 273u, src + 16u, 16u); /* dist=257 -> NO MATCH */
    nr = ref_lz4_8_encode_lines(src, 100u | (6u << 16), out_r, 700u, &lr);
    na = un_asm_lz4_8_encode_lines(src, 100u | (6u << 16), out_a, 700u, &la);
    if (nr != na || lr != la || memcmp(out_r, out_a, nr) != 0 ||
        ref_lz4_8_decode_block(out_a, na, dec, sizeof(dec)) != 600 || memcmp(dec, src, 600u) != 0) {
        puts_s("FAIL: lz4_8_encode dist255\n"); return 182;
    }
    /* stride=3, 5 lines, plus stride=0 and lines=0 */
    nr = ref_lz4_8_encode_lines(src, 3u | (5u << 16), out_r, 64u, &lr);
    na = un_asm_lz4_8_encode_lines(src, 3u | (5u << 16), out_a, 64u, &la);
    if (nr != na || lr != la || lr != 5u || memcmp(out_r, out_a, nr) != 0) {
        puts_s("FAIL: lz4_8_encode stride3\n"); return 183;
    }
    nr = ref_lz4_8_encode_lines(src, 0u | (4u << 16), out_r, 64u, &lr);
    na = un_asm_lz4_8_encode_lines(src, 0u | (4u << 16), out_a, 64u, &la);
    if (nr != 0u || na != 0u || lr != 4u || la != 4u) { puts_s("FAIL: lz4_8_encode s0\n"); return 184; }
    nr = ref_lz4_8_encode_lines(src, 80u | (0u << 16), out_r, 64u, &lr);
    na = un_asm_lz4_8_encode_lines(src, 80u | (0u << 16), out_a, 64u, &la);
    if (nr != 0u || na != 0u || lr != 0u || la != 0u) { puts_s("FAIL: lz4_8_encode l0\n"); return 185; }
    return 0;
}

int test_main(void) {
    int rc;
    if ((rc = test_crypto()) != 0) return rc;
    if ((rc = test_hash_lz4_run4()) != 0) return rc;
    if ((rc = test_apu()) != 0) return rc;
    if ((rc = test_vm()) != 0) return rc;
    if ((rc = test_phase2()) != 0) return rc;
    if ((rc = test_phase3()) != 0) return rc;
    if ((rc = test_phase4_3d()) != 0) return rc;
    if ((rc = test_phase5_apu_m09()) != 0) return rc;
    if ((rc = test_phase6()) != 0) return rc;
    if ((rc = test_phase7()) != 0) return rc;
    if ((rc = test_phase8()) != 0) return rc;
    if ((rc = test_phase9()) != 0) return rc;
    if ((rc = test_phase10()) != 0) return rc;
    puts_s("PASS: all 121 Xtensa LX106 assembly kernels match C reference bit-for-bit!\n");
    return 0;
}
'''

def main():
    if not CC.is_file():
        raise SystemExit(f"Missing Xtensa compiler: {CC}")
    if not QEMU:
        raise SystemExit("Missing qemu-system-xtensa")

    with tempfile.TemporaryDirectory(prefix="xtensa-asm-test-") as td:
        td = pathlib.Path(td)
        (td / "start.S").write_text(START_S)
        (td / "sim.ld").write_text(SIM_LD)
        (td / "ref_coproc.c").write_text(REF_COPROC_C)
        (td / "ref_cpu.c").write_text(REF_CPU_C)
        (td / "harness.c").write_text(HARNESS_C)

        cflags_base = [
            "-Os", "-ffunction-sections", "-fdata-sections",
            "-mtext-section-literals", "-mlongcalls", "-std=gnu99",
            "-I", str(ROOT / "include"), "-I", str(ROOT / "src"),
        ]

        ref_crypto_o = td / "ref_crypto.o"
        subprocess.check_call([
            str(CC), *cflags_base, "-Wall", "-Wextra", "-Werror",
            "-DUN_COMPACT_CRYPTO_HOST_TEST=1", "-DUN_COMPACT_CRYPTO_REF=1",
            "-Dun_compact_sha1_block=ref_un_compact_sha1_block",
            "-Dun_compact_md5_block=ref_un_compact_md5_block",
            "-Dun_compact_aes_expand=ref_un_compact_aes_expand",
            "-Dun_compact_aes_encrypt_block=ref_un_compact_aes_encrypt_block",
            "-Dun_compact_aes_decrypt_block=ref_un_compact_aes_decrypt_block",
            "-c", str(ROOT / "firmware/un_compact_crypto.c"), "-o", str(ref_crypto_o)
        ])

        asm_crypto_o = td / "asm_crypto.o"
        subprocess.check_call([
            str(CC), "-Wa,--text-section-literals", "-Wa,--longcalls",
            "-Wa,--no-target-align",
            "-c", str(ROOT / "firmware/un_compact_crypto_xtensa.S"), "-o", str(asm_crypto_o)
        ])

        ref_coproc_o = td / "ref_coproc.o"
        subprocess.check_call([
            str(CC), *cflags_base, "-fira-loop-pressure",
            "-c", str(td / "ref_coproc.c"), "-o", str(ref_coproc_o)
        ])

        ref_cpu_o = td / "ref_cpu.o"
        subprocess.check_call([
            str(CC), *cflags_base, "-fira-loop-pressure",
            "-c", str(td / "ref_cpu.c"), "-o", str(ref_cpu_o)
        ])

        asm_coproc_o = td / "asm_coproc.o"
        subprocess.check_call([
            str(CC), "-Wa,--text-section-literals", "-Wa,--longcalls",
            "-Wa,--no-target-align",
            "-c", str(ROOT / "firmware/un_coproc_asm_xtensa.S"), "-o", str(asm_coproc_o)
        ])

        # Report code sizes (C vs ASM)
        print("=== Code size comparison (Xtensa LX106 .text + new .rodata) ===")
        def sec_sizes(obj):
            out = subprocess.check_output([str(OBJDUMP), "-h", str(obj)], text=True)
            res = {}
            for line in out.splitlines():
                cols = line.split()
                if len(cols) >= 3 and (cols[1].startswith(".text.") or cols[1].startswith(".rodata.")):
                    res[cols[1]] = int(cols[2], 16)
            return res

        rc_sz = sec_sizes(ref_crypto_o)
        ac_sz = sec_sizes(asm_crypto_o)
        rp_sz = sec_sizes(ref_coproc_o)
        rcpu_sz = sec_sizes(ref_cpu_o)
        for k, v in rcpu_sz.items():
            rp_sz.setdefault(k, v)
        ap_sz = sec_sizes(asm_coproc_o)

        c_crypto_tot = sum(v for k, v in rc_sz.items() if any(x in k for x in (
            "sha1_block", "md5_block", "aes_encrypt_block", "aes_decrypt_block",
            "aes_mix_columns", "aes_add_rk", "aes_xtime")))
        a_crypto_tot = sum(ac_sz.values())
        print(f"  Crypto (4 kernels): C={c_crypto_tot} B -> ASM={a_crypto_tot} B ({a_crypto_tot - c_crypto_tot:+d} B)")

        pairs = [
            ("fnv1a_32",         [".text.fnv1a_32"], [".text.un_asm_fnv1a_32"]),
            ("crc32_ieee_upd",   [".text.crc32_ieee_update"], [".text.un_asm_crc32_ieee_update", ".rodata.un_asm_crc32_tbl"]),
            ("lz4_decomp",       [".text.lz4_decompress_block"], [".text.un_asm_lz4_decompress_block"]),
            ("run4_encode_line", [".text.run4_encode_line"], [".text.un_asm_run4_encode_line"]),
            ("apu_to_bus",       [".text.apu_to_bus"], [".text.un_asm_apu_to_bus"]),
            ("apu_fm (fm0)",     [".text.apu_fm"], [".text.un_asm_apu_fm0"]),
            ("brr4_f01_block",   [".text.apu_enc_brr4_f01_block"], [".text.un_asm_apu_enc_brr4_f01_block", ".rodata.un_asm_brr_rec"]),
            ("brr4_8_block",     [".text.apu_enc_brr4_8_block"], [".text.un_asm_apu_enc_brr4_8_block"]),
            ("vm_run_fast",      [".text.vm_run_fast"], [".text.un_asm_vm_run_fast", ".rodata.un_asm_vm_tables"]),
            ("rle_encode_line",  [".text.rle_encode_line"], [".text.un_asm_rle_encode_line"]),
            ("rle_packbits",     [".text.rle_decode_packbits"], [".text.un_asm_rle_decode_packbits"]),
            ("adler32_update",   [".text.adler32_update"], [".text.un_asm_adler32_update"]),
            ("isqrt32",          [".text.isqrt32"], [".text.un_asm_isqrt32"]),
            ("sin_q14",          [".text.sin_q14"], [".text.un_asm_sin_q14"]),
            ("apu_lfsr_step",    [".text.apu_lfsr_step"], [".text.un_asm_apu_lfsr_step"]),
            ("apply_patch",      [".text.coproc_apply_patch"], [".text.un_asm_coproc_apply_patch"]),
            ("huff_decode",      [".text.infs_sym"], [".text.un_asm_huff_decode"]),
            ("ima4_enc+dec",     [".text.apu_ima4_dec_nib", ".text.uv_adpcm_enc", ".text.uv_adpcm_dec",
                                  ".rodata.k_ima4_step_tab", ".rodata.k_ima4_idx_tab",
                                  ".rodata.uv_step_tab", ".rodata.uv_idx_tab"],
                                 [".text.un_asm_ima4_dec_nib", ".text.un_asm_ima4_enc_sample", ".rodata.un_asm_ima4_tbl"]),
            ("z80_alu+16+ed",    [".text.z80_alu", ".text.z80_inc8", ".text.z80_dec8", ".text.z80_cb_shift",
                                  ".text.z80_pack_f", ".text.z80_cc", ".text.z80_rd_rp", ".text.z80_wr_rp",
                                  ".text.ref_z80_daa", ".text.ref_z80_set_szp", ".text.ref_z80_add16",
                                  ".text.ref_z80_rot_a", ".text.ref_z80_add_sp", ".text.ref_z80_rd_reg",
                                  ".text.ref_z80_wr_reg", ".text.ref_z80_bit", ".text.ref_z80_ed_rot",
                                  ".text.ref_z80_cpi_flags"],
                                 [".text.un_asm_z80_alu"]),
            ("p65_alu+rmw+huc",  [".text.p65_adc", ".text.p65_sbc", ".text.p65_cmp", ".text.p65_bit",
                                  ".text.p65_alu_rd", ".text.p65_huc_cyc", ".text.ref_p65_set_zn",
                                  ".text.ref_p65_rmw"],
                                 [".text.un_asm_p65_adc"]),
            ("apu_interp_samp",  [".text.apu_interp_sample"], [".text.un_asm_apu_interp_sample"]),
            ("apu_blep",         [".text.apu_blep"], [".text.un_asm_apu_blep"]),
            ("apu_lfsr_samp+s8", [".text.apu_lfsr_sample", ".text.apu_lfsr_sid8"], [".text.un_asm_apu_lfsr_sample"]),
            ("apu_adpcm_fast16", [".text.apu_adpcm4_fast16_step", ".text.apu_adpcm2_fast16_step",
                                  ".rodata.k_adpcm4_fast16_steps", ".rodata.k_adpcm4_fast16_adj"],
                                 [".text.un_asm_apu_adpcm_fast16_step", ".rodata.un_asm_fast16_tbl"]),
            ("apu_lfo_step",     [".text.apu_lfo_step"], [".text.un_asm_apu_lfo_step"]),
            ("fb_blend_px",      [".text.fb_blend_px"], [".text.un_asm_fb_blend_px"]),
            ("fb_put_packed",    [".text.ref_fb_put_packed"], [".text.un_asm_fb_put_packed"]),
            ("tm4_4bpp_row",     [".text.ref_fb_tilemap_4bpp_row"], [".text.un_asm_fb_tilemap_4bpp_row"]),
            ("planar_px",        [".text.planar_px"], [".text.un_asm_planar_px"]),
            ("rot2_q14",         [".text.rot2_q14"], [".text.un_asm_rot2_q14"]),
            ("mesh_view",        [".text.mesh_view"], [".text.un_asm_mesh_view"]),
            ("mat3_rot5",        [".text.mat3_rot5"], [".text.un_asm_mat3_rot5"]),
            ("clip_tri_near",    [".text.clip_tri_near"], [".text.un_asm_clip_tri_near"]),
            ("mesh_proj_batch",  [".text.mesh_proj_batch", ".text.mesh_point_p", ".text.mesh_proj"], [".text.un_asm_mesh_proj_batch"]),
            ("fb_edge_init",     [".text.fb_edge_init"], [".text.un_asm_fb_edge_init"]),
            ("fb_rows_fast+z",   [".text.fb_rows", ".text.fb_row_put"], [".text.un_asm_fb_rows_fast"]),
            ("raster_tex_col",   [".text.ref_raster_tex_col"], [".text.un_asm_raster_tex_col"]),
            ("raster_tex_span",  [".text.ref_raster_tex_span"], [".text.un_asm_raster_tex_span"]),
            ("portal_eff_light", [".text.portal_eff_light"], [".text.un_asm_portal_eff_light"]),
            ("portal_shade_px",  [".text.portal_shade_px"], [".text.un_asm_portal_shade_px"]),
            ("portal_flat_step", [".text.ref_portal_flat_step"], [".text.un_asm_portal_flat_step"]),
            ("sphere_shade_px",  [".text.ref_sphere_shade_px"], [".text.un_asm_sphere_shade_px"]),
            ("atan2_u16",        [".text.atan2_u16"], [".text.un_asm_atan2_u16"]),
            ("apu_echo",         [".text.apu_echo"], [".text.un_asm_apu_echo"]),
            ("apu_finish",       [".text.apu_finish"], [".text.un_asm_apu_finish"]),
            ("apu_sine+blk",     [".text.ref_apu_sine", ".text.ref_apu_sine_block"], [".text.un_asm_apu_sine"]),
            ("apu_osc+blep",     [".text.ref_apu_pulse_block", ".text.ref_apu_trisaw_block", ".text.ref_apu_sid_combo"],
                                 [".text.un_asm_apu_osc_block", ".text.un_asm_apu_blep_blk"]),
            ("apu_pgen+wraps",   [".text.ref_apu_phase_gen", ".text.ref_apu_wraps_block"],
                                 [".text.un_asm_apu_phase_gen", ".text.un_asm_apu_wraps_block"]),
            ("apu_enc_fast16",   [".text.apu_enc_adpcm4_fast16_sym", ".text.apu_enc_adpcm2_fast16_sym"],
                                 [".text.un_asm_apu_enc_fast16_sym"]),
            ("apu_scale_mix",    [".text.ref_apu_scale_mix"], [".text.un_asm_apu_scale_mix"]),
            ("apu_pinc_mod",     [".text.ref_apu_pinc_mod"], [".text.un_asm_apu_pinc_mod"]),
            ("m09_alu+un+daa",   [".text.ref_m09_add8", ".text.ref_m09_sub8", ".text.ref_m09_addsub16",
                                  ".text.m09_unary", ".text.ref_m09_cond", ".text.m09_tfr_get", ".text.m09_tfr_set",
                                  ".text.ref_m09_daa"],
                                 [".text.un_asm_m09_add8", ".text.un_asm_m09_sub8",
                                  ".text.un_asm_m09_addsub16", ".text.un_asm_m09_unary",
                                  ".text.un_asm_m09_cond", ".text.un_asm_m09_tfr_get"]),
            ("apu_brr4_step",    [".text.ref_apu_brr4_step"], [".text.un_asm_apu_brr4_step"]),
            ("apu_prec_step",    [".text.ref_apu_prec_step", ".text.apu_prec_step_bit"], [".text.un_asm_apu_prec_step"]),
            ("uv_ulaw_enc+dec",  [".text.uv_ulaw_enc", ".text.uv_ulaw_dec"], [".text.un_asm_uv_ulaw_enc"]),
            ("expand_1bpp+lut",  [".text.ref_expand_1bpp", ".text.ref_expand_1bpp_mask", ".text.ref_lut_remap"],
                                 [".text.un_asm_expand_1bpp"]),
            ("rotozoom_span",    [".text.ref_rotozoom_span"], [".text.un_asm_rotozoom_span"]),
            ("fb_line_8bpp",     [".text.ref_fb_line_8bpp"], [".text.un_asm_fb_line_8bpp"]),
            ("cp16_alu+sh+cnd",  [".text.ref_cp16_addsub", ".text.ref_cp16_cond", ".text.ref_cp16_shift"],
                                 [".text.un_asm_cp16_addsub", ".text.un_asm_cp16_shift"]),
            ("btc4_encode_blk",  [".text.btc4_encode_block", ".text.bbgggrrr_luma"], [".text.un_asm_btc4_encode_block"]),
            ("pack124+rgb+xor",  [".text.rgb_err", ".text.pack_scanline", ".text.ref_xor_row"],
                                 [".text.un_asm_pack_scanline_124"]),
            ("bmscale_px",       [".text.bmscale_sample_px"], [".text.un_asm_bmscale_sample_px"]),
            ("vm_cond+flags",    [".text.vm_cond_true", ".text.vm_set_zn", ".text.vm_set_add", ".text.vm_set_sub"],
                                 [".text.un_asm_vm_cond_true"]),
            ("apu_env_tick",     [".text.apu_tick_voices"], [".text.un_asm_apu_env_tick"]),
            ("uv_plc+gn+fx+m8",  [".text.ref_uv_plc_lag", ".text.ref_uv_gain_peak", ".text.uv_apply_fx",
                                  ".text.ref_uv_mix_peer", ".text.ref_uv_pack_pcm8"],
                                 [".text.un_asm_uv_dsp"]),
            ("lz4_8_encode",     [".text.coproc_lz4_8_encode_lines"], [".text.un_asm_lz4_8_encode_lines"]),
        ]
        c_cp_tot = a_cp_tot = 0
        for label, ck, ak in pairs:
            cs = sum(rp_sz.get(k, 0) for k in ck)
            as_ = sum(ap_sz.get(k, 0) for k in ak)
            c_cp_tot += cs; a_cp_tot += as_
            print(f"  {label:18s}: C={cs:4d} B -> ASM={as_:4d} B ({as_ - cs:+d} B)")
        print(f"  Coproc+CPU+3D(117): C={c_cp_tot} B -> ASM={a_cp_tot} B ({a_cp_tot - c_cp_tot:+d} B)")

        elf = td / "test_all.elf"
        subprocess.check_call([
            str(CC), "-nostdlib", *cflags_base,
            "-Wl,--gc-sections", "-T", str(td / "sim.ld"),
            str(td / "start.S"), str(td / "harness.c"),
            str(ref_crypto_o), str(asm_crypto_o),
            str(ref_coproc_o), str(ref_cpu_o), str(asm_coproc_o),
            "-lgcc", "-o", str(elf)
        ])
        print("=== QEMU dc232b bit-exact verification & deterministic cycle counts ===", flush=True)
        r = subprocess.run([
            QEMU, "-M", "sim", "-cpu", "dc232b", "-icount", "shift=0",
            "-nographic", "-monitor", "none", "-serial", "stdio",
            "-semihosting", "-kernel", str(elf)
        ], timeout=10)
        if r.returncode != 0:
            raise SystemExit(f"QEMU test failed with exit code {r.returncode}")

if __name__ == "__main__":
    main()
