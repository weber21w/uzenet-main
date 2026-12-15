/* Compile the actual C game as the independent reference. Unused renderer,
 * kernel and transport sections are discarded from this standalone ROM. */
#define JNB_HOST_TEST 1
#define JNB_ASM_GAME 0
#define JNB_AVR_INPUT_TEST 1
#include <string.h>
#define JnbBanAtCell ReferenceCell
#define JnbBanAtPixel ReferencePixel
#define JnbPlayerImage ReferenceImage
#include "../JumpnBump.c"
#undef JnbBanAtCell
#undef JnbBanAtPixel
#undef JnbPlayerImage
extern u8 JnbBanAtCell(u8,u8);
extern u8 JnbBanAtPixel(s16,s16);
extern u8 JnbPlayerImage(const player_t *);
/* Match the previous production build's already-optimized terrain and X
 * integration when measuring the remaining C control logic. */
#undef BAN
#define BAN(x,y) JnbBanAtPixel((s16)(x),(s16)(y))
#define jump_input BaselineJump
#define move_x_collide BaselineWall
#define contact_flags BaselineContacts
#define move_y_collide BaselineVertical
#define integrate_x JnbIntegrateX
#include "../gameplay/jnb_physics_ref.inc"
#undef jump_input
#undef move_x_collide
#undef contact_flags
#undef move_y_collide
#undef integrate_x
/* Compare dispatch against the previous C orchestration with the same
 * already-optimized motion and animation kernels on both sides. */
#define player_step BaselineStep
#define horizontal_input JnbPlayerHorizontal
#define jump_input JnbPlayerJump
#define move_x_collide JnbMoveXCollide
#define move_y_collide JnbMoveYCollide
#define contact_flags JnbPlayerContacts
#define tick_anim JnbTickAnimation
#include "../gameplay/jnb_step_ref.inc"
#undef player_step
#undef horizontal_input
#undef jump_input
#undef move_x_collide
#undef move_y_collide
#undef contact_flags
#undef tick_anim
#define resolve_players BaselineResolve
#define pair_response JnbPairResponse
#include "../gameplay/jnb_resolve_ref.inc"
#undef resolve_players
#undef pair_response
static u8 AsmBotRand(void){return JnbBotRandom();}
#define bot_rand AsmBotRand
#define bot_hold_step JnbBotHold
#define bot_decide JnbBotDecide
#define bot_input PreviousBotInput
#include "../gameplay/jnb_bot_input_ref.inc"
#undef bot_decide
#undef bot_input
#define AsmBotInput JnbBotInput
#define bot_target JnbBotTarget
#define bot_decide BaselineBotDecide
#define bot_input BaselineBotInput
#include "../gameplay/jnb_bot_decide_ref.inc"
#undef bot_rand
#undef bot_target
#undef bot_hold_step
#undef bot_decide
#undef bot_input
#define bot_input JnbBotInput
#define collect_input BaselineCollectInput
#define apply_input_pads BaselineApplyInputPads
#include "../gameplay/jnb_input_ref.inc"
#undef bot_input
#undef collect_input
#undef apply_input_pads
#define player_step JnbStepPlayerCore
#define dispatch_player_events BaselineDispatchEvents
#define step_players BaselineStepPlayers
#define update_spring BaselineUpdateSpring
#include "../gameplay/jnb_dispatch_ref.inc"
#undef player_step
#undef dispatch_player_events
#undef step_players
#undef update_spring
extern u8 JnbCheckCoreAbi(void (*fn)(void),u16 arg0,u16 arg1);
extern u8 JnbCheckCoreAbi3(void (*fn)(void),u16 arg0,u16 arg1,u16 arg2);
extern u16 JnbMeasureCoreCall(void (*fn)(void),u16 arg0,u16 arg1,u16 arg2);
#define CLOCK3(fn,a,b,c) JnbMeasureCoreCall((void (*)(void))(fn),(u16)(a),(u16)(b),(u16)(c))
#define CLOCK(fn,a,b) CLOCK3(fn,a,b,0)
extern u16 JnbMeasureCoreCall4(void (*fn)(void),u16,u16,u16,u16);
extern u8 JnbCheckCoreAbi4(void (*fn)(void),u16,u16,u16,u16);
#define CLOCK4(fn,a,b,c,d) JnbMeasureCoreCall4((void (*)(void))(fn),(u16)(a),(u16)(b),(u16)(c),(u16)(d))
volatile u8 core_result;
volatile u32 core_cases;
/* First twenty totals: cell, pixel, animation, image, random, horizontal,
 * integrate X, jump, walls, contacts (assembly then independent C).
 * 20..22: jump/walls/contacts C with production assembly terrain/X.
 * 23..25: vertical assembly, independent C, production-terrain C.
 * 26..29: pair response and stomp state (assembly then C).
 * 30..31: complete player-step core, assembly and C with the same kernels.
 * 32..33: collision traversal, assembly and C with the same pair kernel.
 * 34..39: bot RNG, nearest target, hold (assembly then C).
 * 40..41: complete bot input, assembly and previous C driver with ASM policy.
 * 42..43: tactical policy, assembly and C with the same helpers.
 * 44..47: local/network input, assembly and C with the same bot driver.
 * 48..53: spring clock, player traversal and event dispatch (assembly then C). */
