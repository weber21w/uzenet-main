#include "../Soccer/Engine.h"
int main() {
    Platform.init();
    SetPalette(255,0);
    engine.init();
    uint16_t nextTick=GetVsyncCounter()+2;
    while(true) {
        while((int16_t)(GetVsyncCounter()-nextTick)<0) {
            if(Platform.mode==UzeboxPlatform::OnlineFour)Platform.serviceNetwork();
            else WaitVsync(1);
        }
        nextTick+=2;
        if((int16_t)(GetVsyncCounter()-nextTick)>=0)nextTick=GetVsyncCounter()+2;
        if(Platform.update()) {
            engine.update();
            if(Platform.connecting)continue;
            beginColourFrame();
            asm volatile(".global ColourPaintBegin\nColourPaintBegin:");
            radarMode=0;
            clearHud();
            clearColour(engine.gameState==GameState_Playing?1:0);
            engine.draw();
            Display();
            asm volatile(".global SoccerFrameComplete\nSoccerFrameComplete:");
        }
    }
}
