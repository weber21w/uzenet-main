#ifndef QBERT_SPANS_H
#define QBERT_SPANS_H
/* Exact packed-byte bounds for both incoming updates and the preceding
 * frame's coverage. The raster reads these two-byte records directly. */
typedef struct {u8 x,len;} QbertSpan;
typedef char qbert_span_record_size[sizeof(QbertSpan)==2?1:-1];
/* The incoming span replaces any overlapping old coverage. Only the parts
 * outside it need restoring from the current front bank. */
static inline u8 QbertSpanRepairs(QbertSpan old,u8 x,u8 len,QbertSpan out[2]) {
    u8 end=old.x+old.len,next_end=x+len,n=0;
    if(next_end<=old.x || x>=end){out[0]=old;return 1;}
    if(old.x<x){out[n].x=old.x;out[n++].len=x-old.x;}
    if(next_end<end){out[n].x=next_end;out[n++].len=end-next_end;}
    return n;
}
#endif
