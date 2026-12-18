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

#include "Zombienator.h"
#include "zinput.h"
#include "znetwork.h"

static void initzombie(ZombieStruct* zombie, MainStruct* mains, char nrsprite)
{
	//Manual insertion of the first zombie
	zombie->x = 15;
	zombie->y = 15;
	zombie->kill = 3;

	//Sprites and animations, every zombie will copy this info.
	zombie->sprite.nrsprite = nrsprite;
	zombie->sprite.nranim = MAINCHAR_SIZE + 1;
	zombie->sprite.animcount = 1;
	zombie->sprite.speed = 1;
}

static void init(MainStruct *mains, PlayerStruct *players, char nrplayers, GameStruct *game, ZombieStruct zombie[MAX_ZOMBIES])
{


	mains->players = nrplayers;
	
	// Camera geometry used by movement and collision.
    mains->x.SCREENTILE=SCREEN_TILES_H; mains->x.TILE=TILE_WIDTH;
    mains->x.MEGATILE=TILE_WIDTH*MEGATILE_WIDTH; mains->x.MAP=MAP_MEGA_WIDTH; mains->x.MEGA=MEGATILE_WIDTH;
    mains->y.SCREENTILE=SCREEN_TILES_V; mains->y.TILE=TILE_HEIGHT;
    mains->y.MEGATILE=TILE_HEIGHT*MEGATILE_HEIGHT; mains->y.MAP=MAP_MEGA_HEIGHT; mains->y.MEGA=MEGATILE_HEIGHT;

	
	for(int p = 0; p < (z_online?1:mains->players); p++)
	{
		players[p].x = 72 + 10 * p;
		players[p].y = 166;

		//Main char sprites and guns
		players[p].sprite.nrsprite = 1 + 5 * p;
		players[p].sprite.animcount = 0;
		players[p].sprite.nranim = 1 + 22 * p;

		world.picture[players[p].sprite.nrsprite]=1 + 22 * p;
		world.picture[players[p].sprite.nrsprite+1]=11 + 22 * p;

		//Init the shots as well.
		for(int i = 0; i < 3; i++)
		{
			players[p].shots[i].sprite.nrsprite = players[p].sprite.nrsprite + 2 + i;	
			players[p].shots[i].sprite.nranim = 64;
			players[p].shots[i].x = players[p].shots[i].y = Z_SHOT_UNUSED;
			players[p].shots[i].kill = NOT_ZOMBIE;
			world.picture[players[p].shots[i].sprite.nrsprite] = GUN_SPRITE;
		}

		//init player variables
		players[p].life = 3;
		players[p].gundelay = 35;
				
		//init guns
		players[p].guns[0].ammo = 100;
		players[p].guns[0].delay = 35;
		players[p].guns[0].icon = 63;

		players[p].guns[1].ammo = 25;
		players[p].guns[1].delay = FLAMETHROWER_DELAY;
		players[p].guns[1].icon = 64;
	}

	//init various game variables
	game->zombies = z_online?ZOMBIES_PER_PLAYER:1;
	for(uint8_t i=0;i<game->zombies;i++)initzombie(&zombie[i],mains,11+2*i);

	return;
}

static void gameflags(GameStruct* game)
{
	if(game->flagcount < 235)
		game->flagcount++;

	if(game->flags & GAMEMULTIHO && game->flagcount >= SCORE_DELAY)
		game->flags &= ~GAMEMULTIHO;

	if(game->flags & GAMEMULTILO && game->flagcount >= SCORE_DELAY)
		game->flags &= ~GAMEMULTILO;

}

static void playerflags(PlayerStruct* player)
{
	if(player->conskills && player->flagcount >= SCORE_DELAY)
		player->conskills = 0;

	if(player->flags & PLAYERHURT && player->hurtcount >= HURT_DELAY)
		player->flags &= ~PLAYERHURT;

	if(player->hurtcount < HURT_DELAY)
		player->hurtcount++;

	if(player->flagcount < SCORE_DELAY)
		player->flagcount++;

	if(player->bouncecount < DEBOUNCE_DELAY)
		player->bouncecount++;
}

static int gameovermenu(GameStruct* game, PlayerStruct* player)
{
	game->flags |= GAMEPAUSED;


	if(player->life == 0)
	{
		switch(player->joypad&(BTN_SELECT|BTN_START|BTN_UP|BTN_DOWN))
		{
			case BTN_START:
			case BTN_SELECT:
					if(game->menupos == 0)
						return 1;
					else
						return 2;
				break;
			case BTN_UP:
			case BTN_DOWN:
					game->menupos = (game->menupos == 0) ? 1 : 0;
					player->life = -15;
				break;
		}
	}
	else
		player->life++;
	return 0;
}

