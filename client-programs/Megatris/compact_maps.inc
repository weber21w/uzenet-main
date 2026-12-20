/* Rows share literal, repeated and consecutive tile-ID runs. No pixel changes. */
struct CompactRowReader { const unsigned char *p; unsigned int tile; unsigned char left,step; };
static unsigned int CompactNext(struct CompactRowReader *r) {
    if(r->left) { r->left--; r->tile+=r->step; return r->tile; }
    unsigned char code=pgm_read_byte(r->p++);
    if(code<192) r->tile=code;
    else if(code<194) r->tile=((unsigned int)(code-192)<<8)|pgm_read_byte(r->p++);
    else {
        r->step=code>=224;
        r->left=code-(r->step?224:194);
        r->tile+=r->step;
    }
    return r->tile;
}
static void CompactDrawMap(unsigned char x,unsigned char y,const int *map) {
    unsigned char w=pgm_read_byte(map),h=pgm_read_byte((const unsigned char*)map+1);
    for(unsigned char row=0;row<h;row++) {
        struct CompactRowReader r={(const unsigned char*)pgm_read_word(map+1+row),0,0,0};
        for(unsigned char col=0;col<w;col++) SetTile(x+col,y+row,CompactNext(&r));
    }
}
#define DrawMapRLE CompactDrawMap
