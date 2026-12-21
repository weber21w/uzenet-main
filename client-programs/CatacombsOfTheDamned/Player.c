#include "Player.h"
#include "Game.h"
#include "FixedMath.h"
#include "Projectile.h"
#include "Screen.h"
#include "Draw.h"
#include "Enemy.h"
#include "Map.h"
#include "Sounds.h"
#include "Particle.h"

#define USE_ROTATE_BOB 0
#define STRAFE_TILT 14
#define ROTATE_TILT 3

static const char SignMessage1[] PROGMEM = "Abandon all hope ye who enter!";

static void Player_PlaySound(Player *player, uint8_t soundId){
	if(player == Game_GetLocalPlayer())
		Sound_Play(soundId);
	else
		Sound_PlayAt(soundId, player->entity.x, player->entity.y);
}

void Player_Init(Player *player){
	Player_NextLevel(player);
	player->hp = PLAYER_MAX_HP;
}

void Player_NextLevel(Player *player){
	player->entity.x = WORLD_CELL_CENTER(1);
	player->entity.y = WORLD_CELL_CENTER(1);
	if(player == &Game_players[1])
		player->entity.x += CELL_SIZE;
	player->angle = FIXED_ANGLE_45;
	player->angleFraction = 0;
	player->mana = PLAYER_MAX_MANA;
	player->damageTime = 0;
	player->shakeTime = 0;
	player->reloadTime = 0;
	player->velocityX = 0;
	player->velocityY = 0;
	player->angularVelocity = 0;
}

void Player_Fire(Player *player){
	if(player->mana >= PLAYER_MANA_FIRE_COST){
		int16_t projectileX;
		int16_t projectileY;
		player->reloadTime = 8;
		player->shakeTime = 6;

		projectileX = player->entity.x + FixedCos(player->angle + FIXED_ANGLE_90 / 2) / 4;
		projectileY = player->entity.y + FixedSin(player->angle + FIXED_ANGLE_90 / 2) / 4;

		ProjectileManager_FireProjectile(&player->entity, projectileX, projectileY, player->angle);
		player->mana -= PLAYER_MANA_FIRE_COST;
		Player_PlaySound(player, Sounds_Attack);
	}
}

// Shared motion arithmetic keeps the local view on the same acceleration curve.
static int8_t Player_TurnInput(Player *player, uint8_t input, int8_t mouseTurn){
	int16_t angleFine;
	int8_t turnDelta = 0;
	int8_t strafeDelta = 0;
	if(input & INPUT_STRAFE_LEFT)
		strafeDelta--;
	if(input & INPUT_STRAFE_RIGHT)
		strafeDelta++;

	if(input & INPUT_A){
		if(input & INPUT_LEFT)
			strafeDelta--;
		if(input & INPUT_RIGHT)
			strafeDelta++;
	}else{
		if(input & INPUT_LEFT)
			turnDelta -= TURN_SPEED * 2;
		if(input & INPUT_RIGHT)
			turnDelta += TURN_SPEED * 2;
	}

	if(strafeDelta < -1)
		strafeDelta = -1;
	else if(strafeDelta > 1)
		strafeDelta = 1;

	if(player->angularVelocity < turnDelta)
		player->angularVelocity++;
	else if(player->angularVelocity > turnDelta)
		player->angularVelocity--;

	// Keep two fractional angle bits. Digital turning retains its acceleration
	// curve while signed mouse deltas use the finer angle representation.
	// Unsigned conversion preserves 0..255 wrapping.
	angleFine = (int16_t)(((uint16_t)player->angle << 2) |
	                     player->angleFraction);
	angleFine += ((int16_t)player->angularVelocity << 1) + mouseTurn;
	player->angle = (uint8_t)((uint16_t)angleFine >> 2);
	player->angleFraction = (uint8_t)angleFine & 3U;

	return strafeDelta;
}

static void Player_MoveInternal(Player *player, int16_t deltaX, int16_t deltaY, bool predicted);

static void Player_MoveInput(Player *player, int8_t moveDelta, int8_t strafeDelta, bool predicted){
	int8_t moveCos, moveSin, strafeCos, strafeSin;
	moveCos = FixedMoveCos(player->angle);
	moveSin = FixedMoveSin(player->angle);
	strafeCos = FixedMoveCos(player->angle + FIXED_ANGLE_90);
	strafeSin = FixedMoveSin(player->angle + FIXED_ANGLE_90);

	player->velocityX += moveDelta * moveCos;
	player->velocityY += moveDelta * moveSin;
	player->velocityX += strafeDelta * strafeCos;
	player->velocityY += strafeDelta * strafeSin;

	Player_MoveInternal(player, player->velocityX / 4, player->velocityY / 4, predicted);

	player->velocityX = (player->velocityX * 7) / 8;
	player->velocityY = (player->velocityY * 7) / 8;

}

