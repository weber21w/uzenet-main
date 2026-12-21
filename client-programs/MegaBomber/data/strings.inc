const char strUzeboxOffset[]    PROGMEM = "SXCEMV";//get around ram tile limit for RamifyFont()
const char strUzeboxLive[]      PROGMEM = "UZEBOX3LIVE";
const char strLocal[]           PROGMEM = "LOCAL";
const char strNetwork[]         PROGMEM = "UZENET";

const char strGettingList[]     PROGMEM = "5GETTING3LIST5";
const char strPing[]            PROGMEM = "PING";
const char strNoGames[]         PROGMEM = "NO3GAMES3FOUND";
const char strEmpty[]           PROGMEM = "55EMPTY553";
const char strBack[]            PROGMEM = "BACK";
const char strQuit[]            PROGMEM = "QUIT";
const char strRefresh[]         PROGMEM = "REFRESH";

const char strTeam[]            PROGMEM = "TEAM";
const char strCpu[]             PROGMEM = "CPU";
const char strMan[]             PROGMEM = "MAN";
const char strOn[]              PROGMEM = "ON ";
const char strOff[]             PROGMEM = "OFF";




/* Select-level names now live in the 16-byte padding tail of each preview
   slot. Keep the historical table source available only for diagnostics/tools;
   release ROMs deliberately do not compile it. */
#ifdef MB_EMBED_STAGE_NAMES
const char levelNames[] PROGMEM =
   "PER USUAL\0"
   "FACTORY FLOOR\0"
   "IGLOO ARENA\0"
   "NINJA HOUSE\0"
   "MANIC MINECART\0"
   "SANDMAN\0"
   "SEESAW\0"
   "TRAPDOOR\0"
   "FUNGII JUMP\0"
   "HIDE SEEK BOOM\0"
   "CLANK CLANK\0"
   "RING OF FIRE\0"
   "ROAD CLOSED\0"
   "STRANGE LOOP\0"
   "CONTRAPTION\0"
   "CLIFF PUNCH\0"
   "MAGNETRON\0"
   "NONSTOP\0"
   "SWIRLY CANDY\0"
   "MOVE N GROVE\0"
   "MYSTERY CART\0"
   "DECKED OUT\0"
   "CURVEBOMB\0"
   "CHOCOLATE WARP\0"
   "PIPE PANIC\0"
   "FOREST MAZE\0"
   "ANCIENT CASTLE\0"
   "SOUTH POLE\0"
   "PYRAMID PANIC"
;
const unsigned char levelNameOffset[29] PROGMEM = {0,10,24,36,48,63,71,78,87,99,114,126,139,151,164,176,191,201,209,222,235,248,259,269,284,295,307,322,333};
const unsigned char levelNameX[29] PROGMEM = {10,8,9,9,8,11,12,11,9,8,9,9,9,9,9,8,10,11,9,9,9,10,10,8,10,9,8,10,8};
#endif
