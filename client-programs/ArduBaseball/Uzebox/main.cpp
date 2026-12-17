#include "../Soccer/Engine.h"
int main() {
    Platform.init();
    SetPalette(255,0);
    engine.init();
    // The counter advances partway through blank, while a busy scene may still
    // be painting. Judge deadlines by the field read as blank began, or that
    // scene would start the next update one field early and the one after late.
    uint16_t field=GetVsyncCounter(),nextTick=field+2;
    while(true) {
        bool online=Platform.mode==UzeboxPlatform::OnlineFour;
        if(online)field=GetVsyncCounter();
        while((int16_t)(field-nextTick)<0) {
            if(online)Platform.serviceNetwork();
            else WaitVsync(1);
            field=GetVsyncCounter();
        }
        nextTick+=2;
        if((int16_t)(field-nextTick)>=0)nextTick=field+2;
        if(Platform.update()) {
            engine.update();
            if(Platform.connecting)continue;
            field=beginColourFrame();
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