static void inputanim(PlayerStruct* player)
{
	player->sprite.legs = 0;
	player->sprite.speed = 1;

	if(player->joypad&BTN_DOWN)
	{
		player->sprite.body = 0;
		player->sprite.legs = 20;
	}
	else if(player->joypad&BTN_UP)
	{
		player->sprite.body = 1;
		player->sprite.legs = 17;
	}
	
	if(player->joypad&BTN_LEFT)
	{
		player->sprite.body = 2;
		player->sprite.legs = 5;
	}
	else if(player->joypad&BTN_RIGHT)
	{
		player->sprite.body = 3;
		player->sprite.legs = 11;
	}
	
	switch(player->joypad&(BTN_B|BTN_X|BTN_Y|BTN_A))
	{
		case BTN_B:
				switch(player->sprite.body)
				{
					case 1:
						player->sprite.legs = 20;
						break;
					case 2:
						player->sprite.legs = 8;
						break;
					case 3:
						player->sprite.legs = 14;
						break;
				}
				player->sprite.body = 0;
			break;
		case BTN_X:
				if(player->sprite.body == 0)
					player->sprite.legs = 17;
				player->sprite.body = 1;
			break;
		case BTN_Y:
				if(player->sprite.body == 0)
					player->sprite.legs = 17;
				if(player->sprite.body == 3)
				{
					player->sprite.speed = -1;
					player->sprite.legs = 5;
				}
				player->sprite.body = 2;
			break;
		case BTN_A:
				if(player->sprite.body == 0)
					player->sprite.legs = 17;
				if(player->sprite.body == 2)
				{
					player->sprite.speed = -1;
					player->sprite.legs = 11;
				}
				player->sprite.body = 3;
			break;
	}
	
    if (player->aim & Z_AIM_MOUSE) {
        static const uint8_t facing[4] PROGMEM = {3, 0, 2, 1};
        player->sprite.body = pgm_read_byte(facing + (((player->aim + 8) & 63) >> 4));
    }
	animchar(&(player->sprite));
}

static void singlemove(PlayerStruct* player, MainStruct* mains)
{
	if(player->joypad&BTN_DOWN && !mapcollide(mains, player->x + 3, player->y + 14))
		scrollchar(true, &(mains->y), &(player->y));

	else if(player->joypad&BTN_UP && !mapcollide(mains, player->x + 3, player->y + 11))
		scrollchar(false, &(mains->y), &(player->y));

	if(player->joypad&BTN_LEFT && !mapcollide(mains, player->x + 1, player->y + 13))
		scrollchar(false, &(mains->x), &(player->x));

	else if(player->joypad&BTN_RIGHT && !mapcollide(mains, player->x + 5, player->y + 13))
		scrollchar(true, &(mains->x), &(player->x));


}

static void multimove(PlayerStruct players[2], MainStruct* mains)
{
	for(int p = 0; p < 2; p++)
	{
		if(players[p].joypad&BTN_DOWN && !mapcollide(mains, players[p].x + 3, players[p].y + 14))
		{
			if(players[1 - p].y > (mains->y.TILE<<3))
			{
				if(scrollchar(true, &(mains->y), &(players[p].y)))
					players[1 - p].y--;
			}
			else
				movechar(true, &(players[p].y), &(mains->y));
		}
		else if(players[p].joypad&BTN_UP && !mapcollide(mains, players[p].x + 3, players[p].y + 11))
		{
			if(players[1 - p].y <(mains->y.SCREENTILE - 6) * mains->y.TILE)
			{
				if(scrollchar(false, &(mains->y), &(players[p].y)))
					players[1 - p].y++;
			}
			else
				movechar(false, &(players[p].y), &(mains->y));
		}

		if(players[p].joypad&BTN_LEFT && !mapcollide(mains, players[p].x + 1, players[p].y + 13))
		{
			if(players[1 - p].x < (mains->x.SCREENTILE - 6) * mains->x.TILE)
			{
				if(scrollchar(false, &(mains->x), &(players[p].x)))
					players[1 - p].x++;
			}
			else
				movechar(false, &(players[p].x), &(mains->x));
		}
		else if(players[p].joypad&BTN_RIGHT && !mapcollide(mains, players[p].x + 5, players[p].y + 13))
		{
			if(players[1 - p].x > (mains->x.TILE<<3))
			{
				if(scrollchar(true, &(mains->x), &(players[p].x)))
					players[1 - p].x--;
			}
			else
				movechar(true, &(players[p].x), &(mains->x));
		}


	}
}

static void online_move(PlayerStruct *p,MainStruct *m){
    if(p->life<=0)return;
    if((p->joypad&BTN_DOWN)&&!mapcollide(m,p->x+3,p->y+14))p->y++;
    else if((p->joypad&BTN_UP)&&!mapcollide(m,p->x+3,p->y+11))p->y--;
    if((p->joypad&BTN_LEFT)&&!mapcollide(m,p->x+1,p->y+13))p->x--;
    else if((p->joypad&BTN_RIGHT)&&!mapcollide(m,p->x+5,p->y+13))p->x++;
}

