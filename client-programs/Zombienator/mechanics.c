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

#include "mechanics.h"
#include "znetwork.h"

//Horrible attempt att minimizing the code, unreadable.
//Handles vertical and horizontal scrolling
//Oh, and also moving the main char.
bool scrollchar(bool direction, CoordStruct* mstruct, uint16_t* c)
{
	bool retvalue = false;
	if(direction) //are we moving down/right
	{
		//Is the main character close to the screen border?
		if((*c) < (mstruct->SCREENTILE - 6) * mstruct->TILE) 
			(*c)++;   
		//Is there enough space left to scroll?
		else if(mstruct->s < (SCROLL_MEMORY_SIZE*mstruct->TILE - mstruct->SCREENTILE*mstruct->TILE))
		{		
			mstruct->s++;
			retvalue = true;
		}
		//Can we change megatile or are we out of map?
		else if(mstruct->p < (mstruct->MAP - SCROLL_MEMORY_SIZE/mstruct->MEGA))
		{
			mstruct->p++;
			mstruct->s -= (mstruct->MEGATILE - 1);
			retvalue = true;
			mstruct->scrolled = 1;
		}
		//Is the main character at the border?
		else if((*c) < (mstruct->SCREENTILE)*mstruct->TILE)
			(*c)++;
	}
	else //or up/left
	{
		//Is the main character close to the screen border?
		if((*c) > (mstruct->TILE<<3))
			(*c)--;
		//Is there enough space left to scroll?
		else if(mstruct->s > 0)
		{
			mstruct->s--;
			retvalue = true;
		}
		//Can we change megatile or are we out of map?
		else if(mstruct->p > 0)
		{
			mstruct->p--;
			mstruct->s += (mstruct->MEGATILE - 1);
			retvalue = true;
			mstruct->scrolled = -1;
		}
		//Is the main character at the border?
		else if((*c) > mstruct->TILE)
			(*c)--;
	}
	return retvalue;
}

void movechar(bool direction, uint16_t* c, CoordStruct* mstruct)
{
	if(direction){
		if((*c) < (mstruct->SCREENTILE)*mstruct->TILE)(*c)++;
	}else if((*c) > mstruct->TILE)
		(*c)--;
}


//Adjusts coordinates after scrolling has occured
void postoscroll(ItemStruct* item, MainStruct* main) 
{
    if(z_online)return; /* Online coordinates are already world-relative. */
	item->x -= ((main->x.p * main->x.MEGATILE) + main->x.s - item->sx);
	item->y -= ((main->y.p * main->y.MEGATILE) + main->y.s - item->sy);
	item->sx = (main->x.p * main->x.MEGATILE) + main->x.s;
	item->sy = (main->y.p * main->y.MEGATILE) + main->y.s;
}

void postotile(MainStruct* mains, int* x, int* y)
{
    if(z_online){
        /* Exact unsigned division by six, avoiding AVR's division loop. */
        *x=(*x<0?*x/6:(uint32_t)(uint16_t)*x*0xaaabUL>>18)-1;
        *y=(*y<0?*y/8:*y>>3)-1;
        return;
    }
	*x = (((*x + mains->x.s) / mains->x.TILE) - 1);
	*y = (((*y + mains->y.s) / mains->y.TILE) - 1);
}

// Collision reads immutable map templates, independent of rendering.
unsigned char mapcollide(MainStruct* mains, int x, int y)
{
	unsigned char maptile;

	//convert pixel values to tile values.
	postotile(mains, &x, &y);

	maptile = z_online ? ZWorldTile(x,y,mains->players) : ZMapTile(mains,x,y);
	
	if(maptile>=4 && maptile<=7)return 1; /* Tombstones. */
	if(maptile>=15 && maptile<63)return maptile<=35?2:1;
	return 0;
}

//zombies cannot spawn everywhere you know.
int findgrave(MainStruct *mains)
{
	unsigned int gravetile;
	gravetile = ZRandom() % 1024; // size of vram when one-dimensional

    for(uint16_t tries=0;tries<1024;tries++){
        uint8_t tile=ZMapTile(mains,gravetile&31,gravetile>>5);
        if(tile>=4&&tile<=7)return gravetile;
        gravetile=(gravetile+1)&1023;
    }
    return -1;

}

bool powercollide(MainStruct* mains, PlayerStruct* player, PowerStruct* power)
{
	int x, y;
	x = player->x;
	y = player->y + TILE_HEIGHT;
	postotile(mains, &x, &y);
	if(x == (power->megax - mains->x.p)*MEGATILE_WIDTH + power->x &&
	   y == (power->megay - mains->y.p)*MEGATILE_HEIGHT + power->y + (z_online?mains->players:0))
		return true;

	return false;
}

void powerupper(MainStruct* mains, GameStruct* game, PlayerStruct players[])
{
	unsigned char i, p;
	if((!z_online || (znet.seat==znet.host && !world.authority.pickup)) && ZRandom()%1000 > 950)
	{
		for(i = 0; i < MAX_POWERUPS; i++)
		{
			if(game->powerups[i].type == 0)
			{
				game->powerups[i].megax = ZRandom()%MAP_MEGA_WIDTH;
				game->powerups[i].megay = ZRandom()%MAP_MEGA_HEIGHT;
				game->powerups[i].x = ZRandom()%MEGATILE_WIDTH;
				game->powerups[i].y = ZRandom()%MEGATILE_HEIGHT;
				game->powerups[i].type = 1;
				game->powerups[i].size = 20;
				game->powerups[i].tile = 66;
                if(z_online){
                    ZUpdatePickups(mains,game);
                    if(game->powerups[i].type)ZAuthorityPickupSpawn(i);
                }
				break;
			}
		}
	}

	for(p = 0; p < (z_online?1:mains->players); p++)
	{
		/* The player stays on one tile throughout this pickup pass. */
		int x=players[p].x,y=players[p].y+TILE_HEIGHT;
		postotile(mains,&x,&y);
		for(i = 0; i < MAX_POWERUPS; i++)
		{
		
			if(game->powerups[i].type == 0)
				continue;
			else if(x==(game->powerups[i].megax-mains->x.p)*MEGATILE_WIDTH+game->powerups[i].x &&
			        y==(game->powerups[i].megay-mains->y.p)*MEGATILE_HEIGHT+game->powerups[i].y+(z_online?mains->players:0))
			{
				
				if(players[p].guns[game->powerups[i].type].ammo < (100 - game->powerups[i].size))
				{
					players[p].guns[game->powerups[i].type].ammo += game->powerups[i].size;
					if(z_online)ZAuthorityPickup(&game->powerups[i]);
					erasepup(mains, (&game->powerups[i]));
					if(z_online)game->powerups[i].type=0;
                    else memset((&game->powerups[i]), 0, sizeof(PowerStruct));
				}
			}
		}
	}

}
