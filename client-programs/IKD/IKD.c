/** \file   IKD.c
 *  \brief  A Uzebox remake of the tank game in Atari's Combat.
 *  \author Dan MacDonald
 *          BIG thanks to D3thAdd3r for his fantastic C64 Commando theme rendition!
 *          Score drawing code borrowed from Bradley Boccuzzi's Uzebox port of Pong.
 *  \date   2024
 */


#include <avr/io.h>
#include <avr/pgmspace.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <uzebox.h>

#include "data/patches.inc"
#include "data/tileset.inc"
#include "data/music-compressed.inc"
#include "network/ikd_net.h"

int tank1Prev = 0;     // Previous button
int tank1Held = 0;     // buttons that are held right now
int tank1Pressed = 0;  // buttons that were pressed this frame
int tank1Released = 0; // buttons that were released this frame

int tank2Prev = 0;
int tank2Held = 0;
int tank2Pressed = 0;
int tank2Released = 0;

int seed, maze, nextX, nextY = 0;
uint8_t menu_cursor = 0;
bool online_mode = false;
uint32_t ikd_rng = 0x12345678UL;
uint8_t hyperPrev = 0;
uint8_t lobby_ready[2] = {0, 0};
uint8_t lobby_prev[2] = {0, 0};

float angles[] = {0,   23,  45,  68,  90,  113, 135, 158,
                  180, 203, 225, 248, 270, 293, 315, 338};

#define WALL_TILE       0x64

const char *tank1_sprites[16] = {tank1_000, tank1_023, tank1_045, tank1_068,
                                 tank1_090, tank1_113, tank1_135, tank1_158,
                                 tank1_180, tank1_203, tank1_225, tank1_248,
                                 tank1_270, tank1_293, tank1_315, tank1_338};

const char *tank2_sprites[16] = {tank2_000, tank2_023, tank2_045, tank2_068,
                                 tank2_090, tank2_113, tank2_135, tank2_158,
                                 tank2_180, tank2_203, tank2_225, tank2_248,
                                 tank2_270, tank2_293, tank2_315, tank2_338};

const char *tank1_current_sprite, *tank2_current_sprite;

unsigned char Score[2] = {0, 0};

unsigned char Tens[2] = {0, 0};

const unsigned char menu_opts[6] PROGMEM = {18, 19, 20, 21, 22, 24};

const char *mazes[4] = {maze0, maze1, maze2, maze3};

const char *numbers[10] = {n0, n1, n2, n3, n4, n5, n6, n7, n8, n9};

const char *numbers2[10] = {sc0, sc1, sc2, sc3, sc4, sc5, sc6, sc7, sc8, sc9};

struct bulletStruct {
  float x;
  float y;
  float vX;
  float vY;
  bool active;
  int age;
  int gridX;
  int gridY;
  int top;     // Top edge of current bullet's current grid
  int bottom;
  int left;
  int right;
  int tside;
  int rside;
  int bside;
  int lside;
  int pitch;
};

struct bulletStruct p1_bullet, p2_bullet;

bool bounce = true;

struct tankStruct {
  float top;     // Top corner of the sprite in pixels
  float bottom;
  float left;
  float right;
  float vX;
  float vY;
  int angle;     // Which direction is the tank facing? 0 = up/north, 4 = right/east
  int x;         // Current 8x8 pixel tile horizontal grid position, starting from the left
  int y;         // Vertical tile position, starting from the top of the screen
  bool advance;  // Can the tank move forward in its current location and angle?
};

struct tankStruct p1_tank, p2_tank;

void hyperTanks(void);
void initIKD(void);
void initMaze(void);
void processTrig(void);
void processBullets(void);
void processTank1(int held);
void processTank1Forward(void);
void processTank2(int held);
void processTank2Forward(void);
void processScore(void);
void cuzeboxCOut(char str[]);
void cuzeboxHOut(int num);
void wallTankCollision(int tankN, int tankX, int tankY, int tankAngle);
void drawMainMenu(void);
void processMainMenu(void);
int wallCheck(int gridX, int gridY, int side);
static void hideAllSprites(void);
static void drawStatusLines(uint8_t y, const char *text);
static void runNetConnect(void);
static void runNetLobby(void);
static void runNetVersus(void);
static void runNetError(void);

// cuzeboxCOut() is used to print debug strings to the cuzebox console.
void cuzeboxCOut(char str[]) {
  for (int i = 0; str[i] != '\0'; i++) {
        _SFR_IO8(0X1a)=str[i];
  }
  _SFR_IO8(0X1a)='\n'; // Add newline after last character
}

// cuzeboxHOut() is used to print a hex value to the cuzebox console.
// eg cuzeboxHOut(GetTile(2,8));
void cuzeboxHOut(int num) {
  _SFR_IO8(25)=num;
  _SFR_IO8(0X1a)='\n'; // Add newline
}

static uint16_t ikd_rand(void) {
  uint32_t x = ikd_rng;
  if (!x) x = 0x12345678UL;
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  ikd_rng = x;
  return (uint16_t)(x & 0x7fffu);
}

static uint8_t readLocalOnlinePad(void) {
  uint16_t p = ReadJoypad(0);
  uint8_t out = 0;
  if (p & BTN_LEFT)  out |= IKD_PAD_LEFT;
  if (p & BTN_RIGHT) out |= IKD_PAD_RIGHT;
  if (p & BTN_UP)    out |= IKD_PAD_UP;
  if (p & BTN_DOWN)  out |= IKD_PAD_DOWN;
  if (p & BTN_A)     out |= IKD_PAD_A;
  if (p & BTN_B)     out |= IKD_PAD_B;
  if (p & BTN_START) out |= IKD_PAD_START;
  if (!IsRunningInEmulator() && IsPowerSwitchPressed()) out |= IKD_PAD_HYPER;
  return out;
}

static int unpackOnlinePad(uint8_t pad) {
  int out = 0;
  if (pad & IKD_PAD_LEFT)  out |= BTN_LEFT;
  if (pad & IKD_PAD_RIGHT) out |= BTN_RIGHT;
  if (pad & IKD_PAD_UP)    out |= BTN_UP;
  if (pad & IKD_PAD_DOWN)  out |= BTN_DOWN;
  if (pad & IKD_PAD_A)     out |= BTN_A;
  if (pad & IKD_PAD_B)     out |= BTN_B;
  if (pad & IKD_PAD_START) out |= BTN_START;
  return out;
}

