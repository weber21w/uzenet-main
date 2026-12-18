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

#include "necromancy.h"
#include "znetwork.h"

//Early attempt at making zombies explode into blood and gore and guts when shot at.
void gorify(ZombieStruct* zombie)
{
	//have we had 3 frames of splatter?
	if(zombie->kill == 3)
	{
		return;
	}
	//is the slowdown timer complete?
	else if(zombie->sprite.animdelay == 6)
	{
		zombie->sprite.animdelay = 0;
		zombie->kill++;
	} 
	else
		zombie->sprite.animdelay++;

	world.picture[zombie->sprite.nrsprite]=zombie->sprite.nranim + 12 + zombie->kill;
	world.picture[zombie->sprite.nrsprite+1]=zombie->sprite.nranim + 15 + zombie->kill;
}

void movezombie(ZombieStruct* zombie, MainStruct* main, int deltax, int deltay)
{
	if(abs(deltax) > abs(deltay))
	{
		if(deltax > 0)
		{
			if(!mapcollide(main, zombie->x + 1, zombie->y + 13))
			zombie->x--;
			else if(deltay >= 0)
			zombie->y--;
			else
			zombie->y++;

			zombie->sprite.body = 2;
			zombie->sprite.legs = 5;
		}
		else if(deltax < 0)
		{
			if(!mapcollide(main, zombie->x + 5, zombie->y + 13))
			zombie->x++;
			else if(deltay >= 0)
			zombie->y--;
			else
			zombie->y++;

			zombie->sprite.body = 3;
			zombie->sprite.legs = 8;
		}
	}
	else
	{
		if(deltay > 0)
		{
			if(!mapcollide(main, zombie->x + 3, zombie->y + 11))
			zombie->y--;
			else if(deltax >= 0)
			zombie->x--;
			else
			zombie->x++;

			zombie->sprite.body = 0;
			zombie->sprite.legs = 11;
		}
		else if(deltay < 0)
		{
			if(!mapcollide(main, zombie->x + 3, zombie->y + 14))
			zombie->y++;
			else if(deltax >= 0)
			zombie->x--;
			else
			zombie->x++;

			zombie->sprite.body = 1;
			zombie->sprite.legs = 11;
		}
	}

	//keep the animations constant when going diagonally
	if(abs(abs(deltax)-abs(deltay)) < 2) 
	{
		if(deltax > 0)
			zombie->sprite.legs = 5;
		else if(deltax < 0)
			zombie->sprite.legs = 8;

		if(deltay > 0)
			zombie->sprite.body = 0;
		else if(deltay < 0)
			zombie->sprite.body = 1;
	}
}

void burnzombie(ZombieStruct* zombie, MainStruct* main)
{
	world.picture[zombie->sprite.nrsprite]=zombie->sprite.nranim + 20 + (((zombie->kill - 3)>>2)&1);
	if(zombie->kill > 13)
		world.picture[zombie->sprite.nrsprite + 1]=zombie->sprite.nranim + 20 + (((zombie->kill - 3)>>2)&1);


	switch(zombie->sprite.body)
	{
	case 0:
		if(!mapcollide(main, zombie->x + 3, zombie->y + 11))
		zombie->y--;
		break;
	case 1:
		if(!mapcollide(main, zombie->x + 3, zombie->y + 14))
		zombie->y++;
		break;
	case 2:
		if(!mapcollide(main, zombie->x + 1, zombie->y + 13))
		zombie->x--;
		break;
	case 3:
		if(!mapcollide(main, zombie->x + 5, zombie->y + 13))
		zombie->x++;
		break;
	}

	if(++zombie->kill == ZOMBIEFIRE)
		zombie->kill = 3;
}

//All mighty zombie-super-AI-function
//returns true if the zombie found some tasty hero-brains
unsigned char handlezombie(ZombieStruct* zombie, PlayerStruct players[], MainStruct* main)
{
	int deltax[2]={8000,8000};
	int deltay[2]={8000,8000};
	unsigned char retvalue;
	retvalue = 0;

	//ouch a shotgun wound in my head!
	if(zombie->kill > 0 && zombie->kill < 4)
	{
		gorify(zombie);	
		return retvalue;
	}
	animchar(&zombie->sprite);
	
    if(z_online){
        int best=16000;
        for(uint8_t p=0;p<znet.players;p++){
            int x,y;if(!ZPlayerPosition(p,&x,&y))continue;
            x=zombie->x-x;y=zombie->y-y;
            int distance=abs(x)+abs(y);
            if(distance<best){best=distance;deltax[0]=x;deltay[0]=y;}
            if(p==znet.seat&&abs(x)<6&&abs(y)<7)retvalue=1;
        }
    }else for(uint8_t p=0;p<main->players;p++)if(players[p].life>0){
        deltax[p]=zombie->x-players[p].x;deltay[p]=zombie->y-players[p].y;
    }

	if(zombie->kill < 0) //if the zombie is rising from his grave
	{
		zombie->sprite.body = 0;
		zombie->sprite.legs = 10;
		zombie->kill++;
	}
	else if(zombie->kill > 3) //ARGH! THE HEAT!!
	{
		burnzombie(zombie, main);
	}
	else 
	{
		zombie->sprite.body = 0;
		zombie->sprite.legs = 0; 
		if(abs(deltax[0]) + abs(deltay[0]) < abs(deltax[1]) + abs(deltay[1]) || main->players == 1 || z_online)
			movezombie(zombie, main, deltax[0], deltay[0]);
		else
			movezombie(zombie, main, deltax[1], deltay[1]);
	}	

	//are we close enough for tasty brains?
	if(!z_online && abs(deltax[0]) < 6 && abs(deltay[0]) < 7)
		retvalue |= 1;
	if(!z_online && abs(deltax[1]) < 6 && abs(deltay[1]) < 7)
		retvalue |= 2;

	return retvalue;
}

