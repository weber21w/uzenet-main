#ifndef ESP_PLATFORM_SPI_H
#define ESP_PLATFORM_SPI_H
#include <avr/io.h>
/* Match MegaBomber: establish inactive outputs for BOTH selects before SD
 * initialization can clock any command onto the shared bus. */
static inline void EspSpiDeselect(void){
 PORTA|=_BV(PA4);DDRA|=_BV(PA4);
 PORTD|=_BV(PD6);DDRD|=_BV(PD6);
}
#endif
