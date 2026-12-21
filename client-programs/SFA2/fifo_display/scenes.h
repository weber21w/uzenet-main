/* SPI storyboard player. Loading a different page bank/script also supports
 * endings without adding per-character presentation code to flash.
 * A zero wait returns to title; music 254 retains the current track. */
#include "scene_assets.h"
/* Disk loading and playback are mutually exclusive. A new SceneStart reads
 * the first record after loading, and the next loader initializes both words. */
typedef union {
    struct {u16 wait;u8 page,music;};
    struct {u16 step,fraction;} load;
} SceneRecord;
static SceneRecord scene_record;
#define load_step scene_record.load.step
#define load_fraction scene_record.load.fraction
static u8 scene_next,scene_skip,scene_music;
static void SceneRead(void){
    AudioRead(SCENE_SLOT+(u16)scene_next++*4,&scene_record,4);
    if(scene_record.music!=254)scene_music=scene_record.music;
}
static void SceneStart(u8 first,u8 skip){
    game_menu=4;scene_next=first;scene_skip=skip;SceneRead();
}
static void SceneTick(u16 input){
    u16 edge=input&~game.previous[0];game.previous[0]=input;
    if((edge&G_START)&&scene_next<=scene_skip)scene_next=scene_skip;
    else if(--scene_record.wait)return;
    SceneRead();
    if(!scene_record.wait){GameOpenTitle();game.previous[0]=input;}
}