static uint32_t hashBytes(uint32_t h, const void *ptr, uint16_t len) {
  const uint8_t *p = (const uint8_t *)ptr;
  uint16_t a = (uint16_t)(h & 0xffffu);
  uint16_t b = (uint16_t)(h >> 16);
  for (uint16_t i = 0; i < len; ++i) {
    a = (uint16_t)(a + p[i]);
    b = (uint16_t)(b + a);
  }
  return ((uint32_t)b << 16) | a;
}

static uint32_t computeLobbyStateHash(void) {
  uint8_t buf[4];
  buf[0] = (uint8_t)maze;
  buf[1] = bounce ? 1u : 0u;
  buf[2] = lobby_ready[0];
  buf[3] = lobby_ready[1];
  return hashBytes(1UL, buf, sizeof(buf));
}

static uint32_t computeGameStateHash(void) {
  uint32_t h = 1UL;
  h = hashBytes(h, &p1_tank, sizeof(p1_tank));
  h = hashBytes(h, &p2_tank, sizeof(p2_tank));
  h = hashBytes(h, &p1_bullet, sizeof(p1_bullet));
  h = hashBytes(h, &p2_bullet, sizeof(p2_bullet));
  h = hashBytes(h, Score, sizeof(Score));
  h = hashBytes(h, Tens, sizeof(Tens));
  h = hashBytes(h, &ikd_rng, sizeof(ikd_rng));
  uint8_t rules[2] = {(uint8_t)maze, bounce ? 1u : 0u};
  h = hashBytes(h, rules, sizeof(rules));
  return h;
}

static void hideAllSprites(void) {
  for (uint8_t i = 0; i < MAX_SPRITES; ++i) {
    sprites[i].x = OFF_SCREEN;
    sprites[i].y = SCREEN_TILES_V * TILE_HEIGHT;
  }
  /* Let Mode 3 RestoreBackground() clear previous RAM-tile blits before disabling sprites. */
  WaitVsync(1);
  SetSpriteVisibility(false);
}

static void clearTextRow(uint8_t y) {
  for (uint8_t x = 0; x < SCREEN_TILES_H; ++x) {
    SetTile(x, y, 0);
  }
}

static void printRamString(uint8_t x, uint8_t y, const char *s, uint8_t max_chars) {
  for (uint8_t i = 0; i < max_chars && s[i] && (uint8_t)(x + i) < SCREEN_TILES_H; ++i) {
    uint8_t c = (uint8_t)s[i];
    if (c >= 'a' && c <= 'z') c = (uint8_t)(c - 32u);
    if (c < 32u || c > 95u) c = ' ';
    SetTile((uint8_t)(x + i), y, (uint8_t)(c - 32u));
  }
}

static void drawStatusLines(uint8_t y, const char *text) {
  clearTextRow(y);
  clearTextRow((uint8_t)(y + 1u));
  if (!text || !text[0]) return;
  uint8_t row = 0u;
  const char *p = text;
  while (*p && row < 2u) {
    const char *nl = strchr(p, '\n');
    uint8_t len = nl ? (uint8_t)(nl - p) : (uint8_t)strlen(p);
    if (len > 26u) len = 26u;
    uint8_t x = (uint8_t)((SCREEN_TILES_H - len) / 2u);
    printRamString(x, (uint8_t)(y + row), p, len);
    if (!nl) break;
    p = nl + 1;
    row++;
  }
}

typedef enum {MAIN_MENU, GAME, NET_CONNECT, NET_LOBBY, NET_VERSUS, NET_ERROR} state;
state game_state = MAIN_MENU; ///< Tracks current state of the game.

int main() {
  IKDNet_Init();
  while(1)
  {
    if(game_state == GAME)
    {
      // Basic prep work
      initIKD();

      // Reset scores and controller edge latches
      Score[0] = 0;
      Score[1] = 0;
      Tens[0] = 0;
      Tens[1] = 0;
      tank1Prev = 0;
      tank2Prev = 0;
      hyperPrev = 0;

      if (online_mode) {
        ikd_rng = IKDNet_Seed();
        if (!ikd_rng) ikd_rng = 0x1a2b3c4dUL;
      } else {
        ikd_rng = ((uint32_t)GetVsyncCounter() << 16) ^ (uint32_t)seed ^ 0xA5A55A5Au;
        if (!ikd_rng) ikd_rng = 0x12345678UL;
      }

      // Load maze
      initMaze();
      if (online_mode) {
        Print(11, 23, PSTR("UZENET"));
        Print(11, 25, IKDNet_LocalSeat() == 0u ? PSTR("YOU:P1") : PSTR("YOU:P2"));
      }
      // Main loop
      while (game_state == GAME) {
        // wait until the next frame
        WaitVsync(1);
        uint16_t local_raw = ReadJoypad(0);
        if ((local_raw & (BTN_SELECT | BTN_START)) == (BTN_SELECT | BTN_START)) {
          hideAllSprites();
          if (online_mode) {
            IKDNet_Stop();
            online_mode = false;
          }
          tank1Prev = local_raw;
          game_state = MAIN_MENU;
          break;
        }
        if (online_mode) {
          uint8_t p0_pad = 0, p1_pad = 0;
          if (IKDNet_Exchange(readLocalOnlinePad(), &p0_pad, &p1_pad)) {
            processTank1(unpackOnlinePad(p0_pad));
            processTank2(unpackOnlinePad(p1_pad));
            processBullets();
            uint8_t hyperNow = (uint8_t)((p0_pad | p1_pad) & IKD_PAD_HYPER);
            if (hyperNow && !hyperPrev) {
              hyperTanks();
            }
            hyperPrev = hyperNow;
            processScore();
            IKDNet_CompleteStep(computeGameStateHash());
          }
          if (IKDNet_Status() == IKD_NET_ERROR) {
            hideAllSprites();
            game_state = NET_ERROR;
            break;
          }
        } else {
          seed++;
          processTank1(local_raw);
          processTank2(ReadJoypad(1));
          processBullets();
          processScore();
          if(!IsRunningInEmulator() && IsPowerSwitchPressed())
          {
            hyperTanks();
          }
        }
      }
    }
    if(game_state == NET_CONNECT)
    {
      runNetConnect();
    }
    if(game_state == NET_LOBBY)
    {
      runNetLobby();
    }
    if(game_state == NET_VERSUS)
    {
      runNetVersus();
    }
    if(game_state == NET_ERROR)
    {
      runNetError();
    }
    if(game_state == MAIN_MENU)
    {
      // Menu code here
      hideAllSprites();
      initIKD();
      if(!IsSongPlaying()){
        StartSong(commando);
      }
      drawMainMenu();
      tank1Prev = ReadJoypad(0);
    }
    while(game_state == MAIN_MENU)
    {
      WaitVsync(1);
      seed++;
      processMainMenu();
    }
    if (game_state == GAME) {
      if (!online_mode) {
        StopSong();
        FadeOut(1,1);
        FadeIn(3,0);
        while(GetMasterVolume() > 16){
          SetMasterVolume(GetMasterVolume()-16);
          WaitVsync(1);
        }
      }
      StopSong();
      SetMasterVolume(IKD_MASTER_VOL);
    }
  }
}

