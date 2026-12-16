#ifndef UW_STORE_JSON_H
#define UW_STORE_JSON_H
#include "uw_store.h"
/* Single foreground parser; spans are offsets within the selected bank. */
extern uint8_t uw_json_bank;
typedef struct {uint16_t begin,end;} uw_json_span;
int uw_json_member(uw_json_span object,const char *key_p,uw_json_span *value);
int uw_json_item(uw_json_span array,uint16_t *cursor,uw_json_span *value);
int uw_json_string(uw_json_span value,char *out,size_t cap);
int uw_json_equal(uw_json_span value,const char *text_p);
int uw_json_u32(uw_json_span value,uint32_t *out);
int uw_filexfer_compact_store(size_t plain_len,uint8_t *out,size_t cap,size_t *n);
#endif
