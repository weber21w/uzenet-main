/*
 *  Zombienator
 *  Copyright (C) 2009 Peter Hedman
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, either version 3 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#include "guns.h"
#include "zinput.h"

/* Unit circle in Q7. Distribute fractional steps over eight simulation ticks,
 * avoiding per-projectile float/fraction storage and keeping replay exact. */
static const uint8_t quarter_sine[17] PROGMEM = {
    0,13,25,37,49,60,71,81,90,98,106,113,118,123,126,127,128
};
static int16_t sine(uint8_t angle)
{
    angle &= 63;
    uint8_t offset=angle&15;
    if(angle&16)offset=16-offset;
    int16_t value=pgm_read_byte(quarter_sine+offset);
    return angle&32 ? -value : value;
}
static int8_t axis_step(int16_t velocity)
{
    uint16_t magnitude=abs(velocity);
    uint8_t phase=world.game.frames&7;
    int8_t delta=(magnitude*(phase+1)/128)-(magnitude*phase/128);
    return velocity<0 ? -delta : delta;
}
static void move_shot(ItemStruct *shot, uint8_t speed_x, uint8_t speed_y)
{
    if(shot->dir & Z_AIM_MOUSE){
        uint8_t angle=shot->dir&63;
        shot->x+=axis_step(sine(angle+16)*speed_x);
        shot->y+=axis_step(sine(angle)*speed_y);
    }else{
        switch(shot->dir){
        case 0: shot->y+=speed_y; break;
        case 1: shot->y-=speed_y; break;
        case 2: shot->x-=speed_x; break;
        case 3: shot->x+=speed_x; break;
        }
    }
}


void changegun(PlayerStruct* player)
{
	if(++(player->gunnr) > 1)
	{
		player->gunnr = 0;
	}
	for(int i = 0; i < 3; i++)
		player->shots[i].x = player->shots[i].y = Z_SHOT_UNUSED;
	
}

//For shooting at zombies
void shoot(PlayerStruct* player)
{
	if(player->gundelay < player->guns[player->gunnr].delay || player->guns[player->gunnr].ammo <= 0)
		return;

	switch(player->gunnr)
	{
	case 0:
		shoot_shotgun(player);
		return;
	case 1:
		shoot_flamethrower(player);
		return;
	}
}

void addshot(ItemStruct* shot, PlayerStruct* player)
{
	shot->y = player->y;
	shot->x = player->x;
	shot->sx = world.mains.x.p * world.mains.x.MEGATILE + world.mains.x.s;
	shot->sy = world.mains.y.p * world.mains.y.MEGATILE + world.mains.y.s;
	shot->dir = player->aim & Z_AIM_MOUSE ? player->aim : player->sprite.body;
	if(z_online)ZAuthorityShot(player);
	player->gundelay = 0;
	world.picture[shot->sprite.nrsprite] = shot->sprite.nranim;

    if(player->aim & Z_AIM_MOUSE){
        shot->x+=sine(player->aim+16)*3/128;
        shot->y+=sine(player->aim)*5/128;
        return;
    }

	switch(player->sprite.body) //we want the shot to appear infront of our hero, not on him.
	{
	case 0:
		shot->y += 5;
		break;
	case 1:
		shot->y -= 5;
		break;
	case 2:
		shot->x -= 3;
		break;
	case 3:
		shot->x += 3;
		break;
	}
}

void shoot_shotgun(PlayerStruct* player)
{	
	unsigned char nr;

	//are any sprite slots free?
	if(player->shots[0].x == Z_SHOT_UNUSED)
		nr = 0;
	else if(player->shots[1].x == Z_SHOT_UNUSED)
		nr = 1;
	else
		return;

	if(player->shots[nr].y == Z_SHOT_UNUSED) //if the sprite isn't in use
	{
		addshot(&(player->shots[nr]), player);
		world.picture[player->shots[nr].sprite.nrsprite] = GUN_SPRITE;
		ZEffect(18,0x90,true); //BOOM CHICK-CHICK
	}
}

void shoot_flamethrower(PlayerStruct* player)
{
	uint8_t nr = world.flame;

	if(nr >= 2)
	{
		ZEffect(25,0x90,true); //FROOSCH
		nr = 0;
	}
	else 
	{
		nr++;
	}

	addshot(&(player->shots[nr]), player);
	player->shots[nr].x += (nr - 1);
	player->shots[nr].y += ((int)nr - 1)*2;
    world.flame=nr;
	world.picture[player->shots[nr].sprite.nrsprite] = GUN_SPRITE + 1;
	player->guns[1].ammo--;

	return; 
}

//Keeps the shots going until they hit something
void handleshot(MainStruct* mains, GameStruct* game, PlayerStruct* player, ZombieStruct zombies[MAX_ZOMBIES])
{
	switch(player->gunnr)
	{
	case 0:
		handleshot_shotgun(mains, game, player, zombies);
		return;
	case 1:
		handleshot_flamethrower(mains, game, player, zombies);
		return;
	}
}