void initIKD(void) {
  InitMusicPlayer(patches);
  SetMasterVolume(IKD_MASTER_VOL);
  SetSpritesTileTable(tileset);
  SetTileTable(tileset); // Tile set to use for ClearVram()
  SetFontTilesIndex(0);
  ClearVram();           // fill entire screen with first tile in the tileset
}

void processTank1(int held) {
  MoveSprite(0, p1_tank.left, p1_tank.top, 1, 1); // position tank 1 sprite
  tank1Held = held;
  tank1Pressed = tank1Held & (tank1Held ^ tank1Prev);

  if (tank1Pressed & BTN_RIGHT) {
    p1_tank.angle++; // move forward to next animation frame
    if (p1_tank.angle == 16) {
      p1_tank.angle = 0;
    }
    tank1_current_sprite = tank1_sprites[p1_tank.angle];
    processTrig();
    MapSprite2(0, tank1_current_sprite, 0);
    wallTankCollision(0,p1_tank.x,p1_tank.y,p1_tank.angle);
  }
  if (tank1Pressed & BTN_LEFT) {
    if (p1_tank.angle == 0) {
      p1_tank.angle = 15;
    } else {
      p1_tank.angle--; // move back to previous animation frame
    }
    tank1_current_sprite = tank1_sprites[p1_tank.angle];
    processTrig();
    MapSprite2(0, tank1_current_sprite, 0);
    wallTankCollision(0,p1_tank.x,p1_tank.y,p1_tank.angle);
  }
  if (tank1Pressed & BTN_A) {
    if (p1_bullet.active == false) {
      p1_bullet.age = 0;
      p1_bullet.x = p1_tank.left;
      p1_bullet.y = p1_tank.top;
      p1_bullet.vX = p1_tank.vX;
      p1_bullet.vY = p1_tank.vY;
      p1_bullet.active = true;
      p1_bullet.pitch = 75;
      MapSprite2(1, bullet, 0); // map bullet
      MoveSprite(1, p1_bullet.x, p1_bullet.y, 1, 1);
      TriggerFx(SFX_FIRE, 0xFF, true);
    }
  }
  if (tank1Held & BTN_UP) {
    if (p1_tank.advance == true) {
      processTank1Forward();
    }
  }
  if (tank1Held & BTN_B) {
    if (p1_tank.advance == true) {
      processTank1Forward();
    }
  }
  tank1Prev = tank1Held;
}

void processTank2(int held) {
  MoveSprite(2, p2_tank.left, p2_tank.top, 1, 1); // position tank 2 sprite
  tank2Held = held;
  tank2Pressed = tank2Held & (tank2Held ^ tank2Prev);

  if (tank2Pressed & BTN_RIGHT) {
    p2_tank.angle++; // move forward to next animation frame
    if (p2_tank.angle == 16) {
      p2_tank.angle = 0;
    }
    tank2_current_sprite = tank2_sprites[p2_tank.angle];
    processTrig();
    MapSprite2(2, tank2_current_sprite, 0);
    wallTankCollision(1,p2_tank.x,p2_tank.y,p2_tank.angle);
  }
  if (tank2Pressed & BTN_LEFT) {
    if (p2_tank.angle == 0) {
      p2_tank.angle = 15;
    } else {
      p2_tank.angle--; // move back to previous animation frame
    }
    tank2_current_sprite = tank2_sprites[p2_tank.angle];
    processTrig();
    MapSprite2(2, tank2_current_sprite, 0);
    wallTankCollision(1,p2_tank.x,p2_tank.y,p2_tank.angle);
  }
  if (tank2Pressed & BTN_A) {
    if (p2_bullet.active == false) {
      p2_bullet.age = 0;
      p2_bullet.x = p2_tank.left;
      p2_bullet.y = p2_tank.top;
      p2_bullet.vX = p2_tank.vX;
      p2_bullet.vY = p2_tank.vY;
      p2_bullet.active = true;
      p2_bullet.pitch = 75;
      MapSprite2(3, bullet, 0); // map bullet
      MoveSprite(3, p2_bullet.x, p2_bullet.y, 1, 1);
      TriggerFx(SFX_FIRE, 0xFF, true);
    }
  }
  if (tank2Held & BTN_UP) {
    if (p2_tank.advance == true) {
      processTank2Forward();
    }
  }
  if (tank2Held & BTN_B) {
    if (p2_tank.advance == true) {
      processTank2Forward();
    }
  }
  tank2Prev = tank2Held;
}