/* These phases operate only on world. Presentation can be skipped entirely
 * while replaying late input; hardware input is never read during a tick. */
static uint8_t match_controls(void)
{
    GameStruct *g=&world.game;
    PlayerStruct *p=world.players;
    uint16_t buttons=p[0].joypad | (world.mains.players==2 ? p[1].joypad : 0);
    if(p[0].life<=0 && (world.mains.players==1 || p[1].life<=0)){
        if(z_online){
            g->flags|=GAMEPAUSED;
            if((buttons&BTN_START) && g->flagcount>=DEBOUNCE_DELAY)
                ZBegin(2,world.random);
        }else{
            uint8_t choice=gameovermenu(g,p);
            if(choice)return choice==1 ? world.mains.players : 3;
        }
    }else if((buttons&BTN_SELECT) && g->flagcount>=DEBOUNCE_DELAY){
        g->flagcount=0;
        g->flags^=GAMEPAUSED;
    }
    return 0;
}

static void update_weapons(void)
{
    for(uint8_t i=0;i<(z_online?1:world.mains.players);i++){
        PlayerStruct *p=&world.players[i];
        if(p->life>0){
            inputanim(p);
            if((p->joypad&BTN_SL) && p->bouncecount>=DEBOUNCE_DELAY){
                changegun(p);
                p->bouncecount=0;
            }
            if(p->joypad&BTN_SR)shoot(p);
        }
        if(p->gundelay<255)p->gundelay++;
        handleshot(&world.mains,&world.game,p,world.zombies);
    }
}

uint8_t ZStep(uint16_t p0,uint16_t p1)
{
    if(z_online){ZOnlineStep(p0);return 0;}
    ZDecodeInput(0,p0);
    ZDecodeInput(1,p1);
    gameflags(&world.game);
    for(uint8_t i=0;i<world.mains.players;i++)playerflags(&world.players[i]);
    uint8_t next=match_controls();
    if(next)return next;

    if(!(world.game.flags&GAMEPAUSED)){
        world.mains.x.scrolled=world.mains.y.scrolled=0;
        if(world.mains.players==2 && world.players[0].life>0 && world.players[1].life>0)
            multimove(world.players,&world.mains);
        else
            singlemove(&world.players[world.players[0].life<=0],&world.mains);

        /* Same order in one-player and two-player games. Camera movement is
         * complete before new projectiles capture its current offset. */
        update_weapons();
        necromancer(world.zombies,&world.mains,&world.game,world.players);
        powerupper(&world.mains,&world.game,world.players);
        ZUpdatePickups(&world.mains,&world.game);
    }
    world.game.frames++;
    return 0;
}

void ZBegin(uint8_t players,uint32_t seed){
    memset(&world,0,sizeof world);
    /* init no longer chooses the RNG seed or touches presentation. */
    init(&world.mains,world.players,players,&world.game,world.zombies);
    ZSeed(seed);z_redraw=1;
}

void ZRespawnLocal(void){
    /* Reset only the local player. Preserve generations and queued peer events. */
    PlayerStruct *p=&world.local;memset(p,0,sizeof *p);
    p->life=3;p->x=72+10*znet.seat;p->y=166;p->gundelay=35;
    p->sprite.nrsprite=1;p->sprite.nranim=1+22*(znet.seat&1);
    world.picture[1]=p->sprite.nranim;world.picture[2]=p->sprite.nranim+10;
    for(uint8_t i=0;i<3;i++){
        p->shots[i].x=p->shots[i].y=Z_SHOT_UNUSED;p->shots[i].sprite.nrsprite=3+i;
        p->shots[i].sprite.nranim=64;p->shots[i].kill=NOT_ZOMBIE;world.picture[3+i]=GUN_SPRITE;
    }
    p->guns[0]=(GunStruct){63,100,35};p->guns[1]=(GunStruct){64,25,FLAMETHROWER_DELAY};
}
void ZOnlineStep(uint16_t input){
    ZDecodeInput(0,input);gameflags(&world.game);playerflags(&world.local);
    if(world.local.life<=0){
        uint16_t score=world.local.killz;ZRespawnLocal();world.local.killz=score;
        world.local.flags|=PLAYERHURT;world.game.flagcount=0;
    }
    world.mains.x.scrolled=world.mains.y.scrolled=0;
    online_move(&world.local,&world.mains);update_weapons();
    necromancer(world.zombies,&world.mains,&world.game,world.players);
    powerupper(&world.mains,&world.game,world.players);ZUpdatePickups(&world.mains,&world.game);
    ZAuthorityTick();world.game.frames++;
}
