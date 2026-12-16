#!/usr/bin/env python3
"""Compile the game's actual EEPROM functions with a power-cut EEPROM backend."""
from pathlib import Path
import subprocess
import tempfile
root = Path(__file__).resolve().parent.parent
source = (root / 'ArduGolf.c').read_text()
functions = source[source.index('static char const SAVE_IDENT'):source.index('/* --- game.cpp --- */')]
prefix = r'''
#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "data/ArduGolfSaveFormat.h"
#include "data/ArduGolfResumeFormat.h"
#define PROGMEM
#define pgm_read_byte(p) (*(p))
#define static_assert _Static_assert
typedef uint8_t u8;
typedef uint16_t u16;
static uint8_t image[2048], baseline[2048], shots[18];
static course_save_data savedata;
static uint8_t fs[400];
static uint16_t ag_save_sequence, ag_round_sequence;
static uint8_t ag_save_active_slot, ag_round_active_slot, ag_course_id, ag_num_levels=18;
static bool ag_round_available;
static unsigned writes, cut=100000;
static uint8_t eeprom_read(uint16_t i) { assert(i<2048); return image[i]; }
static void eeprom_update(uint16_t i,uint8_t v) {
    assert(i<2048); if(writes++<cut) image[i]=v;
}
'''
tests = r'''
static void select_course(uint8_t id) {
    ag_course_id=id; ag_save_sequence=ag_round_sequence=0;
    ag_save_active_slot=ag_round_active_slot=255;
    memset(&savedata,0,sizeof(savedata));
}
int main(void) {
    memset(image,255,sizeof(image));
    /* A Patch 15 Classic save is imported only into Classic. */
    select_course(0); ag_default_save(); savedata.best_holes[0]=7;
    savedata.checksum=checksum(); memcpy(image+700,&savedata,sizeof(savedata));
    for(uint8_t id=0;id<AG_MAX_COURSES;++id) {
        select_course(id); load(); assert(savedata.best_holes[0]==(id?255:7));
        savedata.best_holes[0]=id+2; savedata.checksum=checksum(); save();
        ag_round_refresh(); assert(!ag_round_available);
        ag_round_start(); shots[0]=id+2; ag_round_commit(true,1);
    }
    for(uint8_t id=0;id<AG_MAX_COURSES;++id) {
        select_course(id); load(); assert(savedata.best_holes[0]==id+2);
        ag_round_refresh(); assert(ag_round_available);
        uint8_t hole; assert(ag_round_resume(&hole)); assert(hole==1 && shots[0]==id+2);
    }
    /* A course switch after loading must invalidate the cached slot/sequence. */
    select_course(2); load(); assert(ag_save_sequence==1);
    savedata.best_holes[0]=1; savedata.checksum=checksum(); save();
    select_course(0); load(); assert(savedata.best_holes[0]==2);
    /* Exercise every interrupted EEPROM write in each independent score pair. */
    memcpy(baseline,image,sizeof(image));
    for(uint8_t id=0;id<AG_MAX_COURSES;++id) {
        for(unsigned stop=0;stop<108;++stop) {
            memcpy(image,baseline,sizeof(image)); select_course(id); load();
            uint8_t before=savedata.best_holes[0];
            savedata.best_holes[0]=9; savedata.checksum=checksum();
            writes=0; cut=stop; save(); cut=100000;
            select_course(id); load(); assert(savedata.best_holes[0]==before || savedata.best_holes[0]==9);
            for(uint8_t other=0;other<AG_MAX_COURSES;++other) if(other!=id) {
                select_course(other); load(); assert(savedata.best_holes[0]==(other==2?1:other+2));
            }
        }
    }
    /* Same power-cut sweep for progress and completion tombstones. */
    for(uint8_t id=0;id<AG_MAX_COURSES;++id) for(unsigned ended=0;ended<2;++ended) {
        for(unsigned stop=0;stop<31;++stop) {
            memcpy(image,baseline,sizeof(image)); select_course(id); ag_round_refresh();
            uint8_t h; assert(ag_round_resume(&h));
            writes=0; cut=stop;
            if(ended) ag_round_complete(); else { shots[1]=5; ag_round_commit(true,2); }
            cut=100000; select_course(id); ag_round_refresh();
            if(!ended || ag_round_available) { assert(ag_round_resume(&h)); assert(h==1 || (!ended && h==2)); }
            for(uint8_t other=0;other<AG_MAX_COURSES;++other) if(other!=id) {
                select_course(other); ag_round_refresh(); assert(ag_round_resume(&h)); assert(h==1 && shots[0]==other+2);
            }
        }
    }
    /* Reject a CRC-valid record addressed to a different stable course ID. */
    memcpy(image,baseline,sizeof(image));
    memcpy(image+ag_score_address(1),image+ag_score_address(0),AG_SAVE_RECORD_SIZE);
    select_course(1); load(); assert(savedata.best_holes[0]==255);
    /* Serene accepts its second hole and rejects progress past its two holes. */
    memcpy(image,baseline,sizeof(image));select_course(1);ag_num_levels=2;
    uint8_t serene_hole;ag_round_refresh();assert(ag_round_resume(&serene_hole) && serene_hole==1);
    ag_round_commit(true,2);select_course(1);ag_round_refresh();
    assert(ag_round_resume(&serene_hole) && serene_hole==1);
    /* A non-18-hole course cannot resume beyond its own hole count. */
    select_course(0); ag_num_levels=1; ag_round_refresh();
    uint8_t only_hole; assert(ag_round_resume(&only_hole) && only_hole==0);
    puts("PASS actual per-course saves/resumes: legacy import, isolation, cached slots, wrong IDs, 510 power-cut cases");
}
'''
with tempfile.TemporaryDirectory(prefix='ardugolf-save-test-') as temp:
    path = Path(temp)
    (path / 'test.c').write_text(prefix + functions + tests)
    subprocess.run(['cc','-std=c11','-Wall','-Wextra','-Werror','-fsanitize=address,undefined','-fno-omit-frame-pointer','-g','-I'+str(root),str(path/'test.c'),'-o',str(path/'test')],check=True)
    subprocess.run([str(path/'test')],check=True)
