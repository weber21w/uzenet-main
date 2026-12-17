#ifndef UZEBOX_PLATFORM_H
#define UZEBOX_PLATFORM_H
#include "../Soccer/Platform.h"
extern "C" {
#include <uzebox.h>
}
class UzeboxPlatform : public PlatformBase {
public:
    enum Mode { Solo, LocalTwo, LinkHost, LinkJoin, OnlineFour };
    void init();
    void loadSettings();
    bool saveSettings();
    bool update();
    void serviceNetwork(bool scanoutWait=false);
    void begin(Mode requested);
    void disconnectMultiplayer();
    void playSound(const uint16_t* pattern);
    void audioTick();
    void message(const char* title, const char* detail);
    void showError(const char* title,const char* detail);
    Mode mode;
    bool connecting;
    uint8_t localSeat;
    bool radarBlend;
    void captureInputs();
private:
    uint8_t phase, settle;
    bool errorShown, errorArmed,waitingShown;
    void waiting(uint16_t now);
    uint16_t seed, networkFrame, lastProgress;
    uint16_t sample(uint8_t port);
    void commit(const uint16_t* inputs);
};
extern UzeboxPlatform Platform;
void clearHud();
void drawHudText(const char* text,uint8_t column);
void clearDisplay(uint8_t colour);
void clearColour(uint8_t colour);
uint16_t beginColourFrame(); // Waits for blank; returns the field it begins in.
void setGrassScroll(int16_t cameraY);
void drawColourSprite(int16_t x,int16_t y,const uint8_t* data,uint8_t w,uint8_t h,uint8_t kit=0);
void drawColourMask(int16_t x,int16_t y,const uint8_t* data,uint8_t w,uint8_t h,uint8_t colour);
void drawColourPixel(int16_t x,int16_t y,uint8_t colour);
void fillColourRect(int16_t x,int16_t y,uint8_t w,uint8_t h,uint8_t colour);
void drawBitmap(int16_t x,int16_t y,const uint8_t* data,uint8_t w,uint8_t h,uint8_t colour);
void drawPixel(int16_t x,int16_t y,uint8_t colour);
void fillRect(int16_t x,int16_t y,uint8_t w,uint8_t h,uint8_t colour);
inline void ERROR(const char*) {}
#endif
