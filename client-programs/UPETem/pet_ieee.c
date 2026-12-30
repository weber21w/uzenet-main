/* Commodore 2040/4040 Virtual IEEE-488 (PIA2+VIA) Disk Drive #8 for UPETem.
 * Services OPEN, CLOSE, REFILL (TALK), and EXEC (SA 15) requests from pet_io_vm.c
 * directly against the mounted SD .D64 image via Petit FatFs. */

#ifndef PET_IEEE_C
#define PET_IEEE_C

#define PET_IEEE_MAX_CH    4u
#define PET_IEEE_CHUNK_MAX 128u

#define PET_IEEE_CMD_NONE   0u
#define PET_IEEE_CMD_OPEN   1u
#define PET_IEEE_CMD_CLOSE  2u
#define PET_IEEE_CMD_REFILL 3u
#define PET_IEEE_CMD_EXEC   4u

#define PET_IEEE_CH_CLOSED 0u
#define PET_IEEE_CH_FILE   1u
#define PET_IEEE_CH_DIR    2u
#define PET_IEEE_CH_STATUS 3u

typedef struct {
    u8  mode;
    u8  sa;
    u8  track;
    u8  sector;
    u16 pos;        /* byte offset inside current 256-byte sector (2..used) */
    u8  eof;
    u8  dir_stage;  /* 0=loadaddr+hdr, 1=entries, 2=footer, 3=done */
    u8  dir_idx;    /* entry index for LOAD "$" */
    u16 dir_line_off;
    u16 dir_free_blocks;
} PetIeeeChannel;

static PetD64*        g_ieee_d64 = 0;
static PetIeeeChannel g_ieee_ch[PET_IEEE_MAX_CH];
static u8             g_ieee_status_code = 73u; /* 73=CBMDOS V2.1, 0=OK, 62=NOT FOUND, 26=WR PROT */
static u8             g_ieee_status_pos = 0u;

static const char PROGMEM k_ieee_st_ok[]  = "00, OK,00,00\r";
static const char PROGMEM k_ieee_st_fnf[] = "62, FILE NOT FOUND,00,00\r";
static const char PROGMEM k_ieee_st_wp[]  = "26, WRITE PROTECT ON,00,00\r";
static const char PROGMEM k_ieee_st_dos[] = "73,CBMDOS V2.1,00,00\r";

static const char* pet_ieee_status_pgm(u8 code)
{
    if (code == 0u) return k_ieee_st_ok;
    if (code == 62u) return k_ieee_st_fnf;
    if (code == 26u) return k_ieee_st_wp;
    return k_ieee_st_dos;
}

static void PetIeeeReset(PetD64* d64)
{
    u8 i;
    g_ieee_d64 = d64;
    for (i = 0u; i < PET_IEEE_MAX_CH; i++) {
        g_ieee_ch[i].mode = PET_IEEE_CH_CLOSED;
        g_ieee_ch[i].sa = 0xFFu;
    }
    g_ieee_status_code = 73u;
    g_ieee_status_pos = 0u;
}

static PetIeeeChannel* pet_ieee_find_ch(u8 sa, u8 alloc_new)
{
    u8 i;
    for (i = 0u; i < PET_IEEE_MAX_CH; i++) {
        if (g_ieee_ch[i].mode != PET_IEEE_CH_CLOSED && g_ieee_ch[i].sa == sa) {
            return &g_ieee_ch[i];
        }
    }
    if (!alloc_new) return 0;
    for (i = 0u; i < PET_IEEE_MAX_CH; i++) {
        if (g_ieee_ch[i].mode == PET_IEEE_CH_CLOSED) {
            memset(&g_ieee_ch[i], 0, sizeof(g_ieee_ch[i]));
            g_ieee_ch[i].sa = sa;
            return &g_ieee_ch[i];
        }
    }
    /* Evict slot 0 if all 4 slots are occupied */
    memset(&g_ieee_ch[0], 0, sizeof(g_ieee_ch[0]));
    g_ieee_ch[0].sa = sa;
    return &g_ieee_ch[0];
}

static u8 pet_ieee_upper(u8 c)
{
    if ((c >= 0xC1u) && (c <= 0xDAu)) c &= 0x7Fu;
    if ((c >= 'a') && (c <= 'z')) c = (u8)(c - 32u);
    return c;
}

static u8 pet_ieee_wild_match(const char* pat, const char* name)
{
    for (;;) {
        u8 pc = pet_ieee_upper((u8)*pat);
        u8 nc = pet_ieee_upper((u8)*name);
        if (pc == '*') return 1u;
        if (pc == 0u) return (nc == 0u) ? 1u : 0u;
        if (nc == 0u) return 0u;
        if (pc != '?' && pc != nc) return 0u;
        pat++;
        name++;
    }
}

