#include <avr/io.h>
#include <uzebox.h>

/*
 * Minimal sound backend for the current Barbarian port stage.
 * The video ISR still references these symbols, but the real Uzebox
 * music/SFX engine is intentionally not linked while audio is stubbed.
 */
volatile u8 sound_enabled = 0;

void update_sound(void){
}