#if WITH_UZENET
void Player_PredictMotion(Player *player, uint8_t input, int8_t mouseTurn){
	int8_t strafe, move = 0;
	// Pause/resume/quit are transport controls, never motion samples.
	if(input == 0xff && mouseTurn <= -126) return;
	strafe = Player_TurnInput(player, input, mouseTurn);
	if(input & INPUT_UP) move++;
	if(input & INPUT_DOWN) move--;
	Player_MoveInput(player, move, strafe, true);
}
#endif

void Player_Tick(Player *player, uint8_t input, int8_t mouseTurn){
	static int tiltTimer = 0;
	int8_t targetTilt = 0;
	int8_t moveDelta = 0;
	int8_t strafeDelta;
	int8_t targetBob;
	uint8_t cellX;
	uint8_t cellY;

	if(player->reloadTime > 0)
		player->reloadTime--;
	else if(input & INPUT_B)
		Player_Fire(player);

	strafeDelta = Player_TurnInput(player, input, mouseTurn);

	if(input & INPUT_UP)
		moveDelta++;
	if(input & INPUT_DOWN)
		moveDelta--;

	if(player == Game_GetLocalPlayer())
	{
		tiltTimer++;
		if(moveDelta && USE_ROTATE_BOB)
			targetTilt = (int8_t)(FixedSin(tiltTimer * 10) / 32);
		else
			targetTilt = 0;

		targetTilt += player->angularVelocity * ROTATE_TILT;
		targetTilt += strafeDelta * STRAFE_TILT;
		targetBob = moveDelta || strafeDelta ? FixedSin(tiltTimer * 10) / 128 : 0;

		if(player->shakeTime > 0){
			player->shakeTime--;
			targetBob += (Game_GetVisualRandom() & 3) - 1;
			targetTilt += (Game_GetVisualRandom() & 31) - 16;
		}

		if(Renderer_camera.tilt < targetTilt){
			Renderer_camera.tilt += 6;
			if(Renderer_camera.tilt > targetTilt)
				Renderer_camera.tilt = targetTilt;
		}else if(Renderer_camera.tilt > targetTilt){
			Renderer_camera.tilt -= 6;
			if(Renderer_camera.tilt < targetTilt)
				Renderer_camera.tilt = targetTilt;
		}

		if(Renderer_camera.bob < targetBob){
			Renderer_camera.bob += 3;
			if(Renderer_camera.bob > targetBob)
				Renderer_camera.bob = targetBob;
		}else if(Renderer_camera.bob > targetBob){
			Renderer_camera.bob -= 3;
			if(Renderer_camera.bob < targetBob)
				Renderer_camera.bob = targetBob;
		}
	}else if(player->shakeTime > 0)
		player->shakeTime--;

	Player_MoveInput(player, moveDelta, strafeDelta, false);

	if(player->mana < PLAYER_MAX_MANA && player->reloadTime == 0)
		player->mana += PLAYER_MANA_RECHARGE_RATE;

	if(player->damageTime > 0)
		player->damageTime--;

	cellX = CELL_FROM_WORLD(player->entity.x);
	cellY = CELL_FROM_WORLD(player->entity.y);

	switch(Map_GetCellSafe(cellX, cellY)){
	case CELL_POTION:
		if(player->hp < PLAYER_MAX_HP){
			if(player->hp + PLAYER_POTION_STRENGTH > PLAYER_MAX_HP)
				player->hp = PLAYER_MAX_HP;
			else
				player->hp += PLAYER_POTION_STRENGTH;
			Map_SetCell(cellX, cellY, CELL_EMPTY);
			Player_PlaySound(player, Sounds_Pickup);
			Player_ShowMessage(player, PSTR("Drank a potion of healing"));
		}
		break;
	case CELL_COINS:
		Map_SetCell(cellX, cellY, CELL_EMPTY);
		Player_PlaySound(player, Sounds_Pickup);
		Player_ShowMessage(player, PSTR("Found some gold coins"));
		Game_stats.coinsCollected++;
		break;
	case CELL_CROWN:
		Map_SetCell(cellX, cellY, CELL_EMPTY);
		Player_PlaySound(player, Sounds_Pickup);
		Player_ShowMessage(player, PSTR("Found a jewel encrusted crown"));
		Game_stats.crownsCollected++;
		break;
	case CELL_SCROLL:
		Map_SetCell(cellX, cellY, CELL_EMPTY);
		Player_PlaySound(player, Sounds_Pickup);
		Player_ShowMessage(player, PSTR("Found an ancient scroll"));
		Game_stats.scrollsCollected++;
		break;
	default:
		break;
	}
}

