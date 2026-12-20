#include "Engine.h"
#include "Player.h"
#include "TileTypes.h"
#include "FixedMath.h"
#include "Sounds.h"
#include "Projectile.h"
#if defined(__AVR__)
#include <uzebox.h>
#endif

void Player_construct(Player* self)
{
	(void)self;
}


#define PLAYER_KONAMI_LENGTH 10
#define PLAYER_KONAMI_INPUT_MASK (Input_Dpad_Up | Input_Dpad_Down | Input_Dpad_Left | Input_Dpad_Right | Input_Btn_A | Input_Btn_B)

static uint8_t Player_konamiIndex = 0;
static uint16_t Player_konamiLastInput = 0;

static uint16_t Player_getKonamiInput(uint8_t index)
{
	switch(index)
	{
	case 0:
	case 1:
		return Input_Dpad_Up;
	case 2:
	case 3:
		return Input_Dpad_Down;
	case 4:
	case 6:
		return Input_Dpad_Left;
	case 5:
	case 7:
		return Input_Dpad_Right;
	case 8:
		return Input_Btn_B;
	case 9:
		return Input_Btn_A;
	default:
		return 0;
	}
}

static void Player_grantKonamiCheat(Player* self)
{
	self->hp = 100;
	self->weapon.ammo = 99;
	self->inventory.hasMachineGun = 1;
	self->inventory.hasChainGun = 1;
#if WOLF3D_ENABLE_PLAYER_ADVANCED_WEAPONS
	self->inventory.hasRocketLauncher = 1;
	self->inventory.hasFlamethrower = 1;
#endif
	self->weapon.type = WeaponType_ChainGun;
	self->weapon.frame = 0;
	self->weapon.time = 0;
	self->weapon.debounce = false;
	self->weapon.shooting = false;
	Platform_playSound(Sound_CollectWeapon);
}

static void Player_updateKonamiCode(Player* self, uint16_t input)
{
	uint16_t pressed;
	uint16_t relevant;
	uint16_t expected;

	pressed = (input & ~Player_konamiLastInput) & PLAYER_KONAMI_INPUT_MASK;
	Player_konamiLastInput = input;

	if(pressed == 0)
	{
		return;
	}

	relevant = pressed;
	if((relevant & (relevant - 1)) != 0)
	{
		Player_konamiIndex = 0;
		return;
	}

	expected = Player_getKonamiInput(Player_konamiIndex);
	if(relevant == expected)
	{
		Player_konamiIndex++;
		if(Player_konamiIndex >= PLAYER_KONAMI_LENGTH)
		{
			Player_grantKonamiCheat(self);
			Player_konamiIndex = 0;
		}
		return;
	}

	Player_konamiIndex = (relevant == Input_Dpad_Up) ? 1 : 0;
}

static bool Player_canUseWeapon(Player* self, uint8_t weaponType)
{
	switch(weaponType)
	{
	case WeaponType_Knife:
		return true;
	case WeaponType_Pistol:
		return self->weapon.ammo > 0;
	case WeaponType_MachineGun:
		return self->inventory.hasMachineGun && self->weapon.ammo > 0;
	case WeaponType_ChainGun:
		return self->inventory.hasChainGun && self->weapon.ammo > 0;
#if WOLF3D_ENABLE_PLAYER_ADVANCED_WEAPONS
	case WeaponType_RocketLauncher:
		return self->inventory.hasRocketLauncher && self->weapon.ammo > 0;
	case WeaponType_Flamethrower:
		return self->inventory.hasFlamethrower && self->weapon.ammo > 0;
#endif
	default:
		return false;
	}
}

static void Player_cycleWeapon(Player* self, int8_t direction)
{
	int8_t weaponType = (int8_t)self->weapon.type;

	for(uint8_t n = 0; n < (uint8_t)WeaponType_Flamethrower + 1; n++)
	{
		weaponType += direction;
		if(weaponType < WeaponType_Knife)
		{
			weaponType = WeaponType_Flamethrower;
		}
		else if(weaponType > WeaponType_Flamethrower)
		{
			weaponType = WeaponType_Knife;
		}

		if(Player_canUseWeapon(self, (uint8_t)weaponType))
		{
			self->weapon.type = (uint8_t)weaponType;
			self->weapon.frame = 0;
			self->weapon.time = 0;
			self->weapon.shooting = false;
			return;
		}
	}
}