void processBullets(void) {
  if (p1_bullet.active == true && p1_bullet.age < 60) {
    p1_bullet.age++;
    p1_bullet.x += p1_bullet.vX * 3;
    p1_bullet.y += p1_bullet.vY * 3;
    p1_bullet.gridX = p1_bullet.x / 8;
    p1_bullet.gridY = p1_bullet.y / 8;
    p1_bullet.top = p1_bullet.gridY * 8;
    p1_bullet.bottom = p1_bullet.top + 8;
    p1_bullet.left = p1_bullet.gridX * 8;
    p1_bullet.right = p1_bullet.left + 8;
    p1_bullet.tside = wallCheck(p1_bullet.gridX, p1_bullet.gridY,0);
    p1_bullet.rside = wallCheck(p1_bullet.gridX, p1_bullet.gridY,1);
    p1_bullet.bside = wallCheck(p1_bullet.gridX, p1_bullet.gridY,2);
    p1_bullet.lside = wallCheck(p1_bullet.gridX, p1_bullet.gridY,3);
    MoveSprite(1, p1_bullet.x, p1_bullet.y, 1, 1);
    if (p1_bullet.x >= p2_tank.left && p1_bullet.x <= p2_tank.right &&
        p1_bullet.y >= p2_tank.top && p1_bullet.y <= p2_tank.bottom) {
      p1_bullet.active = false;
      MapSprite2(1, blank, 0);
      TriggerFx(SFX_EXPLODE, 0xFF, true);
      Score[0]++;
      if (Score[0] > 9) {
          Tens[0]++;
          Score[0] = 0;
      }

      p2_tank.x = ikd_rand() % 27;
      p2_tank.y = ikd_rand() % 21;
      // This loop stops the tank respawning on a wall
      while (GetTile(p2_tank.x, p2_tank.y) == WALL_TILE) {
        p2_tank.x = ikd_rand() % 27;
        p2_tank.y = ikd_rand() % 21;
      }
      p2_tank.left = p2_tank.x * 8;
      p2_tank.top = p2_tank.y * 8;
      p2_tank.right = p2_tank.left + 8;
      p2_tank.bottom = p2_tank.top + 8;
      p2_tank.angle = ikd_rand() % 15;
      tank2_current_sprite = tank2_sprites[p2_tank.angle];
      processTrig();
      MapSprite2(2, tank2_current_sprite, 0);
      wallTankCollision(1, p2_tank.x, p2_tank.y, p2_tank.angle);
      p2_bullet.active = false;
      p2_bullet.age = 0;
    }
    else if (p1_bullet.y <= 8 || p1_bullet.y >= 168) {
        if (bounce == true) {
          p1_bullet.vY = p1_bullet.vY * -1;
          TriggerNote(2, 38, p1_bullet.pitch, 127);
          p1_bullet.pitch++;
        }
        else {
          p1_bullet.active = false;
          MapSprite2(1, blank, 0);
        }
    }
    else if (p1_bullet.x >= (p1_bullet.right - 2)) {
      if (p1_bullet.rside == 1) {
        if (bounce == true) {
          p1_bullet.vX = p1_bullet.vX * -1;
          TriggerNote(2, 38, p1_bullet.pitch, 127);
          p1_bullet.pitch++;
        }
        else {
          p1_bullet.active = false;
          MapSprite2(1, blank, 0);
        }
      }
    }
    else if (p1_bullet.x <= (p1_bullet.left + 2)) {
      if (p1_bullet.lside == 1) {
        if (bounce == true) {
          p1_bullet.vX = p1_bullet.vX * -1;
          TriggerNote(2, 38, p1_bullet.pitch, 127);
          p1_bullet.pitch++;
        }
        else {
          p1_bullet.active = false;
          MapSprite2(1, blank, 0);
        }
      }
    }
    else if (p1_bullet.y <= (p1_bullet.top + 2)) {
      if (p1_bullet.tside == 1) {
        if (bounce == true) {
          p1_bullet.vY = p1_bullet.vY * -1;
          TriggerNote(2, 38, p1_bullet.pitch, 127);
          p1_bullet.pitch++;
        }
        else {
          p1_bullet.active = false;
          MapSprite2(1, blank, 0);
        }
      }
    }
    else if (p1_bullet.y >= (p1_bullet.bottom - 2)) {
      if (p1_bullet.bside == 1) {
        if (bounce == true) {
          p1_bullet.vY = p1_bullet.vY * -1;
          TriggerNote(2, 38, p1_bullet.pitch, 127);
          p1_bullet.pitch++;
        }
        else {
          p1_bullet.active = false;
          MapSprite2(1, blank, 0);
        }
      }
    }
  } else {
    p1_bullet.active = false;
    MapSprite2(1, blank, 0);
  }

  if (p2_bullet.active == true && p2_bullet.age < 60) {
    p2_bullet.age++;
    p2_bullet.x += p2_bullet.vX * 3;
    p2_bullet.y += p2_bullet.vY * 3;
    p2_bullet.gridX = p2_bullet.x / 8;
    p2_bullet.gridY = p2_bullet.y / 8;
    p2_bullet.top = p2_bullet.gridY * 8;
    p2_bullet.bottom = p2_bullet.top + 8;
    p2_bullet.left = p2_bullet.gridX * 8;
    p2_bullet.right = p2_bullet.left + 8;
    p2_bullet.tside = wallCheck(p2_bullet.gridX, p2_bullet.gridY,0);
    p2_bullet.rside = wallCheck(p2_bullet.gridX, p2_bullet.gridY,1);
    p2_bullet.bside = wallCheck(p2_bullet.gridX, p2_bullet.gridY,2);
    p2_bullet.lside = wallCheck(p2_bullet.gridX, p2_bullet.gridY,3);
    MoveSprite(3, p2_bullet.x, p2_bullet.y, 1, 1);
    if (p2_bullet.x >= p1_tank.left && p2_bullet.x <= p1_tank.right &&
        p2_bullet.y >= p1_tank.top && p2_bullet.y <= p1_tank.bottom) {
      p2_bullet.active = false;
      MapSprite2(3, blank, 0);
      TriggerFx(SFX_EXPLODE, 0xFF, true);
      Score[1]++;
      if (Score[1] > 9) {
          Tens[1]++;
          Score[1] = 0;
      }

      p1_tank.x = ikd_rand() % 27;
      p1_tank.y = ikd_rand() % 21;
      while (GetTile(p1_tank.x, p1_tank.y) == WALL_TILE) {
        p1_tank.x = ikd_rand() % 27;
        p1_tank.y = ikd_rand() % 21;
      }
      p1_tank.left = p1_tank.x * 8;
      p1_tank.top = p1_tank.y * 8;
      p1_tank.right = p1_tank.left + 8;
      p1_tank.bottom = p1_tank.top + 8;
      p1_tank.angle = ikd_rand() % 15;
      tank1_current_sprite = tank1_sprites[p1_tank.angle];
      processTrig();
      MapSprite2(0, tank1_current_sprite, 0);
      wallTankCollision(0, p1_tank.x, p1_tank.y, p1_tank.angle);
      p1_bullet.active = false;
      p1_bullet.age = 0;
    }
    else if (p2_bullet.y <= 8 || p2_bullet.y >= 168) {
        if (bounce == true) {
          p2_bullet.vY = p2_bullet.vY * -1;
          TriggerNote(2, 38, p2_bullet.pitch, 127);
          p2_bullet.pitch++;
        }
        else {
          p2_bullet.active = false;
          MapSprite2(3, blank, 0);
        }
    }
    else if (p2_bullet.x >= (p2_bullet.right - 2)) {
      if (p2_bullet.rside == 1) {
        if (bounce == true) {
          p2_bullet.vX = p2_bullet.vX * -1;
          TriggerNote(2, 38, p2_bullet.pitch, 127);
          p2_bullet.pitch++;
        }
        else {
          p2_bullet.active = false;
          MapSprite2(3, blank, 0);
        }
      }
    }
    else if (p2_bullet.x <= (p2_bullet.left + 2)) {
      if (p2_bullet.lside == 1) {
        if (bounce == true) {
          p2_bullet.vX = p2_bullet.vX * -1;
          TriggerNote(2, 38, p2_bullet.pitch, 127);
          p2_bullet.pitch++;
        }
        else {
          p2_bullet.active = false;
          MapSprite2(3, blank, 0);
        }
      }
    }
    else if (p2_bullet.y <= (p2_bullet.top + 2)) {
      if (p2_bullet.tside == 1) {
        if (bounce == true) {
          p2_bullet.vY = p2_bullet.vY * -1;
          TriggerNote(2, 38, p2_bullet.pitch, 127);
          p2_bullet.pitch++;
        }
        else {
          p2_bullet.active = false;
          MapSprite2(3, blank, 0);
        }
      }
    }
    else if (p2_bullet.y >= (p2_bullet.bottom - 2)) {
      if (p2_bullet.bside == 1) {
        if (bounce == true) {
          p2_bullet.vY = p2_bullet.vY * -1;
          TriggerNote(2, 38, p2_bullet.pitch, 127);
          p2_bullet.pitch++;
        }
        else {
          p2_bullet.active = false;
          MapSprite2(3, blank, 0);
        }
      }
    }
  } else {
    p2_bullet.active = false;
    MapSprite2(3, blank, 0);
  }
}