bool Player_IsWorldColliding(const Player *player){
	return Map_IsBlockedAtWorldPosition(player->entity.x - PLAYER_COLLISION_SIZE, player->entity.y - PLAYER_COLLISION_SIZE)
		|| Map_IsBlockedAtWorldPosition(player->entity.x + PLAYER_COLLISION_SIZE, player->entity.y - PLAYER_COLLISION_SIZE)
		|| Map_IsBlockedAtWorldPosition(player->entity.x + PLAYER_COLLISION_SIZE, player->entity.y + PLAYER_COLLISION_SIZE)
		|| Map_IsBlockedAtWorldPosition(player->entity.x - PLAYER_COLLISION_SIZE, player->entity.y + PLAYER_COLLISION_SIZE);
}

static bool Player_CheckCollisionsInternal(Player *player, bool predicted){
	int16_t lookAheadX = (player->entity.x + (FixedCos(player->angle) * PLAYER_LOOK_AHEAD_DISTANCE) / FIXED_ONE);
	int16_t lookAheadY = (player->entity.y + (FixedSin(player->angle) * PLAYER_LOOK_AHEAD_DISTANCE) / FIXED_ONE);
	uint8_t lookAheadCellX = CELL_FROM_WORLD(lookAheadX);
	uint8_t lookAheadCellY = CELL_FROM_WORLD(lookAheadY);

	if(!predicted) switch(Map_GetCellSafe(lookAheadCellX, lookAheadCellY)){
	case CELL_CHEST:
		Map_SetCell(lookAheadCellX, lookAheadCellY, CELL_CHEST_OPENED);
		ParticleSystemManager_CreateExplosion(lookAheadX, lookAheadY, true);
		Player_PlaySound(player, Sounds_Pickup);
		Player_ShowMessage(player, PSTR("Found a chest full of treasure!"));
		Game_stats.chestsOpened++;
		break;
	case CELL_SIGN:
		Player_ShowMessage(player, SignMessage1);
		break;
	default:
		break;
	}

	if(Player_IsWorldColliding(player))
		return true;
	if(Game_IsMultiplayer() && Game_PlayerIsActive(predicted ?
		(Game_localPlayerId ^ 1) : (player == &Game_players[0] ? 1 : 0))){
		Player *otherPlayer = predicted ? Game_GetRemotePlayer() :
			(player == &Game_players[0]) ? &Game_players[1] : &Game_players[0];
		if(Entity_IsOverlappingPoint(&player->entity, otherPlayer->entity.x, otherPlayer->entity.y))
			return true;
	}
	if(EnemyManager_GetOverlappingEnemyEntity(&player->entity))
		return true;
	return false;
}

static void Player_MoveInternal(Player *player, int16_t deltaX, int16_t deltaY, bool predicted){
	player->entity.x += deltaX;
	player->entity.y += deltaY;

	if(Player_CheckCollisionsInternal(player, predicted)){
		player->entity.y -= deltaY;
		if(Player_CheckCollisionsInternal(player, predicted)){
			player->entity.x -= deltaX;
			player->entity.y += deltaY;
			if(Player_CheckCollisionsInternal(player, predicted))
				player->entity.y -= deltaY;
		}
	}
}

bool Player_CheckCollisions(Player *player){
	return Player_CheckCollisionsInternal(player, false);
}

void Player_Move(Player *player, int16_t deltaX, int16_t deltaY){
	Player_MoveInternal(player, deltaX, deltaY, false);
}

void Player_Damage(Player *player, uint8_t damageAmount){
	if(player->shakeTime < 6)
		player->shakeTime = 6;
	player->damageTime = 8;

	if(player->hp <= damageAmount){
		Player_PlaySound(player, Sounds_PlayerDeath);
		player->hp = 0;
	}else{
		Player_PlaySound(player, Sounds_Ouch);
		player->hp -= damageAmount;
	}
}


void Player_ShowMessage(Player *player, const char *message){
	if(player == Game_GetLocalPlayer())
		Game_ShowMessage(message);
}