static void Player_updateWeaponCycleInput(Player* self, uint16_t input)
{
	uint8_t cycleButtons = 0;

	if(input & Input_Btn_X)
	{
		cycleButtons |= 1;
	}
	if(input & Input_Btn_Y)
	{
		cycleButtons |= 2;
	}

	if(cycleButtons == 0)
	{
		self->weaponCycleHeld = 0;
		return;
	}

	if(self->weaponCycleHeld != 0)
	{
		return;
	}

	self->weaponCycleHeld = cycleButtons;

	if(cycleButtons & 2)
	{
		Player_cycleWeapon(self, 1);
	}
	else
	{
		Player_cycleWeapon(self, -1);
	}
}
void Player_giveLife(Player* self)
{
	Platform_playSound(Sound_Bonus1Up);
	if(self->lives < 9)
	{
		self->lives++;
	}
}

void Player_givePoints(Player* self, uint16_t amount)
{
	const uint32_t extraPoints = 40000UL;
	uint32_t oldScore = self->score;
	uint32_t newScore = oldScore + amount;

	if((oldScore / extraPoints) != (newScore / extraPoints))
	{
		Player_giveLife(self);
	}

	self->score = newScore;
}

static void Player_moveInput(Player* self, uint16_t input, int16_t cos_dir, int16_t sin_dir)
{
	bool strafe = (input & Input_Btn_A) != 0;
	int16_t movement = MOVEMENT;
	int16_t turn = TURN;
	int16_t deltaX = 0, deltaZ = 0;
	bool strafeLeft = false;
	bool strafeRight = false;


	if (input & Input_Dpad_Down)
	{
		deltaX -= (movement * cos_dir) >> (FIXED_SHIFT);
		deltaZ -= (movement * sin_dir) >> (FIXED_SHIFT);
	}

	if (input & Input_Dpad_Up)
	{
		deltaX += (movement * cos_dir) >> (FIXED_SHIFT);
		deltaZ += (movement * sin_dir) >> (FIXED_SHIFT);
	}

	if (input & Input_Dpad_Left)
	{
		if (strafe)
		{
			strafeLeft = true;
		}
		else
			self->direction -= turn;
	}

	if (input & Input_Dpad_Right)
	{
		if (strafe)
		{
			strafeRight = true;
		}
		else
			self->direction += turn;
	}

	/* Merge all strafe sources into one left/right intent. This keeps
	 * A+left/right and the Uzebox/SNES shoulder buttons from stacking
	 * into a double-speed strafe when both methods are held. */
	if (input & Input_Btn_SL)
	{
		strafeLeft = true;
	}

	if (input & Input_Btn_SR)
	{
		strafeRight = true;
	}

	if(strafeLeft && !strafeRight)
	{
		deltaX += (movement * sin_dir) >> (FIXED_SHIFT);
		deltaZ -= (movement * cos_dir) >> (FIXED_SHIFT);
	}
	else if(strafeRight && !strafeLeft)
	{
		deltaX -= (movement * sin_dir) >> (FIXED_SHIFT);
		deltaZ += (movement * cos_dir) >> (FIXED_SHIFT);
	}

	Player_move(self, deltaX, deltaZ);

}

void Player_predictMotion(Player* self, uint16_t input)
{
	if(self->hp) Player_moveInput(self, input, FixedMath_Cos(self->direction), FixedMath_Sin(self->direction));
}

