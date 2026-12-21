#ifndef PLAYER_H
#define PLAYER_H

#include "Defines.h"
#include "Entity.h"

typedef struct Player{
	Entity entity;
	uint8_t angle;
	uint8_t angleFraction;
	int16_t velocityX;
	int16_t velocityY;
	int8_t angularVelocity;
	uint8_t shakeTime;
	uint8_t damageTime;
	uint8_t reloadTime;
	uint8_t hp;
	uint8_t mana;
}Player;

#define PLAYER_MAX_HP 100
#define PLAYER_MAX_MANA 100
#define PLAYER_MANA_FIRE_COST 20
#define PLAYER_MANA_RECHARGE_RATE 1
#define PLAYER_ATTACK_STRENGTH 10
#define PLAYER_COLLISION_SIZE 48
#define PLAYER_LOOK_AHEAD_DISTANCE 60
#define PLAYER_POTION_STRENGTH 25

void Player_Init(Player *player);
void Player_NextLevel(Player *player);
void Player_Tick(Player *player, uint8_t input, int8_t mouseTurn);
void Player_PredictMotion(Player *player, uint8_t input, int8_t mouseTurn);
void Player_ShowMessage(Player *player, const char *message);
void Player_Fire(Player *player);
void Player_Move(Player *player, int16_t deltaX, int16_t deltaY);
bool Player_CheckCollisions(Player *player);
void Player_Damage(Player *player, uint8_t amount);
bool Player_IsWorldColliding(const Player *player);

#endif
