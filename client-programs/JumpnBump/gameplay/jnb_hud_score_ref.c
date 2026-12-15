/* Canonical game HUD: commit establishes arena map base zero before this call.
 * Other map/profile fallbacks remain in JumpnBump.c. */
#include <stdint.h>
#include <avr/pgmspace.h>
extern uint8_t player[],hud_score_cache[];
extern const uint8_t jnb_hud_score_x[] PROGMEM,jnb_exact_row_pixels[] PROGMEM;
extern const uint16_t jnb_audio_digits_rows[] PROGMEM;
extern uint8_t jnb_network_hud(void);
extern void JnbWriteHudRows(const uint16_t *,const uint16_t *,uint16_t,uint16_t);
void jnb_update_hud(void){
 if(jnb_network_hud())return;
 for(uint8_t i=0;i<4;i++){
  uint8_t score=player[i*14+11];while(score>=100)score-=100;
  if(score==hud_score_cache[i])continue;
  hud_score_cache[i]=score;
  uint8_t tens=0;while(score>=10){score-=10;tens++;}
  JnbWriteHudRows(jnb_audio_digits_rows+tens*8,jnb_audio_digits_rows+score*8,
    (uint16_t)jnb_exact_row_pixels,0x5800u+(uint16_t)pgm_read_byte(jnb_hud_score_x+i)*2);
 }
}
