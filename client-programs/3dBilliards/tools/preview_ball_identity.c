/* Actual SPI compositor fixture: matched solid/stripe colour pairs. */
#include "preview_pocket_entries.c"
void PreviewIdentity(u8 pose){
 Pool_RenderBegin();Pool_DrawTable();Pool_BitmapPhysicsBackground(0);
 Pool_DrawHudText_P(1,0,PSTR("BALL GROUP READABILITY"));
 Pool_DrawHudText_P(1,1,PSTR("SOLIDS 1 TO 7"));
 Pool_DrawHudText_P(1,2,PSTR("STRIPES 9 TO 15"));
 Pool_DrawHudText_P(1,3,PSTR("HOST SPI COMPOSITOR"));
 Pool_DrawHudText_P(1,5,PSTR("SOLIDS"));
 Pool_DrawHudText_P(1,10,PSTR("STRIPES"));
 for(u8 i=0;i<16;i++)Pool_HideBall(i);
 for(u8 i=0;i<7;i++){
  Pool_LoadBallFrame4bpp(i,BALL_SOLID,i+1,pose*4,8,8);
  Pool_StampBallBlock(i,20+i*24,56,8);
  Pool_LoadBallFrame4bpp(i+7,BALL_STRIPE,i+9,pose*4,8,8);
  Pool_StampBallBlock(i+7,20+i*24,96,8);
 }
 Pool_RenderEnd();callback();
}