void processTrig(void) {
  p1_tank.vX = sin(2 * M_PI * (angles[p1_tank.angle] / 360));
  p1_tank.vY = -cos(2 * M_PI * (angles[p1_tank.angle] / 360));
  p2_tank.vX = sin(2 * M_PI * (angles[p2_tank.angle] / 360));
  p2_tank.vY = -cos(2 * M_PI * (angles[p2_tank.angle] / 360));
}

void processScore(void) {
  DrawMapRLE(6, 22, (numbers[Score[0]]));
  DrawMapRLE(18, 22, (numbers2[Score[1]]));
  PrintHexInt(1,24,(Tens[0]));
  PrintHexInt(23,24,(Tens[1]));
}

void processTank1Forward(void) {
  p1_tank.left += p1_tank.vX / 2;
  p1_tank.top += p1_tank.vY / 2;
  p1_tank.right = p1_tank.left + 8;
  p1_tank.bottom = p1_tank.top + 8;
  MoveSprite(0, p1_tank.left, p1_tank.top, 1, 1);
  // Update tanks position on the tile grid
  p1_tank.x = p1_tank.left / 8;
  p1_tank.y = p1_tank.top / 8;
  wallTankCollision(0,p1_tank.x,p1_tank.y,p1_tank.angle);
  TriggerNote(2, 2, 20, 127);
}

void processTank2Forward(void) {
  p2_tank.left += p2_tank.vX / 2;
  p2_tank.top += p2_tank.vY / 2;
  p2_tank.right = p2_tank.left + 8;
  p2_tank.bottom = p2_tank.top + 8;
  MoveSprite(2, p2_tank.left, p2_tank.top, 1, 1);
  // Update tank 2's position on the tile grid
  p2_tank.x = p2_tank.left / 8;
  p2_tank.y = p2_tank.top / 8;
  wallTankCollision(1,p2_tank.x,p2_tank.y,p2_tank.angle);
  TriggerNote(1, 2, 20, 127);
}

void initMaze(void) {
  memset(&p1_tank, 0, sizeof(p1_tank));
  memset(&p2_tank, 0, sizeof(p2_tank));
  memset(&p1_bullet, 0, sizeof(p1_bullet));
  memset(&p2_bullet, 0, sizeof(p2_bullet));

  DrawMapRLE(0, 0, mazes[maze & 3]);
  SetSpriteVisibility(true);

  MapSprite2(0, tank1_090, 0); // setup tank 1 for drawing
  p1_tank.left = 8;            // set tank to the left
  p1_tank.top = 80;            // center tank vertically
  p1_tank.right = 16;
  p1_tank.bottom = 88;
  p1_tank.angle = 4;           // face right
  p1_tank.x = 1;
  p1_tank.y = 10;
  p1_tank.vX = 1;
  p1_tank.vY = 0;
  p1_tank.advance = true;
  p1_bullet.vX = 1;
  p1_bullet.vY = 0;
  p1_bullet.active = false;
  p1_bullet.age = 0;
  p1_bullet.gridX = 1;
  p1_bullet.gridY = 10;
  p1_bullet.top = 8;
  p1_bullet.bottom = 16;
  p1_bullet.left = 8;
  p1_bullet.right = 16;
  p1_bullet.tside = wallCheck(p1_bullet.gridX, p1_bullet.gridY,0);
  p1_bullet.bside = wallCheck(p1_bullet.gridX, p1_bullet.gridY,2);
  p1_bullet.lside = wallCheck(p1_bullet.gridX, p1_bullet.gridY,3);
  p1_bullet.rside = wallCheck(p1_bullet.gridX, p1_bullet.gridY,1);

  MapSprite2(2, tank2_270, 0); // setup tank 2 for drawing
  p2_tank.left = 208;          // set tank to the right
  p2_tank.top = 80;            // center tank vertically
  p2_tank.right = 216;
  p2_tank.bottom = 88;
  p2_tank.angle = 12;          // face left
  p2_tank.x = 26;
  p2_tank.y = 10;
  p2_tank.vX = -1;
  p2_tank.vY = 0;
  p2_tank.advance = true;
  p2_bullet.vX = -1;
  p2_bullet.vY = 0;
  p2_bullet.active = false;
  p2_bullet.age = 0;
  p2_bullet.gridX = 25;
  p2_bullet.gridY = 10;
  p2_bullet.top = p2_bullet.gridY * 8;
  p2_bullet.bottom = p2_bullet.top + 8;
  p2_bullet.left = p2_bullet.gridX * 8;
  p2_bullet.right = p2_bullet.left + 8;
  p2_bullet.tside = wallCheck(p2_bullet.gridX, p2_bullet.gridY,0);
  p2_bullet.rside = wallCheck(p2_bullet.gridX, p2_bullet.gridY,1);
  p2_bullet.bside = wallCheck(p2_bullet.gridX, p2_bullet.gridY,2);
  p2_bullet.lside = wallCheck(p2_bullet.gridX, p2_bullet.gridY,3);

  MapSprite2(1, blank, 0);
  MapSprite2(3, blank, 0);
  MoveSprite(0, p1_tank.left, p1_tank.top, 1, 1);
  MoveSprite(2, p2_tank.left, p2_tank.top, 1, 1);
}

