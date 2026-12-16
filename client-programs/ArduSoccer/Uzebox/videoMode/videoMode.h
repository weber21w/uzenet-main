#pragma once
extern u8 radarPixels[186];
extern u8 radarMode;
extern u8 hudTiles[29];
extern const u8 hudFont[];
extern u8 sBuffer[VM23_BUFFER_SIZE];
extern u8 colourGrass[80];
extern u8 colourPalette[4];
void Display(void);
void ArduboyDisplay(void);
void ClearDisplayBuffer(void);
void SetPalette(u8 fg,u8 bg);
void SetInvert(u8 enabled);