void Player_updateWithInput(Player* self, uint16_t input, bool updateViewBuffer, bool affectGameState){
	int16_t cos_dir = FixedMath_Cos(self->direction);
	int16_t sin_dir = FixedMath_Sin(self->direction);

	if(self->hp > 0)
	{

		Player_updateKonamiCode(self, input);
		Player_updateWeaponCycleInput(self, input);

		if(input == Input_Btn_A)
		{
			if(!self->ticksSinceStrafePressed)
			{
				self->ticksSinceStrafePressed = 1;
			}
			else if(self->ticksSinceStrafePressed > 1)
			{
				self->ticksSinceStrafePressed = 0;
				if(self->weapon.type == WeaponType_Pistol)
				{
					if(self->inventory.hasMachineGun)
					{
						self->weapon.type = WeaponType_MachineGun;
					}
					else if(self->inventory.hasChainGun)
					{
						self->weapon.type = WeaponType_ChainGun;
					}
					else self->weapon.type = WeaponType_Knife;
				}
				else if(self->weapon.type == WeaponType_MachineGun)
				{
					if(self->inventory.hasChainGun)
					{
						self->weapon.type = WeaponType_ChainGun;
					}
					else self->weapon.type = WeaponType_Knife;
				}
				else if(self->weapon.type == WeaponType_ChainGun
#if WOLF3D_ENABLE_PLAYER_ADVANCED_WEAPONS
					|| self->weapon.type == WeaponType_RocketLauncher
					|| self->weapon.type == WeaponType_Flamethrower
#endif
				)
				{
					self->weapon.type = WeaponType_ChainGun;
				}
				else if(self->weapon.ammo > 0)
				{
					self->weapon.type = WeaponType_Pistol;
				}
			}
		}
		else if(!input)
		{
			if(self->ticksSinceStrafePressed > 0)
			{
				self->ticksSinceStrafePressed ++;
				if(self->ticksSinceStrafePressed > 5)
				{
					self->ticksSinceStrafePressed = 0;
				}
			}
		}
		else self->ticksSinceStrafePressed = 0;

		Player_updateWeapon(self, input);
		Player_moveInput(self, input, cos_dir, sin_dir);

		//int16_t projectedX = self->x / CELL_SIZE;
		//int16_t projectedZ = self->z / CELL_SIZE;

		// Check for doors
		int8_t cellX = WORLD_TO_CELL(self->x);
		int8_t cellZ = WORLD_TO_CELL(self->z);

		Map_openDoorsAtForPlayer(&engine.map, cellX, cellZ, Direction_None, self);

		if(Map_getTile(&engine.map, cellX, cellZ) == Tile_CastleExit)
		{
			Platform_playSound(Sound_Yeah);
			Platform_stopMusic();
			engine.exitTile = Tile_CastleExit;
			engine.gameState = GameState_FinishedLevel;
		}

		if(mabs(cos_dir) > mabs(sin_dir))
		{
			if(cos_dir > 0)
			{
				Map_openDoorsAtForPlayer(&engine.map, cellX + 1, cellZ, Direction_East, self);
			}
			else
			{
				Map_openDoorsAtForPlayer(&engine.map, cellX - 1, cellZ, Direction_West, self);
			}
		}
		else
		{
			if(sin_dir > 0)
			{
				Map_openDoorsAtForPlayer(&engine.map, cellX, cellZ + 1, Direction_South, self);
			}
			else
			{
				Map_openDoorsAtForPlayer(&engine.map, cellX, cellZ - 1, Direction_North, self);
			}
		}

		// Collect any item on the player's current cell.
		{
			uint8_t itemId = World_getItemIdAt(cellX, cellZ);
			if(itemId != WORLD_NONE_ID)
			{
				Item item;
				bool collected = true;
				uint8_t pickupSound = Sound_CollectAmmo;

				World_readItem(itemId, &item);
				switch(item.type)
				{
				case Tile_Item_MachineGun:
					self->weapon.ammo = min(self->weapon.ammo + 8, 99);
					if(self->weapon.type < WeaponType_MachineGun)
					{
						self->weapon.type = WeaponType_MachineGun;
					}
					self->inventory.hasMachineGun = true;
					engine.renderer.hudAmmoFlash = WOLF3D_HUD_FLASH_FRAMES;
					pickupSound = Sound_CollectWeapon;
					break;
				case Tile_Item_ChainGun:
					self->weapon.ammo = min(self->weapon.ammo + 8, 99);
					self->weapon.type = WeaponType_ChainGun;
					self->inventory.hasMachineGun = true;
					self->inventory.hasChainGun = true;
					engine.renderer.hudAmmoFlash = WOLF3D_HUD_FLASH_FRAMES;
					pickupSound = Sound_CollectWeapon;
					break;
				case Tile_Item_Key1:
					self->inventory.hasKey1 = true;
					pickupSound = Sound_CollectKey;
					break;
				case Tile_Item_Key2:
					self->inventory.hasKey2 = true;
					pickupSound = Sound_CollectKey;
					break;
				case Tile_Item_Clip:
					if(self->weapon.ammo < 99)
					{
						if(self->weapon.ammo == 0 && self->weapon.type == WeaponType_Knife)
						{
							self->weapon.type = WeaponType_Pistol;
						}
						self->weapon.ammo = min(self->weapon.ammo + 8, 99);
						engine.renderer.hudAmmoFlash = WOLF3D_HUD_FLASH_FRAMES;
					}
					else collected = false;
					break;
				case Tile_Item_FirstAid:
					if(self->hp < 100)
					{
						self->hp = min(100, self->hp + 25);
						engine.renderer.hudHealthFlash = WOLF3D_HUD_FLASH_FRAMES;
						pickupSound = Sound_CollectHealth;
					}
					else collected = false;
					break;
				case Tile_Item_Food:
				case Tile_Item_BadFood:
					if(self->hp < 100)
					{
						self->hp = min(100, self->hp + (item.type == Tile_Item_BadFood ? 4 : 10));
						engine.renderer.hudHealthFlash = WOLF3D_HUD_FLASH_FRAMES;
						pickupSound = Sound_CollectHealth;
					}
					else collected = false;
					break;
				case Tile_Item_Cross:
					Player_givePoints(self, 100);
					pickupSound = Sound_Bonus1;
					if(self->treasureCollected < 255)
					{
						self->treasureCollected++;
					}
					break;
				case Tile_Item_Chalice:
					Player_givePoints(self, 500);
					pickupSound = Sound_Bonus2;
					if(self->treasureCollected < 255)
					{
						self->treasureCollected++;
					}
					break;
				case Tile_Item_Bible:
					Player_givePoints(self, 1000);
					pickupSound = Sound_Bonus3;
					if(self->treasureCollected < 255)
					{
						self->treasureCollected++;
					}
					break;
				case Tile_Item_Crown:
					Player_givePoints(self, 5000);
					pickupSound = Sound_Bonus4;
					if(self->treasureCollected < 255)
					{
						self->treasureCollected++;
					}
					break;
				case Tile_Item_1UP:
					if(self->treasureCollected < 255)
					{
						self->treasureCollected++;
					}
					Player_giveLife(self);
					self->hp = 100;
					self->weapon.ammo = min(self->weapon.ammo + 25, 99);
					engine.renderer.hudHealthFlash = WOLF3D_HUD_FLASH_FRAMES;
					engine.renderer.hudAmmoFlash = WOLF3D_HUD_FLASH_FRAMES;
					pickupSound = Sound_None;
					break;
				default:
					collected = false;
					break;
				}

				if(collected)
				{
					if(pickupSound != Sound_None)
					{
						Platform_playSound(pickupSound);
					}
					World_removeItem(itemId);
				}
			}
		}
	}
	else if(engine.playerCount > 1 && engine.remotePlayerActive)
	{
        /* Dead weapons are inactive, so their timer counts agreed game steps. */
        if(++self->weapon.time >= 45){
            Engine_respawnPlayer(self);
            cos_dir = FixedMath_Cos(self->direction);
            sin_dir = FixedMath_Sin(self->direction);
        }
        if(updateViewBuffer)engine.renderer.damageIndicator = self->hp ? 0 : 5;
	}
	else
	{
		/* Slow the death look-at-killer turn now that the renderer is fast. */
#if WOLF3D_SLOW_DEATH_TURN
		if((engine.frameCount & WOLF3D_DEATH_TURN_FRAME_MASK) == 0)
#endif
		{
			Actor killer;
			World_readActor(self->killer, &killer);
			if(!affectGameState)
			{
				return;
			}

			if(killer.type == ActorType_Empty)
			{
				engine.gameState = GameState_Dead;
				engine.frameCount = 0;
			}
			else
			{
				int16_t rotCos = FixedMath_Cos(-self->direction);
				int16_t rotSin = FixedMath_Sin(-self->direction);
				int16_t xt = (int16_t)(FIXED_TO_INT(rotSin * (int32_t)(killer.x - self->x)) + FIXED_TO_INT(rotCos * (int32_t)(killer.z - self->z)));

				if(xt > 0)
				{
					self->direction += TURN;
				}
				else
				{
					self->direction -= TURN;
				}
				rotCos = FixedMath_Cos(-self->direction);
				rotSin = FixedMath_Sin(-self->direction);

				int16_t newXt = (int16_t)(FIXED_TO_INT(rotSin * (int32_t)(killer.x - self->x)) + FIXED_TO_INT(rotCos * (int32_t)(killer.z - self->z)));
				if(affectGameState && ((xt < 0 && newXt >= 0) || (xt > 0 && newXt <= 0)))
				{
					engine.gameState = GameState_Dead;
					engine.frameCount = 0;
				}
			}
		}
		engine.renderer.damageIndicator = 5;
	}

	if(updateViewBuffer)
	{
		// Update the stream position
		int16_t projectedX = WORLD_TO_CELL(self->x) + cos_dir / 19;
		int16_t projectedZ = WORLD_TO_CELL(self->z) + sin_dir / 19;

		Map_updateBufferPosition(&engine.map, projectedX - MAP_BUFFER_SIZE / 2, projectedZ - MAP_BUFFER_SIZE / 2);
	}
}