/* Read nth closed directory entry (SEQ/PRG/USR/REL) from D64 Track 18. */
static u8 pet_ieee_read_any_entry(PetD64* d64, u8 index, PetD64DirEntry* entry)
{
    u8* buf = g_pet_d64_sector_buf;
    u8 track = PET_D64_DIR_TRACK;
    u8 sector = PET_D64_DIR_SECTOR;
    u8 found = 0u;

    if (!d64 || !entry) return 0u;
    PetD64SeenClear();
    while (track != 0u) {
        u8 slot;
        if (!PetD64SeenMark(track, sector)) return 0u;
        if (!PetD64ReadSector(d64, track, sector, buf)) return 0u;
        for (slot = 0u; slot < 8u; slot++) {
            u16 off = (u16)(2u + (u16)slot * 32u);
            u8 ftype = buf[off + PET_D64_DIRENT_TYPE];
            u8 t = (u8)(ftype & 0x07u);
            if (((ftype & 0x80u) == 0u) || (t < 1u) || (t > 4u)) continue;
            if (buf[off + PET_D64_DIRENT_TRACK] == 0u) continue;
            if (found == index) {
                u8 i;
                entry->type = t;
                entry->track = buf[off + PET_D64_DIRENT_TRACK];
                entry->sector = buf[off + PET_D64_DIRENT_SECTOR];
                entry->blocks = (u16)buf[off + PET_D64_DIRENT_BLOCKS_L] |
                                ((u16)buf[off + PET_D64_DIRENT_BLOCKS_H] << 8);
                for (i = 0u; i < PET_D64_MAX_NAME; i++) {
                    u8 ch = buf[off + PET_D64_DIRENT_NAME + i];
                    if (ch == 0x00u || ch == 0xA0u) break;
                    entry->name[i] = (char)ch;
                }
                entry->name[i] = 0;
                return 1u;
            }
            found++;
        }
        track = buf[0];
        sector = buf[1];
    }
    return 0u;
}

static u16 pet_ieee_count_free_blocks(PetD64* d64)
{
    u8* buf = g_pet_d64_sector_buf;
    u16 total = 0u;
    u8 trk;
    if (!d64 || !PetD64ReadSector(d64, 18u, 0u, buf)) return 0u;
    for (trk = 1u; trk <= 35u; trk++) {
        if (trk == 18u) continue;
        total = (u16)(total + buf[trk * 4u]);
    }
    return total;
}

/* Build one BASIC directory line into tmp[40]; returns byte length. */
static u8 pet_ieee_build_dir_line(PetIeeeChannel* ch, u8* tmp)
{
    u8 n = 0u;
    if (ch->dir_stage == 0u) {
        /* Load address $0401 + Line 0: drive header from BAM (Track 18 Sector 0) */
        u8* bam = g_pet_d64_sector_buf;
        u8 i;
        u8 ok = (g_ieee_d64 && PetD64ReadSector(g_ieee_d64, 18u, 0u, bam));
        tmp[n++] = 0x01u; tmp[n++] = 0x04u; /* BASIC load addr $0401 */
        tmp[n++] = 0x01u; tmp[n++] = 0x01u; /* non-zero next-line link */
        tmp[n++] = 0x00u; tmp[n++] = 0x00u; /* line number 0 (drive 0) */
        tmp[n++] = 0x12u;                   /* RVS ON */
        tmp[n++] = '"';
        for (i = 0u; i < 16u; i++) {
            u8 c = ok ? bam[0x90u + i] : ' ';
            tmp[n++] = (c == 0xA0u || c == 0u) ? ' ' : c;
        }
        tmp[n++] = '"';
        tmp[n++] = ' ';
        for (i = 0u; i < 5u; i++) {
            u8 c = ok ? bam[0xA2u + i] : ' ';
            tmp[n++] = (c == 0xA0u || c == 0u) ? ' ' : c;
        }
        tmp[n++] = 0x00u;
        return n;
    }
    if (ch->dir_stage == 1u) {
        PetD64DirEntry ent;
        if (pet_ieee_read_any_entry(g_ieee_d64, ch->dir_idx, &ent)) {
            u8 pad = (ent.blocks < 10u) ? 3u : ((ent.blocks < 100u) ? 2u : 1u);
            u8 i, name_len = 0u;
            const char* ext = (ent.type == 1u) ? "SEQ" :
                              (ent.type == 2u) ? "PRG" :
                              (ent.type == 3u) ? "USR" : "REL";
            tmp[n++] = 0x01u; tmp[n++] = 0x01u;
            tmp[n++] = (u8)(ent.blocks & 0xFFu);
            tmp[n++] = (u8)(ent.blocks >> 8);
            while (pad--) tmp[n++] = ' ';
            tmp[n++] = '"';
            while (ent.name[name_len] && name_len < 16u) {
                tmp[n++] = (u8)ent.name[name_len++];
            }
            tmp[n++] = '"';
            for (i = name_len; i < 16u; i++) tmp[n++] = ' ';
            tmp[n++] = ' ';
            tmp[n++] = (u8)ext[0];
            tmp[n++] = (u8)ext[1];
            tmp[n++] = (u8)ext[2];
            tmp[n++] = 0x00u;
            return n;
        }
        ch->dir_stage = 2u;
    }
    if (ch->dir_stage == 2u) {
        static const char PROGMEM k_bf[] = "BLOCKS FREE.";
        u8 i;
        tmp[n++] = 0x01u; tmp[n++] = 0x01u;
        tmp[n++] = (u8)(ch->dir_free_blocks & 0xFFu);
        tmp[n++] = (u8)(ch->dir_free_blocks >> 8);
        for (i = 0u; i < 12u; i++) tmp[n++] = pgm_read_byte(&k_bf[i]);
        tmp[n++] = 0x00u;
        tmp[n++] = 0x00u; tmp[n++] = 0x00u; /* BASIC end-of-program */
        return n;
    }
    return 0u;
}