//ABRA-KADABRA AND THERE WERE ZOMBIES
void summon(ZombieStruct* zombie, MainStruct* mains)
{
    MainStruct view;
    MainStruct *spawn=mains;
    if(z_online){
        if(world.local.life<=0){zombie->kill=3;return;}
        ZViewForPlayer(&view,0);spawn=&view;
    }
	int spawntile = findgrave(spawn);
    if(spawntile<0){zombie->kill=3;return;} //returns random tombstone tile.
	
	//calculate x and y position
	zombie->x = (((spawntile & 31) + 1) * TILE_WIDTH) - mains->x.s;
	zombie->y = (((spawntile >> 5) + 1) * TILE_HEIGHT) - mains->y.s;
    if(z_online){zombie->x+=view.x.p*48;zombie->y+=view.y.p*32;}

	//we want to spawn below the tombstone
	for(uint8_t tries=0;tries<16 && mapcollide(mains, zombie->x + 5, zombie->y + 13);tries++)
		zombie->y+=2;

	zombie->kill = -18;
    if(z_online)ZAuthoritySpawn(zombie-world.zombies);
	zombie->y++;

	//the zombie animation sprites are after the mainchar animations
	zombie->sprite.nranim = MAINCHAR_SIZE + 1;
	zombie->sprite.animcount = 1;
	zombie->sprite.speed = 1;
}


//CAN WE SUMMON UP SOME FORCES OF DARKNESS? MUAHAHAHAHHAHAHA
void ritual(ZombieStruct zombie[MAX_ZOMBIES], GameStruct* game, MainStruct *mains)
{
    if(z_online){
        if(world.local.life<=0)return;
        for(uint8_t i=0;i<8;i++)if(zombie[i].kill==3&&!world.authority.cooldown[i]&&!(world.authority.dirty&(1<<i))){summon(&zombie[i],mains);break;}
        return;
    }
	if(game->zombies < LOCAL_ZOMBIES) // Local play keeps its original population.
	{
		summon(&zombie[game->zombies], mains);

		zombie[game->zombies].sprite.nrsprite = zombie[(game->zombies)-1].sprite.nrsprite + 2;
		game->zombies++;
	}
	else //look for dead zombies in the array.
	{
		for(int i = 0; i < game->zombies; i++)
		{
			if(zombie[i].kill == 3)
			{	
				summon(&zombie[i], mains);
				break;
			}
		}
	}
}

//General zombie management.
void necromancer(ZombieStruct zombie[MAX_ZOMBIES], MainStruct *mains, GameStruct *game, PlayerStruct players[])
{
	unsigned char p;
	unsigned char hit = 0;
	int dx=0,dy=0;
    if(!z_online){
        uint16_t x=mains->x.p*48+mains->x.s,y=mains->y.p*32+mains->y.s;
        dx=x-world.zombie_scroll_x;dy=y-world.zombie_scroll_y;
        world.zombie_scroll_x=x;world.zombie_scroll_y=y;
    }

	//always update the scrolling positions and draw the zombies
	for(int i = 0; i < game->zombies; i++)
	{
			zombie[i].x-=dx;zombie[i].y-=dy;

            uint8_t distant=0;
            if(z_online){
                distant=1;
                for(uint8_t j=0;j<znet.players;j++){
                    int x,y;if(ZPlayerPosition(j,&x,&y)&&abs(zombie[i].x-x)<192&&abs(zombie[i].y-y)<256)distant=0;
                }
            }
			if(z_online ? distant : (zombie[i].y + mains->y.s < 0
			|| zombie[i].x + mains->x.s < 0
			|| zombie[i].y + mains->y.s > mains->y.TILE<<5
			|| zombie[i].x + mains->x.s > mains->x.TILE<<5))
			{if(z_online&&zombie[i].kill!=3)world.authority.dirty|=1<<i;zombie[i].kill = 3;}

			if(zombie[i].kill == 3)
				continue;

			
	}

	
	if((game->frames % 3) != 0) //don't handle the zombies every frame.
	{
		for(int i = 0; i < game->zombies; i++)
		{	
			if(zombie[i].kill!=3){
                hit |= handlezombie(&zombie[i], players, mains);
                if(z_online&&zombie[i].kill==3)world.authority.dirty|=1<<i;
            }
		}
	}
	else if(ZRandom()%1000 > 910) //handle spawning once every three frames
		ritual(zombie, game, mains);

	
	//have we managed to eat some tasty brains?
	for(p = 0; p < (z_online?1:mains->players); p++)
	{
		if((hit&(p+1)) && players[p].life > 0 && !(players[p].flags & PLAYERHURT))
		{
			players[p].life--;
			players[p].flags |= PLAYERHURT;
			players[p].hurtcount = 0;
			if(players[p].life <= 0) 
			{
				ZEffect(24,0x90,false);
				if(!z_online)players[p].x = players[p].y = DISABLED_SPRITE;
			}
			else
				ZEffect(23,0x90,false);
		}
	}
}