volatile u32 core_clocks[54];
extern u16 JnbMeasureCoreCall5(void (*fn)(void),u16,u16,u16,u16,u16);
extern u8 JnbCheckCoreAbi5(void (*fn)(void),u16,u16,u16,u16,u16);
#define CLOCK5(fn,a,b,c,d,e) JnbMeasureCoreCall5((void (*)(void))(fn),(u16)(a),(u16)(b),(u16)(c),(u16)(d),(u16)(e))
static void check(u8 valid,u8 error){
    if(!valid){core_result=error;for(;;);}
    u8 zero;__asm__ volatile("mov %0,__zero_reg__":"=r"(zero));
    if(zero){core_result=99;for(;;);}
    core_cases++;
}
static u16 input_joy[4],input_read_order;
static void resolver_scene(player_t *p,u8 scene,u8 dead,u8 team);
static u8 dispatch_count,dispatch_log[64];
static u8 dispatch_spawn_asm;
static void dispatch_record(u8 event){
    dispatch_log[dispatch_count++]=event;
    dispatch_log[dispatch_count++]=jnb_spring_frame;
    dispatch_log[dispatch_count++]=spring_tick;
}
static void dispatch_spawn(u8 idx){
    dispatch_record(128|idx);
    if(dispatch_spawn_asm)JnbChooseSpawn(idx,&lfsr_seed);else choose_spawn(idx);
}
static void dispatch_sound(u8 code){dispatch_record(code);}
static void dispatch_reset(void){dispatch_count=0;memset(dispatch_log,0xa7,sizeof dispatch_log);}
static void dispatch_tests(void){
    for(u16 frame=0;frame<256;frame++)for(u16 tick=0;tick<256;tick++){
        jnb_spring_frame=frame;spring_tick=tick;
        core_clocks[48]+=CLOCK(JnbUpdateSpring,0,0);
        u8 f=jnb_spring_frame,t=spring_tick;
        jnb_spring_frame=frame;spring_tick=tick;
        core_clocks[49]+=CLOCK(update_spring,0,0);
        check(f==jnb_spring_frame && t==spring_tick,100);
    }
    player_t saved[4],expected[4];u8 log[64];
    for(u16 events=0;events<256;events++)for(u8 idx=0;idx<4;idx++){
        resolver_scene(player,1,15,0);player_enabled=15;teams=0xe4;
        memcpy(saved,player,sizeof saved);u16 initial=events*257u+idx;
        lfsr_seed=initial;jnb_spring_frame=events%8;spring_tick=events;dispatch_reset();dispatch_spawn_asm=0;
        core_clocks[53]+=CLOCK4(dispatch_player_events,idx,events,dispatch_spawn,dispatch_sound);
        u16 seed=lfsr_seed;u8 f=jnb_spring_frame,t=spring_tick,count=dispatch_count;
        memcpy(expected,player,sizeof expected);memcpy(log,dispatch_log,sizeof log);
        memcpy(player,saved,sizeof saved);lfsr_seed=initial;
        jnb_spring_frame=events%8;spring_tick=events;dispatch_reset();dispatch_spawn_asm=1;
        core_clocks[52]+=CLOCK4(JnbDispatchPlayerEvents,idx,events,dispatch_spawn,dispatch_sound);
        check(seed==lfsr_seed && f==jnb_spring_frame && t==spring_tick && count==dispatch_count && !memcmp(log,dispatch_log,sizeof log) && !memcmp(expected,player,sizeof expected),101);
    }
    for(u16 v=0;v<4096;v++){
        resolver_scene(player,v&3,(v>>4)&15,v);
        for(u8 k=0;k<4;k++){player[k].respawn_timer=(v+k)&3;player[k].pad=v+k*19;}
        player_enabled=v&15;teams=0xe4;u16 initial=v+1;
        memcpy(saved,player,sizeof saved);lfsr_seed=initial;
        jnb_spring_frame=v%8;spring_tick=v;dispatch_reset();dispatch_spawn_asm=0;
        step_players(player_enabled,dispatch_spawn,dispatch_sound);
        u16 seed=lfsr_seed;u8 f=jnb_spring_frame,t=spring_tick,count=dispatch_count;
        memcpy(expected,player,sizeof expected);memcpy(log,dispatch_log,sizeof log);
        memcpy(player,saved,sizeof saved);lfsr_seed=initial;
        jnb_spring_frame=v%8;spring_tick=v;dispatch_reset();dispatch_spawn_asm=1;
        core_clocks[50]+=CLOCK3(JnbStepPlayers,player_enabled,dispatch_spawn,dispatch_sound);
        check(seed==lfsr_seed && f==jnb_spring_frame && t==spring_tick && count==dispatch_count && !memcmp(log,dispatch_log,sizeof log) && !memcmp(expected,player,sizeof expected),102);
        memcpy(player,saved,sizeof saved);lfsr_seed=initial;
        jnb_spring_frame=v%8;spring_tick=v;dispatch_reset();dispatch_spawn_asm=0;
        core_clocks[51]+=CLOCK3(BaselineStepPlayers,player_enabled,dispatch_spawn,dispatch_sound);
        check(seed==lfsr_seed && f==jnb_spring_frame && t==spring_tick && count==dispatch_count && !memcmp(log,dispatch_log,sizeof log) && !memcmp(expected,player,sizeof expected),103);
    }
    for(u8 mask=0;mask<4;mask++){
        player_enabled=mask==0?0:mask==1?15:mask==2?5:10;
        dispatch_reset();
        check(JnbCheckCoreAbi3((void (*)(void))JnbStepPlayers,player_enabled,(u16)dispatch_spawn,(u16)dispatch_sound),104);
    }
    dispatch_reset();
    check(JnbCheckCoreAbi4((void (*)(void))JnbDispatchPlayerEvents,0,31,(u16)dispatch_spawn,(u16)dispatch_sound),105);
    check(JnbCheckCoreAbi((void (*)(void))JnbUpdateSpring,0,0),106);
}
u16 ReadJoypad(u8 port){
    input_read_order=(input_read_order<<4)|(port+1);
    return input_joy[port];
}
static void input_tests(void){
    player_t saved[4],expected[4];
    u8 hold[4],roam[4],dist[4],eh[4],er[4],ed[4],pads[4];
    for(u8 network=0;network<2;network++)for(u16 v=0;v<4096;v++){
        resolver_scene(player,v&3,v>>4,v);
        for(u8 k=0;k<4;k++){
            player[k].pad=v+k*37;player[k].state=(v>>(k&3));
            bot_hold[k]=(v&256)?0:(v+k)&15;bot_roam[k]=v+k;bot_dist[k]=v+k*13;
            input_joy[k]=0xa500u|((v+k*71)&255);pads[k]=(v+k*53)&255;
        }
        u8 human_mask=v>>4;player_enabled=v&15;
        bot_enabled=network?(~human_mask&15):((v>>4)&15);
        memcpy(saved,player,sizeof saved);memcpy(hold,bot_hold,4);memcpy(roam,bot_roam,4);memcpy(dist,bot_dist,4);
        bot_seed=v;input_read_order=0;
        if(network)apply_input_pads(pads,human_mask);else collect_input();
        u16 seed=bot_seed,order=input_read_order;
        memcpy(expected,player,sizeof expected);memcpy(eh,bot_hold,4);memcpy(er,bot_roam,4);memcpy(ed,bot_dist,4);
        memcpy(player,saved,sizeof saved);memcpy(bot_hold,hold,4);memcpy(bot_roam,roam,4);memcpy(bot_dist,dist,4);
        bot_seed=v;input_read_order=0;
        if(network)core_clocks[46]+=CLOCK(JnbApplyInputPads,pads,human_mask);
        else core_clocks[44]+=CLOCK(JnbCollectInput,0,0);
        check(seed==bot_seed && order==input_read_order && !memcmp(player,expected,sizeof expected) && !memcmp(bot_hold,eh,4) && !memcmp(bot_roam,er,4) && !memcmp(bot_dist,ed,4),95);
        memcpy(player,saved,sizeof saved);memcpy(bot_hold,hold,4);memcpy(bot_roam,roam,4);memcpy(bot_dist,dist,4);
        bot_seed=v;input_read_order=0;
        if(network)core_clocks[47]+=CLOCK(BaselineApplyInputPads,pads,human_mask);
        else core_clocks[45]+=CLOCK(BaselineCollectInput,0,0);
        check(seed==bot_seed && order==input_read_order && !memcmp(player,expected,sizeof expected) && !memcmp(bot_hold,eh,4) && !memcmp(bot_roam,er,4) && !memcmp(bot_dist,ed,4),96);
    }
    for(u8 mask=0;mask<4;mask++){
        player_enabled=mask==0?0:15;bot_enabled=mask==2?15:mask==3?10:0;
        check(JnbCheckCoreAbi((void (*)(void))JnbCollectInput,0,0),97);
        check(JnbCheckCoreAbi((void (*)(void))JnbApplyInputPads,(u16)pads,mask==0?0:mask==1?15:mask==2?3:10),98);
    }
}
static void motion_tests(void){
    u8 seen[125]={0},count=0; s16 xs[125],ys[125];
    for(s16 y=-32;y<=272;y+=16)for(s16 x=-16;x<368;x++){
        u8 key=ReferencePixel(x,y+16)+5*ReferencePixel(x+8,y+16)+25*ReferencePixel(x+15,y+16);
        if(!seen[key]){seen[key]=1;xs[count]=x;ys[count++]=y;}
    }
    const s16 extremes[]={-32768,-32767,-1000,1000,32751,32752,32760,32767};
    for(u8 surface=0;surface<count;surface++)for(u16 v=0;v<265;v++)
    for(u8 pad=0;pad<4;pad++)for(u8 face=0;face<2;face++)for(u8 phase=0;phase<4;phase++){
        player_t p,q;memset(&p,0xa7,sizeof p);
        p.x_add=v<257?(s16)v-128:extremes[v-257];
        p.pad=0x3f|(pad&1?BTN_LEFT:0)|(pad&2?BTN_RIGHT:0);
        p.state=0xa6|face;p.anim=(v%7)|((phase&1)<<4);p.anim_tick=v;
        q=p;jnb_frame_counter=phase;
        JnbPlayerHorizontal(&p,xs[surface],ys[surface]);horizontal_input(&q,xs[surface],ys[surface]);
        check(!memcmp(&p,&q,sizeof p),30);
    }
    const s16 velocities[]={-32768,-391,-96,-16,-1,0,1,16,96,391,32767};
    for(u32 x=0;x<65536;x++)for(u8 v=0;v<sizeof velocities/sizeof velocities[0];v++){
        player_t p,q;memset(&p,0xa7,sizeof p);p.x=x;p.x_add=velocities[v];q=p;
        JnbIntegrateX(&p);integrate_x(&q);check(!memcmp(&p,&q,sizeof p),31);
    }
}
static void contact_tests(void){
    const s16 speeds[]={-32768,-273,-192,-33,-32,-1,0,96,32767};
    /* Every map region, both fractional edge extremes, wall/spring/ice/water
     * transitions, both jump buttons and unrelated state/structure bytes. */
    for(s16 y=-32;y<288;y+=4)for(s16 x=-16;x<368;x+=4)
    for(u8 variant=0;variant<8;variant++){
        player_t p,q;memset(&p,0xa7,sizeof p);
        p.x=x*64+(variant&1?63:0);p.y=y*64+(variant&2?63:0);
        p.x_add=speeds[variant];p.y_add=speeds[variant];
        p.state=(x+y+variant*37)&255;p.anim=variant%7;p.anim_tick=variant*31;
        p.pad=(variant&1?BTN_B:0)|(variant&2?BTN_UP:0);q=p;
        u8 a=JnbPlayerJump(&p,x,y),b=jump_input(&q,x,y);
        check(a==b && !memcmp(&p,&q,sizeof p),32);
        p=q;JnbMoveXCollide(&p);move_x_collide(&q);
        check(!memcmp(&p,&q,sizeof p),33);
        p=q;JnbPlayerContacts(&p);contact_flags(&q);
        check(!memcmp(&p,&q,sizeof p),34);
    }
    /* Entire signed speed domain for jump cuts, and signed position domains
     * for collision/contact lookup. Preserve flags and all guard bytes. */
    for(u32 value=0;value<65536;value++)for(u8 flags=0;flags<4;flags++){
        player_t p,q;memset(&p,0xa7,sizeof p);p.y_add=value;p.pad=0;
        p.state=(value&159)|(flags&1?STATE_IN_WATER:0)|(flags&2?STATE_JUMP_ABORT:0);q=p;
        check(JnbPlayerJump(&p,0,0)==jump_input(&q,0,0) && !memcmp(&p,&q,sizeof p),35);
        if(flags)continue;
        p.x=value;p.y=(u16)(value*25173u+13849u);p.x_add=speeds[value%9];q=p;
        JnbMoveXCollide(&p);move_x_collide(&q);check(!memcmp(&p,&q,sizeof p),36);
        p=q;JnbPlayerContacts(&p);contact_flags(&q);check(!memcmp(&p,&q,sizeof p),37);
    }
}
static void vertical_tests(void){
    const s16 speeds[]={-32768,-32767,-391,-273,-192,-65,-64,-2,-1,0,31,32,63,319,320,32767};
    for(s16 y=-32;y<288;y+=4)for(s16 x=-16;x<368;x+=4)
    for(u8 variant=0;variant<16;variant++){
        player_t p,q;memset(&p,0xa7,sizeof p);
        p.x=x*64+(variant&1?63:0);p.y=y*64+(variant&2?63:0);
        p.y_add=speeds[variant];p.state=(x+y+variant*37)&255;
        p.anim=(variant%7)|((variant&3)<<4);p.anim_tick=variant*31;q=p;
        jnb_frame_counter=variant;
        u8 a=JnbMoveYCollide(&p),b=move_y_collide(&q);
        check(a==b && !memcmp(&p,&q,sizeof p),40);
    }
    /* Hold the post-integration collision point fixed while sweeping every
     * signed incoming speed. Include deep water, spring/ice edges, and air. */
    s16 xs[4]={-16,0,0,0},ys[4]={-32,0,0,0};u8 found=1;
    for(s16 y=0;y<272;y++)for(s16 x=0;x<352;x++){
        if(!(found&2) && ReferencePixel(x+8,y+8)==BAN_WATER &&
           ReferencePixel(x,y)==BAN_WATER && ReferencePixel(x+15,y)==BAN_WATER){xs[1]=x;ys[1]=y;found|=2;}
        if(!(found&4) && ReferencePixel(x+8,y+15)==BAN_SPRING){xs[2]=x;ys[2]=y;found|=4;}
        if(!(found&8) && ReferencePixel(x,y+15)==BAN_ICE){xs[3]=x;ys[3]=y;found|=8;}
    }
    check(found==15,41);
    for(u32 v=0;v<65536;v++)for(u8 spot=0;spot<4;spot++){
        player_t p,q;memset(&p,0xa7,sizeof p);
        p.x=xs[spot]*64+(v&63);p.y_add=v;
        p.y=(s16)((u16)(ys[spot]*64+(v&63))-(u16)v);
        p.state=v>>8;p.anim=(v%7)|((v&3)<<4);p.anim_tick=v;q=p;
        jnb_frame_counter=v;
        u8 a=JnbMoveYCollide(&p),b=move_y_collide(&q);
        check(a==b && !memcmp(&p,&q,sizeof p),42);
    }
}
static void collision_tests(void){
    const s16 speeds[]={-32768,-768,-1,0,1,255,768,32767};
    for(u32 value=0;value<65536;value++)for(u8 variant=0;variant<4;variant++){
        player_t a,b,c,d;memset(&a,0xa7,sizeof a);memset(&b,0x5c,sizeof b);
        a.x=(variant&1)?1000:2000;b.x=(variant&1)?2000:1000;
        a.y=value;b.y=0;a.x_add=speeds[value&7];b.x_add=speeds[(value>>3)&7];
        a.y_add=variant&1?-1:0;b.y_add=variant&2?-32768:32767;c=a;d=b;
        u8 actual=JnbPairResponse(&a,&b),expected=pair_response(&c,&d);
        check(actual==expected && !memcmp(&a,&c,sizeof a) && !memcmp(&b,&d,sizeof b),50);
        a=c;b=d;a.x=value;b.x=(u16)(value*25173u+13849u);
        if(variant==3)b.x=a.x;
        a.y=b.y=123;a.x_add=value;b.x_add=speeds[(value+variant)&7];c=a;d=b;
        actual=JnbPairResponse(&a,&b);expected=pair_response(&c,&d);
        check(actual==expected && !memcmp(&a,&c,sizeof a) && !memcmp(&b,&d,sizeof b),51);
    }
    for(u32 value=0;value<65536;value++)for(u8 protected=0;protected<2;protected++){
        player_t a,b,c,d;memset(&a,0xa7,sizeof a);memset(&b,0x5c,sizeof b);
        a.y_add=value;a.bumps=value%3?254:255;
        b.state=(value&127)|(protected?STATE_INVINCIBLE:0);
#if !JNB_AUDIO
        for(u8 k=0;k<4;k++)a.bumped[k]=((value+k)%3)?254:255;
#endif
        c=a;d=b;
        u8 actual=JnbStompState(&a,&b,value&3),expected=stomp_state(&c,&d,value&3);
        check(actual==expected && !memcmp(&a,&c,sizeof a) && !memcmp(&b,&d,sizeof b),52);
    }
}
static void step_tests(void){
    for(u16 state=0;state<256;state++)for(u16 timer=0;timer<256;timer++){
        player_t a,b;memset(&a,0xa7,sizeof a);
        a.x=32*64;a.y=200*64;a.x_add=0;a.y_add=-1;
        a.state=state;a.respawn_timer=timer;a.pad=timer;
        a.anim=(state%7)|((timer&3)<<4);a.anim_tick=timer;b=a;
        jnb_frame_counter=timer;
        u8 actual=JnbStepPlayerCore(&a),expected=player_step(&b);
        check(actual==expected && !memcmp(&a,&b,sizeof a),60);
    }
    for(u32 value=0;value<65536;value++){
        player_t a,b,c;memset(&a,0xa7,sizeof a);
        a.x=value;a.y=(u16)(value*25173u+13849u);
        a.x_add=(s16)(value%257)-128;a.y_add=(s16)(value%1025)-512;
        a.state=(value>>8)&~STATE_DEAD;a.respawn_timer=value;
        a.pad=value;a.anim=(value%7)|((value&3)<<4);a.anim_tick=value;b=c=a;
        jnb_frame_counter=value;
        u8 actual=JnbStepPlayerCore(&a),expected=player_step(&b),baseline=BaselineStep(&c);
        check(actual==expected && actual==baseline && !memcmp(&a,&b,sizeof a) && !memcmp(&a,&c,sizeof a),61);
    }
    for(u8 seed=0;seed<32;seed++){
        player_t a,b;memset(&a,0,sizeof a);a.x=(seed*9)*64;a.y=(seed*7)*64;
        a.state=STATE_JUMP_READY|STATE_INVINCIBLE;a.respawn_timer=120;b=a;
        for(u16 frame=0;frame<512;frame++){
            a.pad=b.pad=(frame&64?BTN_LEFT:BTN_RIGHT)|(frame&16?BTN_B:0);
            jnb_frame_counter=frame;
            u8 actual=JnbStepPlayerCore(&a),expected=player_step(&b);
            check(actual==expected && !memcmp(&a,&b,sizeof a),62);
        }
    }
}
static player_t *resolve_context;
static u8 resolve_asm,resolve_count,resolve_effects,resolve_log[6],resolve_fx[6];
static void resolver_kill(u8 k,u8 v){
    resolve_log[resolve_count++]=(k<<2)|v;
    u8 effect=resolve_asm?JnbStompState(resolve_context+k,resolve_context+v,v):stomp_state(resolve_context+k,resolve_context+v,v);
    if(effect)resolve_fx[resolve_effects++]=v;
}
static void resolver_reset(player_t *p,u8 assembly){
    resolve_context=p;resolve_asm=assembly;resolve_count=resolve_effects=0;
    memset(resolve_log,255,sizeof resolve_log);memset(resolve_fx,255,sizeof resolve_fx);
}
static void resolver_scene(player_t *p,u8 scene,u8 dead,u8 team){
    const s16 edges[]={-32768,0,32767,-1};
    for(u8 i=0;i<4;i++){
        memset(p+i,0xa7,sizeof *p);
        p[i].x=scene==0?1024:scene==1?1024+i*96:scene==2?1024-i*96:edges[i];
        p[i].y=scene==0?1000:scene==1?1000+i*384:scene==2?2152-i*384:edges[3-i];
        p[i].x_add=(s16)i*64-96;p[i].y_add=scene&1?64:(s16)i*128-256;
        p[i].state=((dead>>i)&1?STATE_DEAD:0)|((team>>i)&1?STATE_INVINCIBLE:0);
        p[i].anim=i;p[i].anim_tick=team;p[i].bumps=team;
    }
}
static void resolver_tests(void){
    player_t a[4],b[4];u8 log[6],fx[6];
    for(u8 mask=0;mask<16;mask++)for(u16 team=0;team<256;team++)
    for(u8 dead=0;dead<16;dead++)for(u8 scene=0;scene<4;scene++){
        resolver_scene(a,scene,dead,team);memcpy(b,a,sizeof a);
        resolver_reset(a,1);JnbResolvePlayers(a,mask,team,resolver_kill);
        u8 n=resolve_count,e=resolve_effects;memcpy(log,resolve_log,6);memcpy(fx,resolve_fx,6);
        resolver_reset(b,0);resolve_players(b,mask,team,resolver_kill);
        check(!memcmp(a,b,sizeof a) && n==resolve_count && e==resolve_effects && !memcmp(log,resolve_log,6) && !memcmp(fx,resolve_fx,6),70);
    }
    /* Fractional world limits, including inactive/dead slots and signed wrap. */
    for(u32 value=0;value<65536;value++){
        for(u8 i=0;i<4;i++){memset(a+i,0xa7,sizeof *a);a[i].x=value+i;a[i].y=0;a[i].state=i&1?STATE_DEAD:0;}
        memcpy(b,a,sizeof a);
        resolver_reset(a,1);JnbResolvePlayers(a,value&15,0,resolver_kill);
        resolver_reset(b,0);resolve_players(b,value&15,0,resolver_kill);
        check(!memcmp(a,b,sizeof a),71);
    }
    resolver_scene(a,1,0,0);resolver_reset(a,1);
    check(JnbCheckCoreAbi4((void (*)(void))JnbResolvePlayers,(u16)a,15,0xe4,(u16)resolver_kill),72);
    for(u16 i=0;i<4096;i++){
        resolver_scene(a,i&3,(i>>2)&15,i);memcpy(b,a,sizeof a);
        resolver_reset(a,1);core_clocks[32]+=CLOCK4(JnbResolvePlayers,a,i&15,i,resolver_kill);
        resolver_reset(b,1);core_clocks[33]+=CLOCK4(BaselineResolve,b,i&15,i,resolver_kill);
        check(!memcmp(a,b,sizeof a),73);
    }
}
static void bot_tests(void){
    for(u32 v=0;v<65536;v++){
        bot_seed=v;u8 actual=JnbBotRandom();u16 seed=bot_seed;bot_seed=v;
        check(actual==bot_rand() && seed==bot_seed,80);
    }
    for(u16 hold=0;hold<256;hold++)for(u16 roam=0;roam<256;roam++)for(u8 flags=0;flags<8;flags++){
        player_t p,q;memset(&p,0xa7,sizeof p);
        p.pad=BTN_UP|BTN_LEFT;p.state=(flags&1?STATE_DEAD:0)|(flags&2?STATE_JUMP_READY:0)|(flags&4?STATE_GROUNDED:0);q=p;
        u8 h=hold,r=roam,h2=h,r2=r,enabled=hold&1;
        u8 a=JnbBotHold(&p,enabled,&h,&r),b=bot_hold_step(&q,enabled,&h2,&r2);
        check(a==b && h==h2 && r==r2 && !memcmp(&p,&q,sizeof p),81);
    }
    for(u16 team=0;team<256;team++)for(u8 mask=0;mask<16;mask++)for(u8 idx=0;idx<4;idx++)for(u8 scene=0;scene<4;scene++){
        resolver_scene(player,scene,team>>4,team);
        if(scene==0)for(u8 k=0;k<4;k++)player[k].y=player[k].x=1024;
        u16 a,b;u8 x=JnbBotTarget(player,idx,mask,team,&a),y=bot_target(player,idx,mask,team,&b);
        check(x==y && a==b,82);
    }
    player_t saved[4],expected[4];u8 hold[4],roam[4],dist[4],eh[4],er[4],ed[4];
    /* Driver paths across every player/enable mask, reaction expiry and
     * dead/grounded/ready flags. Non-actor bytes must remain unchanged. */
    for(u8 mask=0;mask<16;mask++)for(u8 idx=0;idx<4;idx++)for(u8 flags=0;flags<8;flags++)
    for(u8 h=0;h<3;h++)for(u8 r=0;r<3;r++){
        resolver_scene(player,0,0,0);
        player[idx].state=(flags&1?STATE_DEAD:0)|(flags&2?STATE_JUMP_READY:0)|(flags&4?STATE_GROUNDED:0);
        player[idx].pad=BTN_UP|BTN_LEFT;
        memset(bot_hold,0xa7,4);memset(bot_roam,0x5c,4);memset(bot_dist,255,4);
        bot_hold[idx]=h==2?255:h;bot_roam[idx]=r==0?0:r==1?128:129;
        player_enabled=15;bot_enabled=mask|0xa0;teams=0xe4;
        memcpy(saved,player,sizeof saved);memcpy(hold,bot_hold,4);memcpy(roam,bot_roam,4);memcpy(dist,bot_dist,4);
        u16 initial=mask*4093u+idx*17u+flags;bot_seed=initial;bot_input(idx);u16 seed=bot_seed;
        memcpy(expected,player,sizeof expected);memcpy(eh,bot_hold,4);memcpy(er,bot_roam,4);memcpy(ed,bot_dist,4);
        memcpy(player,saved,sizeof saved);memcpy(bot_hold,hold,4);memcpy(bot_roam,roam,4);memcpy(bot_dist,dist,4);
        bot_seed=initial;AsmBotInput(idx);
        check(seed==bot_seed && !memcmp(expected,player,sizeof expected) && !memcmp(eh,bot_hold,4) && !memcmp(er,bot_roam,4) && !memcmp(ed,bot_dist,4),93);
    }
    for(u32 v=0;v<65536;v++){
        u8 idx=v&3;
        for(u8 k=0;k<4;k++){
            memset(player+k,0,sizeof player[k]);
            player[k].x=((v*17+k*71)%337)*64;player[k].y=((v*7+k*37)%273)*64;
            player[k].x_add=(s16)((v+k)%193)-96;player[k].pad=v+k;player[k].state=(v>>4)+k;
            bot_hold[k]=((v>>8)&1)?0:(v+k)&15;bot_roam[k]=v+k;bot_dist[k]=(v>>3)+k;
        }
        player_enabled=v>>8;bot_enabled=v>>4;teams=v;
        memcpy(saved,player,sizeof saved);memcpy(hold,bot_hold,4);memcpy(roam,bot_roam,4);memcpy(dist,bot_dist,4);
        bot_seed=v;bot_input(idx);u16 seed=bot_seed;
        memcpy(expected,player,sizeof expected);memcpy(eh,bot_hold,4);memcpy(er,bot_roam,4);memcpy(ed,bot_dist,4);
        memcpy(player,saved,sizeof saved);memcpy(bot_hold,hold,4);memcpy(bot_roam,roam,4);memcpy(bot_dist,dist,4);
        bot_seed=v;AsmBotInput(idx);
        check(seed==bot_seed && !memcmp(expected,player,sizeof expected) && !memcmp(eh,bot_hold,4) && !memcmp(er,bot_roam,4) && !memcmp(ed,bot_dist,4),83);
    }
    for(u8 run=0;run<16;run++){
        for(u8 k=0;k<4;k++){
            memset(player+k,0,sizeof player[k]);player[k].x=(32+k*60)*64;player[k].y=(32+k*32)*64;
            player[k].state=STATE_JUMP_READY;bot_hold[k]=bot_roam[k]=0;bot_dist[k]=255;
        }
        player_enabled=bot_enabled=15;teams=0xe4;bot_seed=run*4093u+17u;
        for(u16 frame=0;frame<256;frame++){
            jnb_frame_counter=frame;u16 before=bot_seed;
            memcpy(saved,player,sizeof saved);memcpy(hold,bot_hold,4);memcpy(roam,bot_roam,4);memcpy(dist,bot_dist,4);
            for(u8 k=0;k<4;k++)bot_input(k);
            for(u8 k=0;k<4;k++)(void)player_step(player+k);
            u16 after=bot_seed;
            memcpy(expected,player,sizeof expected);memcpy(eh,bot_hold,4);memcpy(er,bot_roam,4);memcpy(ed,bot_dist,4);
            memcpy(player,saved,sizeof saved);memcpy(bot_hold,hold,4);memcpy(bot_roam,roam,4);memcpy(bot_dist,dist,4);bot_seed=before;
            for(u8 k=0;k<4;k++)AsmBotInput(k);
            for(u8 k=0;k<4;k++)(void)JnbStepPlayerCore(player+k);
            check(after==bot_seed && !memcmp(expected,player,sizeof expected) && !memcmp(eh,bot_hold,4) && !memcmp(er,bot_roam,4) && !memcmp(ed,bot_dist,4),88);
        }
    }
    for(u32 value=0;value<65536;value++){
        u8 idx=value&3;
        for(u8 k=0;k<4;k++){
            memset(player+k,0,sizeof player[k]);player[k].x=((value*13+k*71)%337)*64;
            player[k].y=((value*7+k*31)%273)*64;player[k].x_add=(s16)((value+k)%193)-96;
            player[k].state=(value>>4)+k;player[k].pad=value+k;
            bot_roam[k]=(value&4)?0:128;bot_dist[k]=(value>>3)+k;
        }
        player_enabled=value>>8;teams=value;
        memcpy(saved,player,sizeof saved);memcpy(roam,bot_roam,4);memcpy(dist,bot_dist,4);
        bot_seed=value;u8 pad=bot_decide(idx);u16 seed=bot_seed;
        memcpy(er,bot_roam,4);memcpy(ed,bot_dist,4);
        memcpy(bot_roam,roam,4);memcpy(bot_dist,dist,4);bot_seed=value;
        u8 actual=JnbBotDecide(idx);
        check(actual==pad && seed==bot_seed && !memcmp(er,bot_roam,4) && !memcmp(ed,bot_dist,4) && !memcmp(saved,player,sizeof saved),89);
    }
    for(s16 dx=-40;dx<=40;dx++)for(s16 dy=-40;dy<=40;dy++){
        for(u8 k=0;k<4;k++)memset(player+k,0,sizeof player[k]);
        player[0].x=80*64;player[0].y=144*64;player[0].pad=BTN_UP;
        player[1].x=(80+dx)*64;player[1].y=(144-dy)*64;
        player_enabled=3;teams=0xe4;memset(bot_roam,0,4);memset(bot_dist,255,4);
        u16 initial=(u16)(dx*25173u+dy*13849u);bot_seed=initial;
        u8 pad=bot_decide(0);u16 seed=bot_seed;memcpy(er,bot_roam,4);memcpy(ed,bot_dist,4);
        memset(bot_roam,0,4);memset(bot_dist,255,4);bot_seed=initial;
        check(JnbBotDecide(0)==pad && seed==bot_seed && !memcmp(er,bot_roam,4) && !memcmp(ed,bot_dist,4),90);
    }
    check(JnbCheckCoreAbi((void (*)(void))JnbBotDecide,0,0),91);
    for(u8 idx=0;idx<4;idx++)for(u8 path=0;path<3;path++){
        player[idx].state=0;bot_enabled=path?15:0;
        bot_hold[idx]=path==1?7:0;
        check(JnbCheckCoreAbi((void (*)(void))JnbBotInput,idx,0),94);
    }
    u16 distance,seed=123;u8 h=7,r=129;
    check(JnbCheckCoreAbi((void (*)(void))JnbBotRandom,(u16)&seed,0),84);
    check(JnbCheckCoreAbi4((void (*)(void))JnbBotHold,(u16)player,1,(u16)&h,(u16)&r),85);
    check(JnbCheckCoreAbi5((void (*)(void))JnbBotTarget,(u16)player,0,15,0xe4,(u16)&distance),86);
    for(u16 i=0;i<4096;i++){
        seed=i;bot_seed=i;
        core_clocks[34]+=CLOCK(JnbBotRandom,0,0);bot_seed=i;core_clocks[35]+=CLOCK(bot_rand,0,0);
        resolver_scene(player,i&3,i>>4,i);
        core_clocks[36]+=CLOCK5(JnbBotTarget,player,i&3,i&15,i,&distance);
        core_clocks[37]+=CLOCK5(bot_target,player,i&3,i&15,i,&distance);
        player_t p,q;memset(&p,0xa7,sizeof p);p.state=i;p.pad=i;q=p;h=i;r=i;u8 h2=h,r2=r;
        core_clocks[38]+=CLOCK4(JnbBotHold,&p,i&1,&h,&r);
        core_clocks[39]+=CLOCK4(bot_hold_step,&q,i&1,&h2,&r2);
        for(u8 k=0;k<4;k++){bot_hold[k]=i&1?0:i&15;bot_roam[k]=i;bot_dist[k]=255;player[k].state=0;}
        player_enabled=15;bot_enabled=15;teams=0xe4;
        memcpy(saved,player,sizeof saved);memcpy(hold,bot_hold,4);memcpy(roam,bot_roam,4);memcpy(dist,bot_dist,4);
        bot_seed=i;core_clocks[40]+=CLOCK(AsmBotInput,i&3,0);
        memcpy(expected,player,sizeof expected);memcpy(eh,bot_hold,4);memcpy(er,bot_roam,4);memcpy(ed,bot_dist,4);u16 end=bot_seed;
        memcpy(player,saved,sizeof saved);memcpy(bot_hold,hold,4);memcpy(bot_roam,roam,4);memcpy(bot_dist,dist,4);
        bot_seed=i;core_clocks[41]+=CLOCK(PreviousBotInput,i&3,0);
        check(end==bot_seed && !memcmp(expected,player,sizeof expected) && !memcmp(eh,bot_hold,4) && !memcmp(er,bot_roam,4) && !memcmp(ed,bot_dist,4),87);
        memcpy(player,saved,sizeof saved);memcpy(bot_hold,hold,4);memcpy(bot_roam,roam,4);memcpy(bot_dist,dist,4);bot_seed=i;
        core_clocks[42]+=CLOCK(JnbBotDecide,i&3,0);end=bot_seed;memcpy(er,bot_roam,4);memcpy(ed,bot_dist,4);
        memcpy(bot_roam,roam,4);memcpy(bot_dist,dist,4);bot_seed=i;
        core_clocks[43]+=CLOCK(BaselineBotDecide,i&3,0);
        check(end==bot_seed && !memcmp(er,bot_roam,4) && !memcmp(ed,bot_dist,4),92);
    }
}
int main(void){
    TCCR1A=0;TCCR1B=_BV(CS10);TCNT1=0;
    player_t abi_player;memset(&abi_player,0,sizeof abi_player);u16 abi_random=0xace1;
    check(JnbCheckCoreAbi((void (*)(void))JnbBanAtCell,14,9),20);
    check(JnbCheckCoreAbi((void (*)(void))JnbBanAtPixel,144,224),21);
    check(JnbCheckCoreAbi((void (*)(void))JnbTickAnimation,(u16)&abi_player,0),22);
    check(JnbCheckCoreAbi((void (*)(void))JnbPlayerImage,(u16)&abi_player,0),23);
    check(JnbCheckCoreAbi((void (*)(void))JnbRandomNext,(u16)&abi_random,0),24);
    check(JnbCheckCoreAbi((void (*)(void))JnbPlayerHorizontal,(u16)&abi_player,0),25);
    check(JnbCheckCoreAbi((void (*)(void))JnbIntegrateX,(u16)&abi_player,0),26);
    abi_player.pad=BTN_B;abi_player.state=STATE_JUMP_READY;
    check(JnbCheckCoreAbi((void (*)(void))JnbPlayerJump,(u16)&abi_player,0),27);
    check(JnbCheckCoreAbi((void (*)(void))JnbMoveXCollide,(u16)&abi_player,0),28);
    check(JnbCheckCoreAbi((void (*)(void))JnbPlayerContacts,(u16)&abi_player,0),29);
    check(JnbCheckCoreAbi((void (*)(void))JnbMoveYCollide,(u16)&abi_player,0),43);
    player_t other=abi_player;
    check(JnbCheckCoreAbi((void (*)(void))JnbPairResponse,(u16)&abi_player,(u16)&other),53);
    check(JnbCheckCoreAbi3((void (*)(void))JnbStompState,(u16)&abi_player,(u16)&other,3),54);
    check(JnbCheckCoreAbi((void (*)(void))JnbStepPlayerCore,(u16)&abi_player,0),63);
    bot_tests();
    input_tests();
    dispatch_tests();
    resolver_tests();
    step_tests();
    collision_tests();
    motion_tests();
    contact_tests();
    vertical_tests();
    for(u16 row=0;row<256;row++)for(u16 col=0;col<256;col++)
        check(JnbBanAtCell(row,col)==ReferenceCell(row,col),1);
    /* Whole signed coordinate domains on both axes, nibble/page transitions,
     * out-of-level coordinates and the C implementation's uint8_t wrapping. */
    for(u32 value=0;value<65536;value++){
        s16 x=value,y=(u16)(value*25173u+13849u);
        check(JnbBanAtPixel(x,y)==ReferencePixel(x,y),2);
        check(JnbBanAtPixel(x,224)==ReferencePixel(x,224),3);
        check(JnbBanAtPixel(144,x)==ReferencePixel(144,x),4);
    }
    for(u16 y=0;y<288;y++)for(u16 x=0;x<368;x++)
        check(JnbBanAtPixel(x,y)==ReferencePixel(x,y),5);
    /* Every valid animation frame, every possible tick byte and unrelated
     * player-state guard bytes, including corpse hold and frame wrap. */
    for(u8 a=0;a<7;a++)for(u8 f=0;f<pgm_read_byte(&jnb_anim_table[a][0]);f++)
    for(u16 tick=0;tick<256;tick++){
        player_t p,q;
        memset(&p,0xa7,sizeof p);p.anim=a|(f<<4);p.anim_tick=tick;q=p;
        check(JnbPlayerImage(&p)==ReferenceImage(&q),6);
        JnbTickAnimation(&p);tick_anim(&q);
        check(!memcmp(&p,&q,sizeof p),7);
    }
    for(u32 state=0;state<65536;state++){
        u16 actual=state;lfsr_seed=state;
        u8 expected=rand8(),got=JnbRandomNext(&actual);
        check(got==expected && actual==lfsr_seed,8);
    }
    /* A common assembly timing wrapper prevents compiler register allocation
     * or pointer spills from biasing the C/assembly call measurements. */
    u16 random_state=0xace1;lfsr_seed=random_state;
    for(u16 i=0;i<4096;i++){
        u8 row=i%17,col=i%22;
        core_clocks[0]+=CLOCK(JnbBanAtCell,row,col);
        core_clocks[1]+=CLOCK(ReferenceCell,row,col);check(JnbBanAtCell(row,col)==ReferenceCell(row,col),9);
        s16 x=col*16+(i&15),y=row*16+(i&15);
        core_clocks[2]+=CLOCK(JnbBanAtPixel,x,y);
        core_clocks[3]+=CLOCK(ReferencePixel,x,y);check(JnbBanAtPixel(x,y)==ReferencePixel(x,y),10);
        player_t p,q;memset(&p,0,sizeof p);p.anim=ANIM_RUN|((i&3)<<4);p.anim_tick=i&7;q=p;
        core_clocks[4]+=CLOCK(JnbTickAnimation,&p,0);
        core_clocks[5]+=CLOCK(tick_anim,&q,0);check(!memcmp(&p,&q,sizeof p),11);
        core_clocks[6]+=CLOCK(JnbPlayerImage,&p,0);
        core_clocks[7]+=CLOCK(ReferenceImage,&q,0);check(JnbPlayerImage(&p)==ReferenceImage(&q),12);
        core_clocks[8]+=CLOCK(JnbRandomNext,&random_state,0);
        core_clocks[9]+=CLOCK(rand8,0,0);check(random_state==lfsr_seed,13);
        p.pad=(i&1?BTN_LEFT:0)|(i&2?BTN_RIGHT:0);p.x_add=(s16)(i%257)-128;
        p.state=i&1;p.anim=i%7;p.anim_tick=i;jnb_frame_counter=i;q=p;
        core_clocks[10]+=CLOCK3(JnbPlayerHorizontal,&p,x,y);
        core_clocks[11]+=CLOCK3(horizontal_input,&q,x,y);check(!memcmp(&p,&q,sizeof p),14);
        core_clocks[12]+=CLOCK(JnbIntegrateX,&p,0);
        core_clocks[13]+=CLOCK(integrate_x,&q,0);check(!memcmp(&p,&q,sizeof p),15);
        p.x=x*64+(i&63);p.y=y*64+(i&63);p.y_add=(s16)(i%641)-320;
        p.state=i;p.pad=(i&1?BTN_UP:0)|(i&2?BTN_B:0);q=p;
        player_t baseline=q;
        core_clocks[14]+=CLOCK3(JnbPlayerJump,&p,x,y);
        core_clocks[15]+=CLOCK3(jump_input,&q,x,y);check(!memcmp(&p,&q,sizeof p),16);
        core_clocks[20]+=CLOCK3(BaselineJump,&baseline,x,y);check(!memcmp(&baseline,&q,sizeof q),19);
        core_clocks[16]+=CLOCK(JnbMoveXCollide,&p,0);
        core_clocks[17]+=CLOCK(move_x_collide,&q,0);check(!memcmp(&p,&q,sizeof p),17);
        core_clocks[21]+=CLOCK(BaselineWall,&baseline,0);check(!memcmp(&baseline,&q,sizeof q),19);
        core_clocks[18]+=CLOCK(JnbPlayerContacts,&p,0);
        core_clocks[19]+=CLOCK(contact_flags,&q,0);check(!memcmp(&p,&q,sizeof p),18);
        core_clocks[22]+=CLOCK(BaselineContacts,&baseline,0);check(!memcmp(&baseline,&q,sizeof q),19);
        core_clocks[23]+=CLOCK(JnbMoveYCollide,&p,0);
        core_clocks[24]+=CLOCK(move_y_collide,&q,0);check(!memcmp(&p,&q,sizeof p),44);
        core_clocks[25]+=CLOCK(BaselineVertical,&baseline,0);check(!memcmp(&baseline,&q,sizeof q),45);
    }
    for(u16 i=0;i<4096;i++){
        player_t a,b,c,d;memset(&a,0xa7,sizeof a);memset(&b,0x5c,sizeof b);
        a.x=(i&1)?1000:2000;b.x=(i&1)?2000:1000;
        a.y=(s16)(i%1537)-768;b.y=0;
        a.x_add=(s16)(i%257)-128;b.x_add=(s16)((i*17)%257)-128;
        a.y_add=(i&2)?-1:64;b.y_add=(i&4)?-273:0;c=a;d=b;
        core_clocks[26]+=CLOCK(JnbPairResponse,&a,&b);
        core_clocks[27]+=CLOCK(pair_response,&c,&d);
        check(!memcmp(&a,&c,sizeof a) && !memcmp(&b,&d,sizeof b),55);
        a.y_add=(s16)i-2048;b.state=i;a.bumps=i;c=a;d=b;
        core_clocks[28]+=CLOCK3(JnbStompState,&a,&b,i&3);
        core_clocks[29]+=CLOCK3(stomp_state,&c,&d,i&3);
        check(!memcmp(&a,&c,sizeof a) && !memcmp(&b,&d,sizeof b),56);
    }
    for(u16 i=0;i<4096;i++){
        player_t a,b;memset(&a,0,sizeof a);
        a.x=(i%337)*64;a.y=(i%273)*64;a.x_add=(s16)(i%193)-96;
        a.y_add=(s16)(i%641)-320;a.state=i;a.respawn_timer=i;
        a.pad=i;a.anim=i%7;a.anim_tick=i;b=a;jnb_frame_counter=i;
        core_clocks[30]+=CLOCK(JnbStepPlayerCore,&a,0);
        core_clocks[31]+=CLOCK(BaselineStep,&b,0);
        check(!memcmp(&a,&b,sizeof a),64);
    }
    core_result=0xa5;for(;;);
}