/* Fill up to PET_IEEE_CHUNK_MAX bytes for channel sa. Returns bytes written, sets *eof_out. */
static u8 PetIeeeRefill(u8 sa, u8* dst, u8* eof_out)
{
    u8 out_n = 0u;
    *eof_out = 1u;

    if (sa == 15u) {
        const char* p = pet_ieee_status_pgm(g_ieee_status_code);
        while (out_n < PET_IEEE_CHUNK_MAX) {
            u8 c = pgm_read_byte(p + g_ieee_status_pos);
            if (c == 0u) {
                g_ieee_status_code = 0u;
                g_ieee_status_pos = 0u;
                *eof_out = 1u;
                return out_n;
            }
            dst[out_n++] = c;
            g_ieee_status_pos++;
            if (pgm_read_byte(p + g_ieee_status_pos) == 0u) {
                g_ieee_status_code = 0u;
                g_ieee_status_pos = 0u;
                *eof_out = 1u;
                return out_n;
            }
        }
        *eof_out = 0u;
        return out_n;
    }

    PetIeeeChannel* ch = pet_ieee_find_ch(sa, 0u);
    if (!ch || ch->eof) {
        *eof_out = 1u;
        return 0u;
    }

    if (ch->mode == PET_IEEE_CH_DIR) {
        u8 line[40];
        while (out_n < PET_IEEE_CHUNK_MAX && ch->dir_stage < 3u) {
            u8 llen = pet_ieee_build_dir_line(ch, line);
            if (llen == 0u) {
                ch->dir_stage = 3u;
                break;
            }
            while (ch->dir_line_off < llen && out_n < PET_IEEE_CHUNK_MAX) {
                dst[out_n++] = line[ch->dir_line_off++];
            }
            if (ch->dir_line_off >= llen) {
                ch->dir_line_off = 0u;
                if (ch->dir_stage == 0u) {
                    ch->dir_stage = 1u;
                    ch->dir_idx = 0u;
                } else if (ch->dir_stage == 1u) {
                    ch->dir_idx++;
                } else if (ch->dir_stage == 2u) {
                    ch->dir_stage = 3u;
                }
            }
        }
        if (ch->dir_stage >= 3u) {
            ch->eof = 1u;
            *eof_out = 1u;
        } else {
            *eof_out = 0u;
        }
        return out_n;
    }

    if (ch->mode == PET_IEEE_CH_FILE) {
        u8* sec = g_pet_d64_sector_buf;
        while (out_n < PET_IEEE_CHUNK_MAX && ch->track != 0u) {
            u8 nt, ns;
            u16 used;
            if (!PetD64ReadSector(g_ieee_d64, ch->track, ch->sector, sec)) {
                ch->eof = 1u;
                break;
            }
            nt = sec[0];
            ns = sec[1];
            used = (nt == 0u) ? ((ns == 0u) ? 2u : (u16)(ns + 1u)) : PET_D64_SECTOR_SIZE;
            while ((u16)ch->pos < used && out_n < PET_IEEE_CHUNK_MAX) {
                dst[out_n++] = sec[ch->pos++];
            }
            if ((u16)ch->pos >= used) {
                ch->track = nt;
                ch->sector = ns;
                ch->pos = 2u;
                if (nt == 0u) {
                    ch->eof = 1u;
                    break;
                }
            }
        }
        *eof_out = (ch->eof || ch->track == 0u) ? 1u : 0u;
        return out_n;
    }

    return 0u;
}

