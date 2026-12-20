/* Render the shipped table and ball assets through the SPI compositor. */
#include "preview_pocket_entries.c"
void PreviewTable(u8 occupied){
 Pool_RenderBegin();Pool_DrawTable();Pool_BitmapPhysicsBackground(0);
 for(u8 i=0;i<16;i++)Pool_HideBall(i);
 if(occupied){
  Pool_DrawStaticRack();
  Pool_LoadBallFrame4bpp(0,BALL_CUE,0,0,8,8);
  Pool_StampBallBlock(0,46,76,8);
 }
 Pool_RenderEnd();callback();
}
