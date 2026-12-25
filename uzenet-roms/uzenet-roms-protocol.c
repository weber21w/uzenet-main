#define _POSIX_C_SOURCE 200809L
#include "uzenet-roms-protocol.h"

#include <ctype.h>
#include <errno.h>
#include <sqlite3.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

static void set_error(char *dst, size_t cap, const char *text)
{
    if(dst && cap) snprintf(dst, cap, "%s", text ? text : "ROM catalog error");
}

uint32_t uzenet_roms_crc32_begin(void){ return 0xffffffffu; }
uint32_t uzenet_roms_crc32_update(uint32_t state, const uint8_t *data, size_t len)
{
    while(data && len--){
        state ^= *data++;
        for(unsigned bit = 0u; bit < 8u; ++bit)
            state = (state >> 1) ^ (0xedb88320u & (uint32_t)-(int32_t)(state & 1u));
    }
    return state;
}
uint32_t uzenet_roms_crc32_end(uint32_t state){ return state ^ 0xffffffffu; }

static uint32_t le32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static int valid_id(const char *s)
{
    if(!s || strlen(s) != UZENET_ROMS_ID_BYTES) return 0;
    for(size_t i = 0u; i < UZENET_ROMS_ID_BYTES; ++i){
        unsigned char c = (unsigned char)s[i];
        if(!(isalnum(c) || c == '_' || c == '-')) return 0;
    }
    return 1;
}

static int valid_sfn(const char *s)
{
    size_t n = s ? strlen(s) : 0u;
    if(!n || n > UZENET_ROMS_FILENAME_MAX || s[0] == '.') return 0;
    const char *dot = strchr(s, '.');
    if(!dot || strchr(dot + 1, '.')) return 0;
    size_t stem = (size_t)(dot - s), ext = n - stem - 1u;
    if(stem < 1u || stem > 8u || ext < 1u || ext > 3u) return 0;
    for(size_t i = 0u; i < n; ++i){
        unsigned char c = (unsigned char)s[i];
        if(c == '.') continue;
        if(!(isalnum(c) || c == '_' || c == '-')) return 0;
    }
    return 1;
}

static int valid_basename(const char *s)
{
    if(!s || !*s || s[0] == '.') return 0;
    for(; *s; ++s) if(*s == '/' || *s == '\\') return 0;
    return 1;
}

static int is_uze_name(const char *s)
{
    const char *dot = s ? strrchr(s, '.') : NULL;
    return dot != NULL && strcasecmp(dot, ".uze") == 0;
}

static void make_updater_filename(char *dst, size_t cap,
                                  const char *file_name, const char *id)
{
    if(valid_sfn(file_name)) snprintf(dst, cap, "%s", file_name);
    else snprintf(dst, cap, "%.8s.UZE", id);
}

static void make_label(char *dst, size_t cap, const char *title, const char *version)
{
    if(!title) title = "";
    if(!version) version = "";
    if(*version) snprintf(dst, cap, "%s %s", title, version);
    else snprintf(dst, cap, "%s", title);
    for(size_t i = 0u; dst[i]; ++i){
        unsigned char c = (unsigned char)dst[i];
        if(c < 32u || c >= 127u) dst[i] = ' ';
    }
}

