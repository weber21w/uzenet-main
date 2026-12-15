/* Original strip collector, shared by the fallback and AVR comparisons. */
static uint16_t m18_collect_sprite_columns_c(const M18Sprite *sprites,uint8_t count,
    uint8_t section_view,uint8_t line,uint8_t run_len,uint8_t fine_x,
    uint8_t *active_sprites,uint8_t *touched_cols)
{
    uint8_t active_count=0,touched_count=0;
    (void)section_view;
                for(uint8_t i=0;i<count;i++){
                    const M18Sprite *s=&sprites[i];
                    int16_t left,right;
                    uint8_t first_col,last_col;
#if M18_SPRITE_VIEW_MASKS
                    if(!m18_sprite_visible_in_view(s,section_view)) continue;
#endif
                    if(!m18_sprite_supported(s)){
                        if(s && (s->pixels || s->width || s->height)) m18_sprite_overflow=1u;
                        continue;
                    }
                    if((int16_t)(s->y+s->height-1)<(int16_t)line ||
                       s->y>=(int16_t)(line+run_len)) continue;
                    left=(int16_t)(fine_x+s->x);
                    right=(int16_t)(left+s->width-1);
                    if(left<(int16_t)fine_x) left=fine_x;
                    if(right>(int16_t)(fine_x+RCPROAM_VM_VISIBLE_W_PX-1u))
                        right=(int16_t)(fine_x+RCPROAM_VM_VISIBLE_W_PX-1u);
                    if(left>right) continue;
                    first_col=(uint8_t)((uint16_t)left>>3);
                    last_col=(uint8_t)((uint16_t)right>>3);
                    if(last_col>=RCPROAM_VM_SCAN_COLS) last_col=RCPROAM_VM_SCAN_COLS-1u;
#if M18_SPARSE_COLUMN_LIST
                    if(active_count<M18_MAX_SPRITES) active_sprites[active_count++]=i;
                    else m18_sprite_overflow=1u;
                    for(uint8_t col=first_col;col<=last_col;col++)
                        touched_count=m18_sparse_add_col(touched_cols,touched_count,col);
#else
                    for(uint8_t col=first_col;col<=last_col;col++) touched|=(uint32_t)1UL<<col;
#endif
                }

    return touched_count|((uint16_t)active_count<<8);
}