void Player_update(Player* self)
{
	Player_updateWithInput(self, Platform_readInput(), true, true);
}

#ifdef USE_SIMPLE_COLLISIONS
static bool Player_isCollidingWithActorCells(Player* self)
{
	uint8_t ids[9];
	uint8_t idCount = 0;
	int8_t cellX = WORLD_TO_CELL(self->x);
	int8_t cellZ = WORLD_TO_CELL(self->z);

	/* Read the 3x3 actor-cell area as three small SPI bursts instead of nine
	 * individual cell reads.  Player_move() may call collision up to three times
	 * per update, so this is a useful worst-case win. */
	World_getActorIdsAround(cellX, cellZ, ids, &idCount, sizeof(ids));

	for(uint8_t n = 0; n < idCount; n++)
	{
		Actor actor;
		World_readActor(ids[n], &actor);
		if(actor.type != ActorType_Empty && actor.hp > 0
		&& actor.x >= self->x - MIN_ACTOR_DISTANCE && actor.x <= self->x + MIN_ACTOR_DISTANCE
		&& actor.z >= self->z - MIN_ACTOR_DISTANCE && actor.z <= self->z + MIN_ACTOR_DISTANCE)
		{
			return true;
		}
	}

	return false;
}

bool Player_isPlayerColliding(Player* self){
	return Player_isCollidingWithActorCells(self)
		|| Player_isPointColliding(self, self->x - MIN_WALL_DISTANCE, self->z - MIN_WALL_DISTANCE)
		|| Player_isPointColliding(self, self->x + MIN_WALL_DISTANCE, self->z - MIN_WALL_DISTANCE)
		|| Player_isPointColliding(self, self->x + MIN_WALL_DISTANCE, self->z + MIN_WALL_DISTANCE)
		|| Player_isPointColliding(self, self->x - MIN_WALL_DISTANCE, self->z + MIN_WALL_DISTANCE);
}