static void PetIeeeHandleOpen(u8 sa, const u8* fn_raw, u8 fn_len)
{
    char pat[21];
    u8 i = 0u, p = 0u;
    u8 req_type = 0u; /* 0 = any (or PRG on SA 0), 1=SEQ, 2=PRG, 3=USR */
    u8 is_write = (sa == 1u) ? 1u : 0u;
    PetIeeeChannel* ch;

    if (sa == 15u) {
        /* OPEN 15,8,15[,"cmd"] */
        g_ieee_status_pos = 0u;
        if (fn_len > 0u) {
            u8 c0 = pet_ieee_upper(fn_raw[0]);
            if (c0 == 'I') g_ieee_status_code = 0u;
            else if (c0 == 'U') g_ieee_status_code = 73u;
        }
        return;
    }

    ch = pet_ieee_find_ch(sa, 1u);
    if (!ch) return;
    ch->mode = PET_IEEE_CH_CLOSED;
    ch->eof = 1u;

    if (!g_ieee_d64) {
        g_ieee_status_code = 62u;
        return;
    }

    /* Strip optional drive prefix ("0:" or "@0:") */
    if (fn_len > 0u && fn_raw[0] == '@') i = 1u;
    if ((u8)(i + 1u) < fn_len && fn_raw[i + 1u] == ':') i = (u8)(i + 2u);

    /* Copy filename up to first ',' or end */
    while (i < fn_len && p < 20u) {
        u8 c = fn_raw[i++];
        if (c == ',') break;
        if (c == 0xA0u || c == 0x0Du) break;
        pat[p++] = (char)pet_ieee_upper(c);
    }
    pat[p] = 0;

    /* Parse optional ,type,mode suffixes */
    while (i < fn_len) {
        u8 c = pet_ieee_upper(fn_raw[i++]);
        if (c == 'W' || c == 'A') is_write = 1u;
        else if (c == 'P') req_type = 2u;
        else if (c == 'S') req_type = 1u;
        else if (c == 'U') req_type = 3u;
        while (i < fn_len && fn_raw[i] != ',') i++;
        if (i < fn_len && fn_raw[i] == ',') i++;
    }

    if (is_write) {
        g_ieee_status_code = 26u; /* WRITE PROTECT ON */
        g_ieee_status_pos = 0u;
        return;
    }

    /* Directory listing: "$" or "$0..." */
    if (pat[0] == '$') {
        ch->mode = PET_IEEE_CH_DIR;
        ch->dir_stage = 0u;
        ch->dir_idx = 0u;
        ch->dir_line_off = 0u;
        ch->dir_free_blocks = pet_ieee_count_free_blocks(g_ieee_d64);
        ch->eof = 0u;
        g_ieee_status_code = 0u;
        g_ieee_status_pos = 0u;
        return;
    }

    /* Empty name or "*" on LOAD (sa==0): match first PRG */
    if (pat[0] == 0) {
        pat[0] = '*';
        pat[1] = 0;
    }
    if (sa == 0u && req_type == 0u) req_type = 2u;

    /* Search Track 18 directory */
    for (i = 0u; i < 144u; i++) {
        PetD64DirEntry ent;
        if (!pet_ieee_read_any_entry(g_ieee_d64, i, &ent)) break;
        if (req_type != 0u && ent.type != req_type) continue;
        if (pet_ieee_wild_match(pat, ent.name)) {
            ch->mode = PET_IEEE_CH_FILE;
            ch->track = ent.track;
            ch->sector = ent.sector;
            ch->pos = 2u;
            ch->eof = 0u;
            g_ieee_status_code = 0u;
            g_ieee_status_pos = 0u;
            return;
        }
    }

    /* Fallback: if SA 0 didn't find PRG, try any file type (some games load SEQ via LOAD) */
    if (sa == 0u && req_type == 2u) {
        for (i = 0u; i < 144u; i++) {
            PetD64DirEntry ent;
            if (!pet_ieee_read_any_entry(g_ieee_d64, i, &ent)) break;
            if (pet_ieee_wild_match(pat, ent.name)) {
                ch->mode = PET_IEEE_CH_FILE;
                ch->track = ent.track;
                ch->sector = ent.sector;
                ch->pos = 2u;
                ch->eof = 0u;
                g_ieee_status_code = 0u;
                g_ieee_status_pos = 0u;
                return;
            }
        }
    }

    g_ieee_status_code = 62u; /* FILE NOT FOUND */
    g_ieee_status_pos = 0u;
}

static void PetIeeeHandleClose(u8 sa)
{
    PetIeeeChannel* ch = pet_ieee_find_ch(sa, 0u);
    if (ch) {
        ch->mode = PET_IEEE_CH_CLOSED;
        ch->sa = 0xFFu;
        ch->eof = 1u;
    }
}

#endif /* PET_IEEE_C */
