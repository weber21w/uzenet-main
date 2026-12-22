/* Generated from the ROM MARIA display-list tables. */
#if defined(__AVR__) && JOUST_NATIVE_VIDEO
#define JOUST_SCENERY_TAIL __attribute__((section(".joust_bg_tail")))
#else
#define JOUST_SCENERY_TAIL JOUST_FLASH
#endif
static const u8 JoustRomPlatforms[7][5] JOUST_FLASH = {{6,14,6,1,0},{17,12,3,1,6},{0,12,5,1,9},{13,11,5,2,14},{5,6,7,1,24},{0,5,3,1,31},{17,5,3,1,34}};
static const u8 JoustRomPlatformCells[] JOUST_FLASH = {23,24,25,26,27,28,29,30,31,32,33,34,35,36,37,38,39,40,41,0,0,42,43,29,44,45,46,47,48,49,50,51,52,53,54,55,56};
static const u8 JoustRomBottomCells[] JOUST_FLASH = {57,57,57,58,59,60,61,62,63,64,65,66,67,68,69,70,71,57,57,57,0,0,0,72,73,74,75,76,77,78,79,80,81,82,83,84,85,0,0,0,0,0,0,86,87,88,89,90,91,92,93,94,95,96,97,98,99,0,0,0};
static const u8 JoustRomBridgePatterns[] JOUST_FLASH = {57,100,101,102,103,104,105,106,0,58,107,108,109,109,57,110,111,112,113,114,115,116,0,71,117,118,119,120};
static const u8 JoustRomSpawnPositions[] JOUST_SCENERY_TAIL = {7,20,0,12,15,11,7,6};
static const u8 JoustRomSpawnCells[] JOUST_SCENERY_TAIL = {121,122,123,124,125,126,127,128,129,130,131,132,133,134,135,136,137,138,139,140,141,142,143,144,145,146,147,148,149,48,150,151,48,152,153,48};