bool Player_isPointColliding(Player* self, int16_t pointX, int16_t pointZ){
	int8_t cellX = WORLD_TO_CELL(pointX);
	int8_t cellZ = WORLD_TO_CELL(pointZ);

	return (Map_isBlocked(&engine.map, cellX, cellZ));
}
void Player_move(Player* self, int16_t deltaX, int16_t deltaZ){
	self->x += deltaX;
	self->z += deltaZ;

	if(Player_isPlayerColliding(self))
	{
		self->z -= deltaZ;
		if(Player_isPlayerColliding(self))
		{
			self->x -= deltaX;
			self->z += deltaZ;
			if(Player_isPlayerColliding(self))
			{
				self->z -= deltaZ;
			}
		}
	}
}

#endif

#define NUM_WEAPON_FRAMES 4
/* Machine gun and chaingun return through the elapsed-field path below. */
#define Player_isAutomaticWeapon(w) ((w) == WeaponType_Flamethrower)
static void Player_updateAutomaticGun(Player* self, bool held, uint8_t fields)
{
    uint8_t period = self->weapon.type == WeaponType_ChainGun ? 36 : 72;
    if(!held)
    {
        self->weapon.shooting = false;
        self->weapon.time = self->weapon.frame = 0;
        return;
    }
    if(!self->weapon.shooting)
    {
        self->weapon.shooting = true;
        self->weapon.time = 0;
        Player_shootWeapon(self);
    }
    else
    {
        /* Chaingun: 36/7 fields per shot; machine gun: 72/7. Keep the
         * fraction so a slow render does not slow sustained gunfire. */
        self->weapon.time += fields * 7;
        while(self->weapon.time >= period && self->weapon.shooting)
        {
            self->weapon.time -= period;
            Player_shootWeapon(self);
        }
    }
    if(self->weapon.shooting)
        self->weapon.frame = self->weapon.time < period / 2 ? 2 : 1;
}
void Player_updateWeapon(Player* self, uint16_t input){
	uint8_t fireHeld = (input & Input_Btn_B) ? 1 : 0;
    uint8_t fields = 2;
#if defined(__AVR__)
    static uint16_t previousField[2];
    uint8_t slot = self == &engine.remotePlayer;
    uint16_t now = GetVsyncCounter();
    uint16_t elapsed = now - previousField[slot];
    previousField[slot] = now;
    /* Link games retain deterministic per-update timing on both consoles.
     * Discard long pauses rather than releasing a backlog of shots. */
    if(!WolfNetwork_isMultiplayer() && elapsed <= 12) fields = elapsed;
#endif
    if(self->weapon.type == WeaponType_ChainGun || self->weapon.type == WeaponType_MachineGun)
    {
        Player_updateAutomaticGun(self, fireHeld, fields);
        return;
    }

	if(fireHeld)
	{
#if WOLF3D_HOLD_FIRE_REPEATS
		/* Wolf3D-style behaviour: holding fire keeps starting new shots.
		 * The old debounce gate made pistol/knife/chaingun fire only once per press.
		 */
		if(!self->weapon.debounce)
		{
			self->weapon.debounce = true;
		}
		if(self->weapon.shooting == false)
		{
			self->weapon.shooting = true;
			self->weapon.time = 0;
		}
#else
		if(!self->weapon.debounce)
		{
			self->weapon.debounce = true;
			if(self->weapon.shooting == false)
			{
				self->weapon.shooting = true;
				self->weapon.time = 0;
			}
		}
#endif
	}
	else
	{
		self->weapon.debounce = false;
	}

	if(self->weapon.shooting)
	{
		self->weapon.time++;

		switch(self->weapon.time)
		{
		case 2:
			self->weapon.frame = 1;
			break;
		case 4:
			self->weapon.frame = 2;
			Player_shootWeapon(self);
			break;
		case 6:
			if(Player_isAutomaticWeapon(self->weapon.type))
			{
				self->weapon.frame = 1;
			}
			else self->weapon.frame = 3;
			break;
		case 8:
			if(Player_isAutomaticWeapon(self->weapon.type))
			{
				if(fireHeld)
				{
                    self->weapon.time = 2;
				}
				else
				{
					self->weapon.frame = 0;
					self->weapon.shooting = false;
				}
			}
			else self->weapon.frame = 1;
			break;
		case 10:
			self->weapon.frame = 0;
			self->weapon.shooting = false;
			break;
		}
	}
}
void Player_resetHealth(Player* self){
#if WOLF3D_START_CHEAT_ALL_WEAPONS
		self->weapon.type = WeaponType_ChainGun;
		self->weapon.ammo = 99;
		self->hp = 100;
		self->inventoryFlags = 0;
		self->inventory.hasMachineGun = 1;
		self->inventory.hasChainGun = 1;
#if WOLF3D_ENABLE_PLAYER_ADVANCED_WEAPONS
		self->inventory.hasRocketLauncher = 1;
		self->inventory.hasFlamethrower = 1;
#endif
#else
		self->weapon.type = WeaponType_Pistol;
		self->weapon.ammo = 8;
		self->hp = 100;
		self->inventoryFlags = 0;
#endif
	self->weapon.frame = 0;
	self->weapon.time = 0;
	self->weapon.debounce = false;
	self->weapon.shooting = false;
	self->weaponCycleHeld = 0;
}