static const char str_title[] PROGMEM = "A TRIBUTE TO ATARI'S COMBAT";
static const char str_uzenet_online[] PROGMEM = "UZENET ONLINE";
static const char str_maze0[] PROGMEM = "NO MAZE";
static const char str_maze1[] PROGMEM = "MAZE #1";
static const char str_maze2[] PROGMEM = "MAZE #2";
static const char str_maze3[] PROGMEM = "MAZE #3";
static const char str_bounce_on[] PROGMEM = "BOUNCE ON";
static const char str_bounce_off[] PROGMEM = "BOUNCE OFF";
static const char str_p1_red[] PROGMEM = "P1 RED";
static const char str_p2_blue[] PROGMEM = "P2 BLUE";
static const char str_p1_red_you[] PROGMEM = "P1 RED (YOU)";
static const char str_p2_blue_you[] PROGMEM = "P2 BLUE (YOU)";
static const char str_ready[] PROGMEM = "READY";
static const char str_wait[] PROGMEM = "WAIT ";

void drawMainMenu()
{
  ClearVram();
  Print(2,0,str_title);
  Print(13,2,PSTR("V1.2"));
  DrawMapRLE(8,4,title_map);
  Print(7,15,PSTR("BY DAN MACDONALD"));
  Print(10,18,str_maze0);
  Print(10,19,str_maze1);
  Print(10,20,str_maze2);
  Print(10,21,str_maze3);

  if (bounce == true) {
    Print(10,22,str_bounce_on);
  }
  else {
    Print(10,22,str_bounce_off);
  }
  Print(10,24,str_uzenet_online);
  SetTile(7,pgm_read_byte(&menu_opts[menu_cursor]),101);
}

void processMainMenu()
{
  tank1Held = ReadJoypad(0); // read in our player one joypad input
  tank1Pressed = tank1Held & (tank1Held ^ tank1Prev);
  if (tank1Pressed) {
    if (tank1Pressed & BTN_DOWN) {
      menu_cursor++;
      TriggerNote(1, 38, 75, 127);
      if (menu_cursor > 5u) {
        menu_cursor = 0u;
      }
      drawMainMenu();
    }
    if (tank1Pressed & BTN_UP) {
      if (menu_cursor == 0u) {
        menu_cursor = 5u;
      } else {
        menu_cursor--;
      }
      TriggerNote(1, 38, 75, 127);
      drawMainMenu();
    }
    if (tank1Pressed & (BTN_LEFT | BTN_RIGHT)) {
      if (menu_cursor == 4u) {
        bounce = !bounce;
        TriggerNote(1, 38, 75, 127);
        drawMainMenu();
      }
    }
    if (tank1Pressed & (BTN_START | BTN_A)) {
      if (menu_cursor <= 3u) {
        maze = (int)menu_cursor;
        online_mode = false;
        game_state = GAME;
      } else if (menu_cursor == 4u) {
        bounce = !bounce;
        TriggerNote(1, 38, 75, 127);
        drawMainMenu();
      } else if (menu_cursor == 5u) {
        online_mode = true;
        game_state = NET_CONNECT;
      }
    }
  }
  tank1Prev = tank1Held;
}

static void runNetConnect(void) {
  hideAllSprites();
  ClearVram();
  Print(2, 0, str_title);
  DrawMapRLE(8, 4, title_map);
  Print(8, 15, str_uzenet_online);
  Print(4, 23, PSTR("PRESS SELECT TO CANCEL"));

  char last_shown[48];
  last_shown[0] = '\0';
  drawStatusLines(18, "CONNECTING TO UZENET...");

  IKDNet_Start();
  uint16_t prev = ReadJoypad(0);

  while (game_state == NET_CONNECT) {
    WaitVsync(1);
    uint16_t frame_start = GetVsyncCounter();
    IKDNet_Poll();
    /* Pump any remaining bytes at 9600/115200 bps during connect without waiting full frames. */
    uint8_t spins = 0u;
    while (IKDNet_Status() == IKD_NET_CONNECTING &&
           GetVsyncCounter() == frame_start && spins++ < 8u) {
      IKDNet_Poll();
    }

    const char *st = IKDNet_StatusText();
    if (st && strcmp(st, last_shown) != 0) {
      strncpy(last_shown, st, sizeof(last_shown) - 1u);
      last_shown[sizeof(last_shown) - 1u] = '\0';
      drawStatusLines(18, last_shown);
    }

    uint16_t held = ReadJoypad(0);
    uint16_t pressed = held & (held ^ prev);
    prev = held;
    if (pressed & BTN_SELECT) {
      IKDNet_Stop();
      online_mode = false;
      game_state = MAIN_MENU;
      return;
    }

    uint8_t ns = IKDNet_Status();
    if (ns == IKD_NET_READY) {
      game_state = NET_LOBBY;
      return;
    }
    if (ns == IKD_NET_ERROR) {
      game_state = NET_ERROR;
      return;
    }
  }
}

