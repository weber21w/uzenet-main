/* Exercise the private predicates used by the live battle loop. */
#include <assert.h>
#include <stdio.h>
#include "game/core.c"
#include "game/coop.h"
int main(void) {
    FILE *f=fopen("default/.build/hitbox_reference.bin","rb");assert(f);
    char magic[8];assert(fread(magic,1,8,f)==8&&!memcmp(magic,"GAWHIT2\0",8));
    unsigned count=fgetc(f),checks=0;assert(count==22);
    while(count--){
        int mode=fgetc(f),kind=fgetc(f),direction=fgetc(f);
        for(int y=-40;y<=40;y++)for(int x=-40;x<=40;x++){
            int expected=fgetc(f);assert(expected>=0);
            int actual=mode==1||mode==4?axe_contact(kind,direction,21,x,y):
                       mode==2?shot_contact(x,y):mode==3?pickup_contact(kind,x,y):body_contact(kind,x,y);
            if(actual!=expected){
                fprintf(stderr,"Collision mismatch mode %d kind %d dir %d at %d,%d: %d != %d\n",mode,kind,direction,x,y,actual,expected);
                return 1;
            }
            ++checks;
        }
    }
    for(unsigned direction=0;direction<4;direction++)for(unsigned field=0;field<24;field++){
        int expected=fgetc(f);assert(expected>=0);
        int x=direction==2?-16:direction==3?16:0;
        int y=direction==0?-16:direction==1?16:0;
        assert(axe_contact(32,direction,24-field,x,y)==expected);
    }
    assert(fgetc(f)==EOF);fclose(f);
    /* Verify the actual update loop uses the source window and does not
     * damage during a recovery pose. Freeze only the target's movement. */
    for(unsigned field=0;field<24;field++){
        Game g;game_reset(&g);g.direction=0;g.attack=25-field;g.invincible=255;
        g.enemies[0]=(Enemy){.x=136,.y=96,.kind=32,.hp=6,.drop=255};
        game_update(&g,0);
        assert(g.enemies[0].hp==(field>=3&&field<=9?4:6));
    }
    /* A guest creates a request through the actual swing path only while
     * the weapon is active. The authority still trusts that observation
     * after its own target moved away, and retries cannot damage twice. */
    for(unsigned field=0;field<24;field++){
        Game owner,guest;Coop host;uint8_t packet[COOP_PACKET],presence[4],n;
        game_reset(&owner);game_reset(&guest);
        owner.enemies[0]=(Enemy){.x=136,.y=96,.kind=32,.hp=6,.drop=255};
        coop_reset(&host,&owner,0);coop_reset(&coop,&guest,1);
        coop_announce(&host,&owner,presence);coop_presence(&coop,&guest,presence);
        coop_announce(&coop,&guest,presence);coop_presence(&host,&owner,presence);
        n=coop_packet(&host,&owner,packet);assert(coop_receive(&coop,&guest,packet,n));
        guest.direction=0;guest.attack=25-field;guest.invincible=255;
        game_update(&guest,0);
        unsigned active=field>=3&&field<=9;assert(coop.count==active);
        if(active){
            owner.enemies[0].x=220;owner.enemies[0].y=144;
            n=coop_packet(&coop,&guest,packet);assert(coop_receive(&host,&owner,packet,n));
            assert(owner.enemies[0].hp==4);
            assert(coop_receive(&host,&owner,packet,n)&&owner.enemies[0].hp==4);
        }else assert(owner.enemies[0].hp==6);
        assert(owner.health==24&&guest.health==24);
    }
    assert(checks==144342);
    /* Every supported reward can be collected with the active axe from
     * beyond walking reach, but windup/recovery cannot collect it. */
    for(unsigned loot=LOOT_HORN;loot<=LOOT_KEY;loot++)for(unsigned field=0;field<24;field++){
        Game g;game_reset(&g);g.direction=0;g.attack=25-field;g.health=g.mana=8;
        g.enemies[0]=(Enemy){.x=136,.y=88,.drop=loot,.stun=1,.decision=104};
        game_update(&g,0);
        unsigned active=field>=3&&field<=9;
        assert(g.enemies[0].drop==(active?0:loot));
        assert(!!(g.sounds&SFX_PICKUP)==active);
        if(active){
            assert(g.coins==(loot==LOOT_HORN?1:loot==LOOT_HORNS?5:0));
            assert(g.health==(loot==LOOT_HEALTH?16:loot==LOOT_FULL_HEALTH?24:8));
            assert(g.mana==(loot==LOOT_MAGIC?16:8));
            assert(g.keys==(loot==LOOT_KEY));
        }
    }
    /* Axe collection uses reliable personal receipts. A clock changes the
     * shared battle. Replayed delivery cannot grant a second reward. */
    for(unsigned loot=LOOT_HORN;loot<=LOOT_KEY;loot++){
        Game owner,guest;Coop host;uint8_t packet[COOP_PACKET],presence[4],n;
        game_reset(&owner);game_reset(&guest);owner.health=owner.mana=guest.health=guest.mana=8;
        owner.enemies[0]=(Enemy){.x=136,.y=88,.kind=32,.drop=loot,.stun=1,.decision=104};
        owner.enemies[1]=(Enemy){.x=200,.y=80,.kind=32,.hp=6};
        coop_reset(&host,&owner,0);coop_reset(&coop,&guest,1);
        coop_announce(&host,&owner,presence);coop_presence(&coop,&guest,presence);
        coop_announce(&coop,&guest,presence);coop_presence(&host,&owner,presence);
        n=coop_packet(&host,&owner,packet);assert(coop_receive(&coop,&guest,packet,n));
        guest.direction=0;guest.attack=21;game_update(&guest,0);
        assert(coop.count==1&&guest.coins==0&&guest.keys==0&&guest.health==8&&guest.mana==8);
        owner.enemies[0].x=220;owner.enemies[0].y=144;
        n=coop_packet(&coop,&guest,packet);assert(coop_receive(&host,&owner,packet,n));
        assert(!owner.enemies[0].drop);assert(coop_receive(&host,&owner,packet,n));
        n=coop_packet(&host,&owner,packet);assert(coop_receive(&coop,&guest,packet,n));
        Game awarded=guest;
        assert(!coop_receive(&coop,&guest,packet,n)&&!memcmp(&awarded,&guest,sizeof guest));
        assert(guest.coins==(loot==LOOT_HORN?1:loot==LOOT_HORNS?5:0));
        assert(guest.health==(loot==LOOT_HEALTH?16:loot==LOOT_FULL_HEALTH?24:8));
        assert(guest.mana==(loot==LOOT_MAGIC?16:8)&&guest.keys==(loot==LOOT_KEY));
        assert(owner.coins==0&&owner.keys==0&&owner.health==8&&owner.mana==8);
        if(loot==LOOT_FREEZE)assert(owner.enemies[1].drop==255&&guest.enemies[1].drop==255);
    }
    puts("PASS 144342 native enemy/shot/pickup/axe boundaries vs original code, all active windows, recovery immunity, axe-collected rewards and trusted guest swing requests");
    return 0;
}