void Player_init(Player* self){
    if(self->hp == 0)Player_resetHealth(self);
    self->weapon.frame = 0;
    self->weapon.time = 0;
    self->weapon.debounce = false;
    self->weapon.shooting = false;
    self->weaponCycleHeld = 0;
	Player_konamiIndex = 0;
	Player_konamiLastInput = 0;

	// Find player start tile.  Do not use Map_updateBufferPosition() here:
	// streaming every 16x16 chunk while searching pollutes the active door/item/
	// actor tables before the real play buffer is selected.
	bool foundStart = false;
	for(int8_t z = 0; z < MAP_SIZE; z++)
	{
		for(int8_t x = 0; x < MAP_SIZE; x++)
		{
			uint8_t tile = Map_readRawTile(&engine.map, x, z);

			if(tile >= Tile_PlayerStart_North && tile <= Tile_PlayerStart_West)
			{
				self->x = CELL_TO_WORLD(x) + CELL_SIZE / 2;
				self->z = CELL_TO_WORLD(z) + CELL_SIZE / 2;
				self->direction = (uint8_t)((tile - Tile_PlayerStart_North - 1) * DEGREES_90);
				foundStart = true;
			}
		}
	}

	if(!foundStart)
	{
		self->x = CELL_TO_WORLD(1) + CELL_SIZE / 2;
		self->z = CELL_TO_WORLD(1) + CELL_SIZE / 2;
		self->direction = 0;
	}
}