static void drawNetLobby(void) {
  ClearVram();
  Print(5, 2, PSTR("UZENET ONLINE LOBBY"));

  Print(2, 5, PSTR("P1 RED :"));
  printRamString(11, 5, IKDNet_PlayerName(0), 16);

  Print(2, 7, PSTR("P2 BLUE:"));
  printRamString(11, 7, IKDNet_PlayerName(1), 16);

  Print(2, 10, PSTR("YOU ARE:"));
  Print(11, 10, IKDNet_LocalSeat() == 0u ? str_p1_red : str_p2_blue);

  Print(2, 13, PSTR("MAZE   :"));
  if (maze == 0) Print(11, 13, str_maze0);
  else if (maze == 1) Print(11, 13, str_maze1);
  else if (maze == 2) Print(11, 13, str_maze2);
  else Print(11, 13, str_maze3);

  Print(2, 14, PSTR("BOUNCE :"));
  Print(11, 14, bounce ? PSTR("ON") : PSTR("OFF"));

  Print(2, 17, PSTR("P1:"));
  Print(6, 17, lobby_ready[0] ? str_ready : str_wait);
  Print(16, 17, PSTR("P2:"));
  Print(20, 17, lobby_ready[1] ? str_ready : str_wait);

  Print(2, 21, PSTR("P1 D-PAD: SET RULES"));
  Print(2, 22, PSTR("A/START : READY"));
  Print(2, 24, PSTR("SELECT  : LEAVE MATCH"));
}

static void runNetLobby(void) {
  hideAllSprites();
  /* Canonical identical initial lobby rules on both consoles. */
  maze = 0;
  bounce = true;
  lobby_ready[0] = 0;
  lobby_ready[1] = 0;
  lobby_prev[0] = 0;
  lobby_prev[1] = 0;
  drawNetLobby();

  uint16_t local_prev = ReadJoypad(0);

  while (game_state == NET_LOBBY) {
    WaitVsync(1);
    uint16_t local_held = ReadJoypad(0);
    uint16_t local_pressed = local_held & (local_held ^ local_prev);
    local_prev = local_held;
    if (local_pressed & BTN_SELECT) {
      IKDNet_Stop();
      online_mode = false;
      game_state = MAIN_MENU;
      return;
    }

    uint8_t p0_pad = 0, p1_pad = 0;
    if (IKDNet_Exchange(readLocalOnlinePad(), &p0_pad, &p1_pad)) {
      uint8_t p0_pressed = (uint8_t)(p0_pad & (p0_pad ^ lobby_prev[0]));
      uint8_t p1_pressed = (uint8_t)(p1_pad & (p1_pad ^ lobby_prev[1]));
      lobby_prev[0] = p0_pad;
      lobby_prev[1] = p1_pad;

      bool dirty = false;
      if (p0_pressed & IKD_PAD_DOWN) {
        maze = (maze + 1) & 3;
        lobby_ready[0] = lobby_ready[1] = 0;
        TriggerNote(1, 38, 75, 127);
        dirty = true;
      }
      if (p0_pressed & IKD_PAD_UP) {
        maze = (maze + 3) & 3;
        lobby_ready[0] = lobby_ready[1] = 0;
        TriggerNote(1, 38, 75, 127);
        dirty = true;
      }
      if (p0_pressed & (IKD_PAD_LEFT | IKD_PAD_RIGHT)) {
        bounce = !bounce;
        lobby_ready[0] = lobby_ready[1] = 0;
        TriggerNote(1, 38, 75, 127);
        dirty = true;
      }
      if (p0_pressed & (IKD_PAD_A | IKD_PAD_START)) {
        lobby_ready[0] ^= 1u;
        TriggerNote(1, 38, 82, 127);
        dirty = true;
      }
      if (p1_pressed & (IKD_PAD_A | IKD_PAD_START)) {
        lobby_ready[1] ^= 1u;
        TriggerNote(1, 38, 82, 127);
        dirty = true;
      }

      if (dirty) drawNetLobby();
      IKDNet_CompleteStep(computeLobbyStateHash());

      if (lobby_ready[0] && lobby_ready[1]) {
        game_state = NET_VERSUS;
        return;
      }
    }

    if (IKDNet_Status() == IKD_NET_ERROR) {
      game_state = NET_ERROR;
      return;
    }
  }
}

static void printCenteredName(uint8_t y, const char *name) {
  uint8_t len = (uint8_t)strlen(name);
  if (len > 16u) len = 16u;
  uint8_t x = (uint8_t)((SCREEN_TILES_H - len) / 2u);
  printRamString(x, y, name, len);
}

static void runNetVersus(void) {
  hideAllSprites();
  ClearVram();

  for (uint8_t x = 1u; x < SCREEN_TILES_H - 1u; ++x) {
    SetTile(x, 1u, WALL_TILE);
    SetTile(x, 25u, WALL_TILE);
  }

  Print(8, 3, PSTR("UZENET VERSUS"));

  if (IKDNet_LocalSeat() == 0u) Print(9, 6, str_p1_red_you);
  else Print(12, 6, str_p1_red);
  printCenteredName(8, IKDNet_PlayerName(0));

  Print(12, 12, PSTR("- VS -"));

  printCenteredName(16, IKDNet_PlayerName(1));
  if (IKDNet_LocalSeat() == 1u) Print(8, 18, str_p2_blue_you);
  else Print(11, 18, str_p2_blue);

  if (maze == 0) Print(5, 21, str_maze0);
  else if (maze == 1) Print(5, 21, str_maze1);
  else if (maze == 2) Print(5, 21, str_maze2);
  else Print(5, 21, str_maze3);
  Print(14, 21, bounce ? str_bounce_on : str_bounce_off);

  Print(10, 23, PSTR("GET READY!"));

  /* Show Red & Blue tank sprites facing off beside the player names. */
  SetSpriteVisibility(true);
  MapSprite2(0, tank1_090, 0);
  MoveSprite(0, 24, 64, 1, 1);
  MapSprite2(2, tank2_270, 0);
  MoveSprite(2, 208, 128, 1, 1);
  TriggerNote(1, 38, 84, 127);

  /* Hold the Versus card for 120 synchronized lockstep ticks (~2 seconds) so
   * both consoles enter the arena on the exact same frame. */
  uint8_t ticks = 0u;
  while (game_state == NET_VERSUS) {
    WaitVsync(1);
    uint16_t local_raw = ReadJoypad(0);
    if ((local_raw & (BTN_SELECT | BTN_START)) == (BTN_SELECT | BTN_START)) {
      hideAllSprites();
      IKDNet_Stop();
      online_mode = false;
      tank1Prev = local_raw;
      game_state = MAIN_MENU;
      return;
    }

    uint8_t p0_pad = 0, p1_pad = 0;
    if (IKDNet_Exchange(readLocalOnlinePad(), &p0_pad, &p1_pad)) {
      ticks++;
      IKDNet_CompleteStep(computeLobbyStateHash() ^ (uint32_t)ticks);
      if (ticks >= 120u) {
        hideAllSprites();
        game_state = GAME;
        return;
      }
    }

    if (IKDNet_Status() == IKD_NET_ERROR) {
      hideAllSprites();
      game_state = NET_ERROR;
      return;
    }
  }
}