int uzenet_roms_inspect_image(const char *path, uint32_t *transfer_crc,
                              uint32_t *transfer_size,
                              char *error, size_t error_cap)
{
    struct stat st;
    FILE *f = NULL;
    uint8_t hdr[UZENET_ROMS_UZE_HEADER_SIZE];
    uint32_t crc, dependency_len, xfer;
    size_t source_size, required, padding_end;

    if(!path || stat(path, &st) != 0 || !S_ISREG(st.st_mode)){
        set_error(error, error_cap, "ROM image missing"); return -1;
    }
    if(st.st_size < (off_t)UZENET_ROMS_UZE_HEADER_SIZE ||
       st.st_size > (off_t)UZENET_ROMS_MAX_TRANSFER){
        set_error(error, error_cap, "ROM image size is not updater-compatible"); return -1;
    }
    source_size = (size_t)st.st_size;
    f = fopen(path, "rb");
    if(!f){ set_error(error, error_cap, "cannot open ROM image"); return -1; }
    if(fread(hdr, 1u, sizeof(hdr), f) != sizeof(hdr) || memcmp(hdr, "UZEBOX", 6u) != 0){
        fclose(f); set_error(error, error_cap, "bad UZE header"); return -1;
    }
    uint32_t program_size = le32(hdr + 8u);
    if(!program_size || program_size > UZENET_ROMS_MAX_PROGRAM){
        fclose(f); set_error(error, error_cap, "bad UZE program size"); return -1;
    }
    dependency_len = le32(hdr + UZENET_ROMS_DEPENDENCY_OFFSET);
    required = UZENET_ROMS_UZE_HEADER_SIZE + (size_t)program_size;
    if(source_size < required){
        fclose(f); set_error(error, error_cap, "UZE file is shorter than its program size"); return -1;
    }
    if(dependency_len){
        uint64_t expected = (uint64_t)UZENET_ROMS_PADDED_UZE_SIZE + dependency_len;
        if(expected > UZENET_ROMS_MAX_TRANSFER || source_size != (size_t)expected){
            fclose(f); set_error(error, error_cap, "UZE dependency length does not match file size"); return -1;
        }
        padding_end = UZENET_ROMS_PADDED_UZE_SIZE;
        xfer = (uint32_t)expected;
    }else{
        if(source_size > UZENET_ROMS_PADDED_UZE_SIZE){
            fclose(f); set_error(error, error_cap, "UZE has undeclared dependency data"); return -1;
        }
        padding_end = source_size;
        xfer = UZENET_ROMS_PADDED_UZE_SIZE;
    }
    if(fseek(f, (long)required, SEEK_SET) != 0){
        fclose(f); set_error(error, error_cap, "cannot seek UZE padding"); return -1;
    }
    for(size_t pos = required; pos < padding_end; ++pos){
        int c = fgetc(f);
        if(c == EOF || c != 0xff){
            fclose(f); set_error(error, error_cap, "UZE program slot is not 0xff padded"); return -1;
        }
    }

    rewind(f);
    crc = uzenet_roms_crc32_begin();
    uint8_t buf[512];
    size_t n, total = 0u;
    while((n = fread(buf, 1u, sizeof(buf), f)) != 0u){
        crc = uzenet_roms_crc32_update(crc, buf, n);
        total += n;
    }
    if(ferror(f)){ fclose(f); set_error(error, error_cap, "ROM image read failed"); return -1; }
    fclose(f);
    memset(buf, 0xff, sizeof(buf));
    while(total < xfer){
        size_t fill = (size_t)xfer - total;
        if(fill > sizeof(buf)) fill = sizeof(buf);
        crc = uzenet_roms_crc32_update(crc, buf, fill);
        total += fill;
    }
    crc = uzenet_roms_crc32_end(crc);
    if(transfer_crc) *transfer_crc = crc;
    if(transfer_size) *transfer_size = xfer;
    return 0;
}

int uzenet_roms_validate_image(const char *path, uint32_t expected_crc,
                               uint32_t expected_size,
                               char *error, size_t error_cap)
{
    uint32_t actual_crc = 0u, actual_size = 0u;
    if(uzenet_roms_inspect_image(path, &actual_crc, &actual_size, error, error_cap) != 0) return -1;
    if(actual_size != expected_size){ set_error(error, error_cap, "ROM catalog size mismatch"); return -1; }
    if(actual_crc != expected_crc){ set_error(error, error_cap, "ROM catalog CRC mismatch"); return -1; }
    return 0;
}