#ifndef WOLF3D_PLAYER_PROJECTILE_MUZZLE_OFFSET
#define WOLF3D_PLAYER_PROJECTILE_MUZZLE_OFFSET 12
#endif

static void Player_spawnProjectileFromMuzzle(Player* self, uint8_t type, uint8_t damage)
{
	int16_t muzzleX;
	int16_t muzzleZ;
	int16_t dirX = FixedMath_Cos(self->direction);
	int16_t dirZ = FixedMath_Sin(self->direction);

	muzzleX = (int16_t)(self->x + ((dirX * WOLF3D_PLAYER_PROJECTILE_MUZZLE_OFFSET) >> FIXED_SHIFT));
	muzzleZ = (int16_t)(self->z + ((dirZ * WOLF3D_PLAYER_PROJECTILE_MUZZLE_OFFSET) >> FIXED_SHIFT));
	Projectile_spawnAngle(type, ProjectileOwner_Player, muzzleX, muzzleZ, self->direction, damage);
}

void Player_shootWeapon(Player* self){
	switch(self->weapon.type)
	{
	case WeaponType_Knife:
		Platform_playSound(Sound_AttackKnife);
		break;
	case WeaponType_MachineGun:
	case WeaponType_ChainGun:
		Platform_playSound(Sound_AttackMachineGun);
		break;
#if WOLF3D_ENABLE_PLAYER_ADVANCED_WEAPONS
	case WeaponType_RocketLauncher:
		Platform_playSound(Sound_BossAttack);
		break;
	case WeaponType_Flamethrower:
		Platform_playSound(Sound_AttackMachineGun);
		break;
#endif
	default:
		Platform_playSound(Sound_AttackPistol);
		break;
	}

	if(self->weapon.type != WeaponType_Knife)
	{
		if(self->weapon.ammo == 0)
		{
			self->weapon.type = WeaponType_Knife;
			self->weapon.time = 0;
			self->weapon.frame = 0;
			self->weapon.shooting = false;
			return;
		}
		self->weapon.ammo--;
	}

#if WOLF3D_ENABLE_PLAYER_ADVANCED_WEAPONS
	if(self->weapon.type == WeaponType_RocketLauncher)
	{
		Player_spawnProjectileFromMuzzle(self, ProjectileType_Rocket, 80);
		return;
	}
	if(self->weapon.type == WeaponType_Flamethrower)
	{
		Player_spawnProjectileFromMuzzle(self, ProjectileType_Flame, 18);
		return;
	}
#endif

	int16_t rotCos = FixedMath_Cos(-self->direction);
	int16_t rotSin = FixedMath_Sin(-self->direction);
	uint8_t closestActor = WORLD_NONE_ID;
	int16_t actorDistance = 0;
	Actor closest;

	for(uint8_t n = 0; n < engine.world.activeActorCount; n++)
	{
		uint8_t id = engine.world.activeActorIds[n];
		Actor actor;
		World_readActor(id, &actor);
		if(actor.type != ActorType_Empty && actor.hp > 0)
		{
			int16_t zt = (int16_t)(FIXED_TO_INT(rotCos * (int32_t)(actor.x - self->x)) - FIXED_TO_INT(rotSin * (int32_t)(actor.z - self->z)));
			int16_t xt = (int16_t)(FIXED_TO_INT(rotSin * (int32_t)(actor.x - self->x)) + FIXED_TO_INT(rotCos * (int32_t)(actor.z - self->z)));

			if(zt > CLIP_PLANE && xt > -ACTOR_HITBOX_SIZE / 2 && xt < ACTOR_HITBOX_SIZE / 2 && (zt < INT_TO_FIXED(CELL_SIZE) || self->weapon.type != WeaponType_Knife))
			{
				if(closestActor == WORLD_NONE_ID || zt < actorDistance)
				{
					closestActor = id;
					actorDistance = zt;
					closest = actor;
				}
			}
		}
	}

	if(closestActor != WORLD_NONE_ID)
	{
		if(self->weapon.type == WeaponType_Knife)
		{
			uint8_t damage = getRandomNumber() >> 4;
			World_damageActorById(closestActor, damage);
		}
		else if(Map_isClearLine(&engine.map, self->x, self->z, closest.x, closest.z))
		{
			int8_t dx = WORLD_TO_CELL(mabs(closest.x - self->x));
			int8_t dz = WORLD_TO_CELL(mabs(closest.z - self->z));
			int8_t dist = max(dx, dz);
			int damage;

			if(dist < 2)
			{
				damage = getRandomNumber() / 4;
			}
			else if(dist < 4)
			{
				damage = getRandomNumber() / 6;
			}
			else
			{
				if((getRandomNumber() / 12) < dist)
				{
					goto missed;
				}
				damage = getRandomNumber() / 6;
			}

			World_damageActorById(closestActor, damage);
			WARNING("BANG!\n");
		}
		else
		{
			WARNING("NOT A CLEAR LINE!\n");
		}
	}
	else
	{
		WARNING("NO TARGET!\n");
	}

missed:
	if(self->weapon.type != WeaponType_Knife && self->weapon.ammo == 0)
	{
		self->weapon.type = WeaponType_Knife;
		self->weapon.time = 0;
		self->weapon.frame = 0;
		self->weapon.shooting = false;
	}
}

