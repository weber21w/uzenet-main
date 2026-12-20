#pragma once
#define JUNGLE_NES_WIDTH 3328U
#define JUNGLE_CAMERA_MAX 3072U
#define JUNGLE_COLLISION_STRIDE 52U
static const uint8_t jungle_collision[728] PROGMEM={0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,3,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,63,255,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,5,85,85,85,85,85,85,85,80,0,0,85,85,80,0,0,0,0,85,0,0,0,0,0,0,0,0,0,0,63,255,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,63,255,5,85,85,85,85,85,85,85,85,85,85,85,85,85,85,85,85,85,85,85,85,85,80,0,0,0,0,0,0,85,85,85,80,0,0,85,0,0,5,80,5,80,0,0,0,0,0,85,85,0,63,255,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,63,255,0,0,5,85,0,0,5,80,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,85,85,85,80,0,0,0,0,0,85,80,5,80,0,0,0,85,85,80,0,0,85,0,0,80,63,255,0,0,0,0,0,0,0,0,0,0,85,80,0,0,0,0,0,0,0,0,0,0,0,5,80,0,0,0,0,0,0,0,0,80,0,0,0,0,0,5,0,0,0,0,0,0,0,5,85,0,63,255,0,0,0,0,80,5,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,85,5,80,0,0,0,0,85,80,0,0,0,0,0,5,80,0,0,0,5,63,255,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,63,255,170,170,170,170,165,90,170,170,170,165,90,170,170,170,170,170,170,170,170,170,170,170,85,90,170,170,170,85,85,85,0,0,0,0,0,0,5,0,0,80,0,0,5,85,0,0,0,85,85,85,87,255,0,0,0,0,170,170,0,0,0,170,170,0,0,0,0,0,0,0,0,0,0,10,170,170,0,0,10,160,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,3,255};
static const uint16_t soldier_triggers[] PROGMEM={16,64,128};
static const uint8_t soldier_spawn_y[] PROGMEM={100,100,100};
static const uint8_t soldier_spawn_attributes[] PROGMEM={0,0,0};
#define SOLDIER_EVENTS 3
#define SNIPER_EVENTS 7
static const uint16_t sniper_triggers[] PROGMEM={80,400,1040,1104,1312,2128,2996};
static const uint8_t sniper_spawn_y[] PROGMEM={192,192,96,96,64,128,80};
static const uint8_t sniper_spawn_attributes[] PROGMEM={0,0,0,1,1,0,2};
static const uint8_t sniper_initial_delay[] PROGMEM={1,48,128};
static const uint8_t sniper_hidden_delay[] PROGMEM={1,96,128};
static const uint8_t sniper_initial_frame[] PROGMEM={3,0,0};
static const uint8_t sniper_attack_delay[] PROGMEM={64,4,16};
static const uint8_t sniper_burst_count[] PROGMEM={3,1,3};
static const uint8_t sniper_aim_frames[] PROGMEM={4,3,5};
static const uint8_t sniper_muzzle_y[] PROGMEM={238,245,6};
static const uint8_t sniper_muzzle_x[] PROGMEM={243,241,241};
static const uint8_t sniper_speed[] PROGMEM={3,5,3};
static const uint8_t sniper_sprite_codes[] PROGMEM={68,69,70,67,66,65,41,68,69,70,44,66,45,41};
static const uint8_t sniper_quadrant_aim[] PROGMEM={0,0,0,0,99,33,17,17,100,50,33,17,101,67,34,34,101,68,51,34,101,84,51,50,101,84,67,51,101,84,68,51};
#define GUN_EVENTS 5
static const uint16_t gun_triggers[] PROGMEM={1024,1408,1600,2752,2880};
static const uint8_t gun_spawn_y[] PROGMEM={160,128,128,192,192};
static const uint8_t gun_spawn_attributes[] PROGMEM={0,0,0,0,3};
static const uint8_t gun_burst_count[] PROGMEM={1,2,3,3};
static const uint8_t gun_rotation_delay[] PROGMEM={48,40,32,24};
static const uint8_t gun_attack_delay[] PROGMEM={128,96,64,48};
static const uint8_t gun_muzzle_y[] PROGMEM={0,7,12,13,12,7,0,249,244,243,244,249};
static const uint8_t gun_muzzle_x[] PROGMEM={13,12,7,0,249,244,243,244,249,0,7,12};
static const uint8_t gun_quadrant_aim[] PROGMEM={0,0,0,0,50,17,0,0,50,17,17,17,50,34,17,17,51,34,17,17,51,34,34,17,51,34,34,17,51,34,34,34};
#define TURRET_EVENTS 3
static const uint16_t turret_triggers[] PROGMEM={1824,1952,2528};
static const uint8_t turret_spawn_y[] PROGMEM={160,64,128};
static const uint8_t turret_spawn_attributes[] PROGMEM={0,1,1};
static const uint8_t turret_frames[] PROGMEM={22,20,24,17,23,21,24,17,17,18,19};
static const uint8_t turret_muzzle_y[] PROGMEM={0,248,240};
static const uint8_t turret_muzzle_x[] PROGMEM={242,242,248};
#define EXTRA_EVENTS 10
static const uint16_t extra_triggers[] PROGMEM={96,240,1120,1344,2048,2320,2320,2984,2992,3008};
static const uint8_t extra_kinds[] PROGMEM={2,3,3,2,2,3,3,16,17,16};
static const uint8_t extra_y[] PROGMEM={160,64,64,160,192,64,176,128,176,128};
static const uint8_t extra_attributes[] PROGMEM={1,0,3,2,3,0,4,1,0,0};