void checkshot(MainStruct* mains, GameStruct* game, PlayerStruct* player, ZombieStruct zombies[MAX_ZOMBIES], ItemStruct* shot)
{
	unsigned char deltax, deltay, shotkills;
	deltax = mains->x.TILE;
	deltay = mains->y.TILE;
	shotkills = 0;

	postoscroll(shot, mains);
	for(int i = 0; i<game->zombies; i++)
	{
		if(zombies[i].kill > 0)
			continue;

		//HIT!
		if(abs(shot->y - zombies[i].y) < deltay && abs(shot->x - zombies[i].x) < deltax)
		{
			zombies[i].kill = 1 + 3 * player->gunnr;
			if(z_online)world.authority.dirty|=1<<i;
			player->killz++;
			player->conskills++;
			shotkills++;

			if(shotkills == 0)
			{
				i = 0;
				deltax += 4;
				deltay += 5;
			}
			else if(shotkills >= 3)
				break;
		}
			
	}

	if(z_online&&shotkills<3){
        uint8_t remote=ZRemoteHits(shot,3-shotkills);
        shotkills+=remote;player->killz+=remote;player->conskills+=remote;
    }
	if(shotkills)
	{
		shot->y = shot->x = Z_SHOT_UNUSED;
		player->flagcount = 0;
		game->flagcount = 0;

		if(player->conskills >= 8) //INSANE!!!11111
		{
			game->flags |= GAMEMULTIHO|GAMEMULTILO;
			player->killz += 15 * shotkills;
			ZEffect(22,0x90,false); //BLIDIBLONG
		}
		else if(player->conskills >= 3) //TRIPLE!!
		{
			game->flags |= GAMEMULTIHO;
			game->flags &= ~GAMEMULTILO;
			player->killz += 8 * shotkills;
			ZEffect(21,0x90,false); //BLODIBLING
		} 
		else if(player->conskills == 2) //DOUBLE!
		{
			game->flags &= ~GAMEMULTIHO;
			game->flags |= GAMEMULTILO;
			player->killz += 4 * shotkills;
			ZEffect(20,0x90,false); //BLING!
		}
		else //meh.
			ZEffect(19,0x90,false); //SPLOSCH
			
	}
}

void handleshot_shotgun(MainStruct* mains, GameStruct* game, PlayerStruct* player, ZombieStruct zombies[MAX_ZOMBIES])
{
	ItemStruct* shot;
	for(int u = 0; u < 2; u++)
	{
		shot =  &(player->shots[u]);
		if(shot->x == Z_SHOT_UNUSED){continue;}
		checkshot(mains, game, player, zombies, shot);
		if(shot->x == Z_SHOT_UNUSED){continue;}
		move_shot(shot, 3, 5);

		//disable the sprite if the shot hits a tombstone
		//or if it is offscreen.
		if(shot->y < 0
		   || shot->x < 0
		   || (z_online ? abs(shot->y-player->y)>SCREEN_HEIGHT : shot->y > SCREEN_HEIGHT)
		   || (z_online ? abs(shot->x-player->x)>SCREEN_WIDTH : shot->x > SCREEN_WIDTH)
		   || (mapcollide(mains, shot->x+1, shot->y+3)
		       &&  mapcollide(mains, shot->x+4, shot->y+8)))
			shot->y = shot->x = Z_SHOT_UNUSED;
		

			
	}
}

void handleshot_flamethrower(MainStruct* mains, GameStruct* game, PlayerStruct* player, ZombieStruct zombies[MAX_ZOMBIES])
{
	ItemStruct* shot;
	for(int u = 0; u < 3; u++)
	{
		shot =  &(player->shots[u]);
		if(shot->x == Z_SHOT_UNUSED){continue;}
		checkshot(mains, game, player, zombies, shot);
		if(shot->x == Z_SHOT_UNUSED){continue;}
		move_shot(shot, 2, 3);

		//disable the sprite if the shot hits a tombstone
		//or if it is offscreen.
		if(shot->y < 0
		   || shot->x < 0
		   || (z_online ? abs(shot->y-player->y)>SCREEN_HEIGHT : shot->y > SCREEN_HEIGHT)
		   || (z_online ? abs(shot->x-player->x)>SCREEN_WIDTH : shot->x > SCREEN_WIDTH)
		   || (mapcollide(mains, shot->x+1, shot->y+3)
		       &&  mapcollide(mains, shot->x+4, shot->y+8))
		   || player->gundelay > (FLAMETHROWER_DELAY<<1))
			shot->y = shot->x = Z_SHOT_UNUSED;
		

			
	}
	return;
}