static uint8_t Player_damageDirectionFromSource(Player* self, int16_t sourceX, int16_t sourceZ)
{
	int16_t dx = (int16_t)(sourceX - self->x);
	int16_t dz = (int16_t)(sourceZ - self->z);
	int16_t rotCos = FixedMath_Cos(-self->direction);
	int16_t rotSin = FixedMath_Sin(-self->direction);
	int16_t zt = (int16_t)(FIXED_TO_INT(rotCos * (int32_t)dx) - FIXED_TO_INT(rotSin * (int32_t)dz));
	int16_t xt = (int16_t)(FIXED_TO_INT(rotSin * (int32_t)dx) + FIXED_TO_INT(rotCos * (int32_t)dz));

	if(mabs(xt) > mabs(zt))
	{
		return (xt > 0) ? DamageDirection_Right : DamageDirection_Left;
	}

	return (zt >= 0) ? DamageDirection_Front : DamageDirection_Back;
}

void Player_damage(Player* self, uint8_t amount){
    /* Original Wolf3D Baby difficulty takes one quarter damage. */
    if(engine.difficulty == Difficulty_Baby) amount >>= 2;
    if(amount == 0) return;
	WARNING("Player damage: %d\n", (int)amount);
	engine.renderer.damageIndicator = WOLF3D_DAMAGE_INDICATOR_FRAMES;
	Renderer_setDamageDirection(&engine.renderer, DamageDirection_None);
	engine.renderer.hudHealthFlash = WOLF3D_HUD_FLASH_FRAMES;

	if(self->hp == 0)
	{
		return;
	}

	if(amount >= self->hp)
	{
		self->hp = 0;
        self->weapon.time = 0;
        if(engine.playerCount < 2 || !engine.remotePlayerActive)Platform_stopMusic();
		Platform_playSound(Sound_PlayerDeath);
	}
	else
	{
		self->hp -= amount;
		Platform_playSound(Sound_PlayerDamage);
	}
}

void Player_damageFrom(Player* self, uint8_t amount, int16_t sourceX, int16_t sourceZ)
{
	Player_damage(self, amount);
	Renderer_setDamageDirection(&engine.renderer, Player_damageDirectionFromSource(self, sourceX, sourceZ));
}