static void runNetError(void) {
  hideAllSprites();
  ClearVram();
  StopSong();
  Print(5, 5, PSTR("UZENET DISCONNECTED"));

  const char *st = IKDNet_StatusText();
  if (st && st[0]) {
    drawStatusLines(10, st);
  } else {
    Print(8, 10, PSTR("NETWORK ERR "));
    PrintHexByte(20, 10, IKDNet_Error());
  }
  Print(6, 17, PSTR("PRESS ANY BUTTON"));

  /* Wait for release, then wait for a fresh press to return cleanly. */
  while (ReadJoypad(0) != 0) {
    WaitVsync(1);
  }
  while (ReadJoypad(0) == 0) {
    WaitVsync(1);
  }
  IKDNet_Stop();
  online_mode = false;
  game_state = MAIN_MENU;
}

// To implement bouncy bullets, we need a quick and easy way to check if a
// tile next to the current one contains a wall tile, hence wallCheck():

int wallCheck(int gridX, int gridY, int side) {
  if (side == 0) {    // Check the grid location above for a wall tile
    if (gridY <= 0) {
      return 0;
    }
    else if (GetTile(gridX, (gridY - 1)) == WALL_TILE) {
      return 1;
    }
    else {
      return 0;
    }
  }
  else if (side == 1) {   // Check grid to the right for a wall tile
    if (gridX >= 28) {
      return 0;
    }
    else if (GetTile((gridX + 1), gridY) == WALL_TILE) {
      return 1;
    }
    else {
      return 0;
    }
  }
  else if (side == 2) {   // Check grid location below for a wall tile
    if (gridY >= 22) {
      return 0;
    }
    else if (GetTile(gridX, (gridY + 1)) == WALL_TILE) {
      return 1;
    }
    else {
      return 0;
    }
  }
  else if (side == 3) {   // Check grid to the left for a wall tile
    if (gridX <= 0) {
      return 0;
    }
    else if (GetTile((gridX - 1), gridY) == WALL_TILE) {
      return 1;
    }
    else {
      return 0;
    }
  }
  else {
    return 0;
  }
}

void wallTankCollision(int tankN, int tankX, int tankY, int tankAngle) {

  // Calculate the next position based on the tank's angle
  if (tankAngle == 0) {
    nextX = tankX;
    nextY = tankY;
  } else if (tankAngle == 1 || tankAngle == 2 || tankAngle == 3) {
    nextX = tankX + 1;
    nextY = tankY - 1;
  } else if (tankAngle == 4) {
    nextX = tankX + 1;
    nextY = tankY;
  } else if (tankAngle == 5 || tankAngle == 6 || tankAngle == 7) {
    nextX = tankX + 1;
    nextY = tankY + 1;
  } else if (tankAngle == 8) {
    nextX = tankX;
    nextY = tankY + 1;
  } else if (tankAngle == 9 || tankAngle == 10 || tankAngle == 11) {
    nextX = tankX - 1;
    nextY = tankY + 1;
  } else if (tankAngle == 12) {
    nextX = tankX;
    nextY = tankY;
  } else if (tankAngle == 13 || tankAngle == 14 || tankAngle == 15) {
    nextX = tankX - 1;
    nextY = tankY - 1;
  }

  // Check if the next tank position is occupied by a wall
  if (GetTile(nextX, nextY) == WALL_TILE) {
    if (tankN == 0) {
      p1_tank.advance = false;
    }
    else if (tankN == 1) {
      p2_tank.advance = false;
    }
  }
  if (GetTile(nextX, nextY) == 0x0) {
    if (tankN == 0) {
      p1_tank.advance = true;
    }
    else if (tankN == 1) {
      p2_tank.advance = true;
    }
  }
}

void hyperTanks(void) {
  //Hyper tank 2
  p2_tank.x = ikd_rand() % 27;
  p2_tank.y = ikd_rand() % 21;
  while (GetTile(p2_tank.x, p2_tank.y) == WALL_TILE) {
    p2_tank.x = ikd_rand() % 27;
    p2_tank.y = ikd_rand() % 21;
  }
  p2_tank.left = p2_tank.x * 8;
  p2_tank.top = p2_tank.y * 8;
  p2_tank.right = p2_tank.left + 8;
  p2_tank.bottom = p2_tank.top + 8;
  p2_tank.angle = ikd_rand() % 15;
  tank2_current_sprite = tank2_sprites[p2_tank.angle];
  processTrig();
  MapSprite2(2, tank2_current_sprite, 0);
  wallTankCollision(1, p2_tank.x, p2_tank.y, p2_tank.angle);
  p2_bullet.active = false;
  p2_bullet.age = 0;

  //Hyper tank 1
  p1_tank.x = ikd_rand() % 27;
  p1_tank.y = ikd_rand() % 21;
  while (GetTile(p1_tank.x, p1_tank.y) == WALL_TILE) {
    p1_tank.x = ikd_rand() % 27;
    p1_tank.y = ikd_rand() % 21;
  }
  p1_tank.left = p1_tank.x * 8;
  p1_tank.top = p1_tank.y * 8;
  p1_tank.right = p1_tank.left + 8;
  p1_tank.bottom = p1_tank.top + 8;
  p1_tank.angle = ikd_rand() % 15;
  tank1_current_sprite = tank1_sprites[p1_tank.angle];
  processTrig();
  MapSprite2(0, tank1_current_sprite, 0);
  wallTankCollision(0, p1_tank.x, p1_tank.y, p1_tank.angle);
  p1_bullet.active = false;
  p1_bullet.age = 0;
}
