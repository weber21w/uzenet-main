#include "rcp_tracks.h"
#include "rcproam_spimap.h"
uint8_t rcp_track_bank=(RCP_TRACK_SPI>>16);
void RcpTrackSelect(uint8_t track){
    uint8_t mirror=track&128u; track&=127u;
    if(track>=RCP_TRACK_COUNT) track=0;
    rcp_track_bank=(uint8_t)((RCP_TRACK_SPI>>16)+(track+(mirror?RCP_TRACK_COUNT:0u))*2u);
    RcpLineInvalidate();
}
void RcpTrackGrid(uint8_t car,RcpGrid *grid){
    /* SD coordinates and the AVR use the same little-endian word layout. */
    RcpTrackRead(RCP_TRACK_META_OFFSET+(uint16_t)car*5u,5,(uint8_t *)grid);
}
void RcpTrackPreview(uint8_t xy[4]){
    RcpTrackRead(RCP_TRACK_META_OFFSET+20u,4,xy);
}