int uzenet_roms_load_catalog(const char *database_path, const char *rom_dir,
                             uzenet_rom_entry_t *entries, size_t cap,
                             size_t *count, char *error, size_t error_cap)
{
    sqlite3 *db = NULL;
    sqlite3_stmt *stmt = NULL;
    int rc = -1;
    if(count) *count = 0u;
    if(!database_path || !rom_dir || !entries || !cap || !count){
        set_error(error, error_cap, "bad catalog arguments"); return -1;
    }
    if(sqlite3_open_v2(database_path, &db, SQLITE_OPEN_READONLY, NULL) != SQLITE_OK){
        set_error(error, error_cap, "official ROM database unavailable"); goto out;
    }
    sqlite3_busy_timeout(db, 5000);
    /* Check optional channel/category columns for backward compatibility with older schemas. */
    int has_channel = 0, has_category = 0;
    if(sqlite3_prepare_v2(db, "PRAGMA table_info(official_roms)", -1, &stmt, NULL) == SQLITE_OK){
        while(sqlite3_step(stmt) == SQLITE_ROW){
            const char *col = (const char *)sqlite3_column_text(stmt, 1);
            if(col && strcmp(col, "channel") == 0) has_channel = 1;
            else if(col && strcmp(col, "category") == 0) has_category = 1;
        }
        sqlite3_finalize(stmt); stmt = NULL;
    }
    const char *sql = (has_channel && has_category)
        ? "SELECT room_rom_id,build,title,version,file_name,stored_name,file_size,channel,category "
          "FROM official_roms WHERE published=1 ORDER BY title COLLATE NOCASE,room_rom_id"
        : "SELECT room_rom_id,build,title,version,file_name,stored_name,file_size,'official','games' "
          "FROM official_roms WHERE published=1 ORDER BY title COLLATE NOCASE,room_rom_id";
    if(sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) != SQLITE_OK){
        set_error(error, error_cap, "official ROM catalog schema unavailable"); goto out;
    }
    while(sqlite3_step(stmt) == SQLITE_ROW){
        const char *id = (const char *)sqlite3_column_text(stmt, 0);
        sqlite3_int64 build64 = sqlite3_column_int64(stmt, 1);
        const char *title = (const char *)sqlite3_column_text(stmt, 2);
        const char *version = (const char *)sqlite3_column_text(stmt, 3);
        const char *file_name = (const char *)sqlite3_column_text(stmt, 4);
        const char *stored_name = (const char *)sqlite3_column_text(stmt, 5);
        sqlite3_int64 db_size = sqlite3_column_int64(stmt, 6);
        const char *channel = (const char *)sqlite3_column_text(stmt, 7);
        const char *category = (const char *)sqlite3_column_text(stmt, 8);
        char path[512];
        struct stat st;
        uint32_t crc = 0u, transfer_size = 0u;

        /* Web-only .hex/.bin releases remain in /api/roms but cannot be written
         * by the standard UZE updater/Bootloader path. */
        if(!valid_id(id) || build64 < 1 || build64 > 0xffffffffLL ||
           !is_uze_name(file_name) || !valid_basename(stored_name)) continue;
        if(snprintf(path, sizeof(path), "%s/%s", rom_dir, stored_name) >= (int)sizeof(path)) continue;
        if(stat(path, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size != db_size) continue;
        if(uzenet_roms_inspect_image(path, &crc, &transfer_size, NULL, 0u) != 0) continue;
        if(*count >= cap){ set_error(error, error_cap, "official ROM catalog too large"); goto out; }

        uzenet_rom_entry_t *e = &entries[*count];
        memset(e, 0, sizeof(*e));
        memcpy(e->id, id, UZENET_ROMS_ID_BYTES);
        e->id[UZENET_ROMS_ID_BYTES] = '\0';
        e->build = (uint32_t)build64;
        e->crc32 = crc;
        e->size = transfer_size;
        e->flags = UZENET_ROMS_FLAG_PUBLIC |
                   (transfer_size > UZENET_ROMS_PADDED_UZE_SIZE ? UZENET_ROMS_FLAG_DEPENDENCY : 0u);
        if(has_channel && has_category){
            uint8_t meta = 0x80u;
            if(channel && strcasecmp(channel, "experimental") == 0) meta |= 0x10u;
            uint8_t cat = 0u;
            if(category && strcasecmp(category, "apps") == 0) cat = 1u;
            else if(category && strcasecmp(category, "emulators") == 0) cat = 2u;
            e->flags |= (uint8_t)(meta | (cat << 5));
        }
        make_updater_filename(e->filename, sizeof(e->filename), file_name, id);
        make_label(e->label, sizeof(e->label), title, version);
        snprintf(e->image, sizeof(e->image), "%s", stored_name);
        ++(*count);
    }
    if(sqlite3_errcode(db) != SQLITE_OK && sqlite3_errcode(db) != SQLITE_DONE){
        set_error(error, error_cap, "official ROM catalog read failed"); goto out;
    }
    /* Optional immutable import inventory: raw companion files and ROMs.
     * CRC is computed once by the staging tool, never per 64 KiB request. */
    sqlite3_finalize(stmt); stmt=NULL;
    if(sqlite3_prepare_v2(db,"SELECT name FROM sqlite_master WHERE type='table' AND name='rom_files'",-1,&stmt,NULL)!=SQLITE_OK)goto out;
    int have_files=sqlite3_step(stmt)==SQLITE_ROW;
    sqlite3_finalize(stmt);stmt=NULL;
    if(have_files){
        if(sqlite3_prepare_v2(db,"SELECT id,build,title,file_name,stored_name,file_size,crc32 FROM rom_files ORDER BY title COLLATE NOCASE,id",-1,&stmt,NULL)!=SQLITE_OK)goto out;
        while(sqlite3_step(stmt)==SQLITE_ROW){
            const char *id=(const char *)sqlite3_column_text(stmt,0);
            const char *name=(const char *)sqlite3_column_text(stmt,3);
            const char *stored=(const char *)sqlite3_column_text(stmt,4);
            sqlite3_int64 size=sqlite3_column_int64(stmt,5),build=sqlite3_column_int64(stmt,1);
            char path[512];struct stat st;
            if(!valid_id(id)||!valid_sfn(name)||!valid_basename(stored)||
               size<1||size>UZENET_ROMS_MAX_TRANSFER||build<1||build>0xffffffffLL ||
               *count>=cap || strlen(stored)>=sizeof(entries[0].image)){
                set_error(error,error_cap,"invalid imported catalog entry");goto out;
            }
            for(size_t j=0;j<*count;j++)if(!strcmp(entries[j].id,id)||!strcasecmp(entries[j].filename,name)){
                set_error(error,error_cap,"duplicate catalog identity or destination");goto out;
            }
            if(snprintf(path,sizeof(path),"%s/%s",rom_dir,stored)>=(int)sizeof(path)||
               stat(path,&st)||!S_ISREG(st.st_mode)||st.st_size!=size){
                set_error(error,error_cap,"imported file missing or size changed");goto out;
            }
            uzenet_rom_entry_t *e=&entries[(*count)++];memset(e,0,sizeof(*e));
            snprintf(e->id,sizeof(e->id),"%s",id);e->build=(uint32_t)build;
            e->size=(uint32_t)size;e->crc32=(uint32_t)sqlite3_column_int64(stmt,6);
            e->flags=UZENET_ROMS_FLAG_PUBLIC|UZENET_ROMS_FLAG_RAW;
            snprintf(e->filename,sizeof(e->filename),"%s",name);
            snprintf(e->image,sizeof(e->image),"%s",stored);
            make_label(e->label,sizeof(e->label),(const char *)sqlite3_column_text(stmt,2),"");
        }
        if(sqlite3_errcode(db)!=SQLITE_OK && sqlite3_errcode(db)!=SQLITE_DONE)goto out;
    }
    rc = 0;
out:
    if(stmt) sqlite3_finalize(stmt);
    if(db) sqlite3_close(db);
    return rc;
}
