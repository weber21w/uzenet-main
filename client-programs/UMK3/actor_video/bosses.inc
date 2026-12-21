/* This roster intentionally excludes bosses, palette clones and morphing. */
static void BossLeave(void){}
static NORMAL_ROM(__attribute__((noinline))) void BossEnter(void){for(u8 i=0;i<2;i++){mk_roster[i]=mk_fighter[i];}}
static void BossControls(void){}
static u8 BossPose(u8 i,MkCombatPose *p){return 0;}
static u8 BossActionPose(u8 i){return 0;}
static void ReptilePrepare(void){}
