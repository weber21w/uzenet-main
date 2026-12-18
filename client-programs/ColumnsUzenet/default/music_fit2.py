from pathlib import Path
r=Path('/mnt/c/uzenet-master/client-programs/ColumnsUzenet')
p=r/'columns_netplay.h';s=p.read_text().replace('#define CN_LOCAL_QUEUE 8u','#define CN_LOCAL_QUEUE 16u').replace('curses[2][6]','curses[6] /* two four-bit credit counts per curse */');p.write_text(s)
p=r/'columns_netplay.c';s=p.read_text().replace('static uint16_t get16', '''static uint8_t curse_credit(const ColumnsNetplay *n,uint8_t p,uint8_t c) {
    return (n->curses[c]>>(p*4u))&15u;
}
static uint16_t get16''').replace('if(curse) { if(n->curses[target][curse-1u]==255u) n->failed=1; else ++n->curses[target][curse-1u]; }','if(curse) { if(curse_credit(n,target,curse-1u)==15u) n->failed=1; else n->curses[curse-1u]+=(1u<<(target*4u)); }').replace('n->curses[p][i]','curse_credit(n,p,i)').replace('!n->curses[p][c-1u]','!curse_credit(n,p,c-1u)').replace('--n->curses[p][c-1u]','n->curses[c-1u]-=(1u<<(p*4u))');p.write_text(s)
p=r/'columns_music.c';s=p.read_text().replace('static u16 music_pos, music_end, music_loop;','static u16 music_pos;').replace('/* 1: verified SPI cache, 2: producer active */','/* bit 0: cache verified, bit 1: active, bit 2: song */').replace('if(music_pos==music_end) music_pos=music_loop;', 'u8 song=music_flags>>2;\n        if(music_pos==pgm_read_word(&columns_music_layout[song][1]))\n            music_pos=pgm_read_word(&columns_music_layout[song][2]);').replace('    music_end=pgm_read_word(&columns_music_layout[song][1]);\n    music_loop=pgm_read_word(&columns_music_layout[song][2]);\n','').replace('music_flags=3u;','music_flags=3u|(song<<2);');p.write_text(s)
p=r/'columnsdefines.h';s=p.read_text().replace('uint16_t crashedpiecex[MAX_PLAYERS*3];','''#if COLUMNS_NET
/* X is 0..208 while active. Crossing either edge disables the fragment,
 * so eight-bit underflow (>208) preserves the original off-screen test. */
uint8_t crashedpiecex[MAX_PLAYERS*3];
#else
uint16_t crashedpiecex[MAX_PLAYERS*3];
#endif''');p.write_text(s)
