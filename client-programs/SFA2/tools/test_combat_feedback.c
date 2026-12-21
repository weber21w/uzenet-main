/* Feedback tests include internal source so metered and ordinary sequence
 * actions can be distinguished without relying on the shared G_SUPER state. */
#include "../fifo_display/game.c"
#include <assert.h>
#include <stdio.h>
static void reset(unsigned identity){game_menu=game_campaign=game_opponent=0;game_player=identity;GameReset();}
int main(void){
 for(unsigned defense=0;defense<=32;defense++){
  for(unsigned base=0;base<IMPACT_DAMAGE_COLUMNS;base++)
   assert(ScaleImpactDamage(base,defense)==impact_damage[defense*IMPACT_DAMAGE_COLUMNS+base]);
  for(unsigned base=0;base<SPECIAL_DAMAGE_COLUMNS;base++)
   assert(ScaleImpactDamage(base,defense)==special_damage[defense*SPECIAL_DAMAGE_COLUMNS+base]);
 }
 /* Captured jab and guard: world centers (226,176) and (233,166).
  * The ROM allocates at (229,139), then applies (+2,+3) or (+2,-1).
  * Select equivalent cosmetic jitter samples and compare the scaled origin. */
 OriginalOrigin attack_origin={201,0,0}, hurt_origin={233,0,1};
 OriginalBox attack_box={25,60,12,12}, hurt_box={0,70,12,12};
 for(unsigned blocked=0;blocked<2;blocked++){
  reset(0);game.tick=blocked?151:137;
  assert(SparkOverlap(1,&attack_origin,&attack_box,&hurt_origin,&hurt_box));
  assert(spark_x[1]==184&&spark_height[1]==(blocked?45:42));
  int16_t x=spark_x[1];uint8_t height=spark_height[1];
  hurt_origin.x=300;
  assert(!SparkOverlap(1,&attack_origin,&attack_box,&hurt_origin,&hurt_box));
  assert(spark_x[1]==x&&spark_height[1]==height);
  hurt_origin.x=233;
 }
 for(unsigned side=0;side<2;side++)for(unsigned a=1;a<=5;a++)for(unsigned b=1;b<=5;b++){
  reset(0);game.fighter[0].x=10;game.fighter[1].x=300;
  game.projectile[0]=(Projectile){150,a,side,255};game.projectile[1]=(Projectile){151,b,!side,255};
  GameStep(0,0);unsigned n=a<b?a:b;
  assert(game.projectile[0].active==a-n&&game.projectile[1].active==b-n);
 }
 for(unsigned id=0;id<13;id++)for(unsigned metered=0;metered<2;metered++){
  reset(id);game.fighter[0].state=metered||id>=2?G_SUPER:G_PUNCH;
  sequence_action[0].level=metered?32:0;game.fighter[1].hp=1;
  NormalImpact hit={0};hit.strength=1;
  Strike(1,0,10,0,0,0,&hit,0,0);
  assert(game_super_ko==(metered?150:0));assert(game_sfx[1]==(SFX_SPARK|SFX_HIT_MED));
  assert(game_sfx[0]==(metered?SFX_SUPER_KO:SFX_NONE));
 }
 /* A super shot retains ownership after its caster has returned to idle. */
 reset(0);shot_super=1;game.fighter[1].hp=1;
 NormalImpact projectile_hit={0};projectile_hit.strength=1;
 Strike(1,0,10,0,3,0,&projectile_hit,0,0);assert(game_super_ko==150);
 GameStep(0,0);assert(game_super_ko==149&&!game_sfx[0]);
 for(unsigned remaining=149;remaining;remaining--){
  assert(game_super_ko==remaining);GameStep(0,0);
 }
 assert(!game_super_ko);
 for(unsigned i=0;i<2;i++)for(unsigned level=1;level<=3;level++){
  reset(0);game.super[i]=level*48-1;GainSuper(i,1);
  assert(game_meter_event==(1<<i)&&game_meter_flash[i]==32);
  GameStep(0,0);assert(game_meter_flash[i]==31&&!game_meter_event);
 }
 for(unsigned blocked=0;blocked<2;blocked++)for(unsigned strength=0;strength<3;strength++){
  reset(0);NormalImpact hit={0};hit.strength=strength;
  Strike(1,0,10,0,0,blocked?G_RIGHT:0,&hit,0,0);
  assert(game_sfx[1]==(SFX_SPARK|((blocked?SFX_BLOCK_LIGHT:SFX_HIT_LIGHT)+strength)));
 }
 reset(0);game.fighter[1].state=G_RISE;game.fighter[1].age=1;game.dizzy_pending=2;
 for(unsigned t=0;t<200&&game.fighter[1].state!=G_DIZZY;t++)GameStep(0,0);
 assert(game.fighter[1].state==G_DIZZY&&game_sfx[1]==SFX_DIZZY);
 GameStep(0,0);assert(!game_sfx[1]);
 /* Sonic Boom uses the same original 2, 2.5, 3 px/update, scaled 25/32. */
 for(unsigned strength=0;strength<3;strength++)for(unsigned face=0;face<2;face++){
  reset(3);game.fighter[0].state=game.fighter[1].state=G_RISE;
  game.fighter[0].age=game.fighter[1].age=255;
  game.projectile[0]=(Projectile){200,1,face,255};game.shot_strength[0]=strength;
  for(unsigned t=0;t<64;t++)GameStep(0,0);
  assert(game.projectile[0].x==200+(face?-1:1)*(100+25*(int)strength));
 }
 puts("PASS: 50 projectile clashes; all 13 ordinary/metered KO classifications; delayed super projectile KO; meter thresholds/flash; hit/block strength and ownership; dizzy edge; mirrored Sonic Boom speeds");
}
