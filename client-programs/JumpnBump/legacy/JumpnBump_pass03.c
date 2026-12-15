#include "JumpnBump.h"
#if JNB_LINK_CABLE
#include "JnbLink.h"
#endif

#ifndef JNB_HOST_TEST
#include "data/patches.inc"
#endif

player_t player[MAX_PLAYERS];
u8 player_enabled = 0x0fu;
u8 bot_enabled = 0x0eu;
u8 teams = 0xe4u; /* P0..P3 teams 0,1,2,3. */
u16 jnb_frame_counter;

static u16 lfsr_seed = 0xace1u;
static u8 camera_tx = 0xffu;
static u8 camera_ty = 0xffu;

const u8 ban_map[MAP_H][MAP_W] PROGMEM = {
    {1,1,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0},
    {1,0,0,0,0,0,0,0,0,0,0,0,1,0,0,0,0,1,1,0,0,0},
    {1,0,0,0,1,1,1,1,0,0,0,0,1,1,0,0,0,0,0,0,0,0},
    {1,0,0,0,0,0,0,0,0,0,0,1,1,1,1,0,0,0,0,0,1,1},
    {1,1,0,0,0,0,0,0,0,0,1,1,1,0,0,0,0,0,0,0,0,1},
    {1,1,1,0,0,0,1,1,1,1,1,1,0,0,0,0,0,0,0,0,0,1},
    {1,0,0,0,0,0,0,0,0,0,0,0,0,0,1,1,1,1,0,0,0,1},
    {1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,1},
    {1,1,1,0,0,1,1,1,0,0,0,0,0,0,0,0,0,0,0,1,1,1},
    {1,0,0,0,0,0,0,0,0,0,0,0,3,1,0,0,0,0,0,0,0,1},
    {1,0,0,0,0,0,0,0,0,0,0,3,1,1,1,0,0,0,0,0,0,1},
    {1,0,1,1,1,1,0,0,0,0,3,1,1,1,1,1,1,1,1,0,0,1},
    {1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1},
    {1,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,1},
    {2,2,2,2,2,2,2,2,1,1,0,0,0,0,0,1,3,3,3,1,1,1},
    {2,2,2,2,2,2,2,2,1,1,1,1,1,1,1,1,1,1,1,1,1,1},
    {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1}
};

static u8 rand8(void)
{
    u16 l = lfsr_seed;
    const u16 bit = (u16)(((l >> 0) ^ (l >> 2) ^ (l >> 3) ^ (l >> 5)) & 1u);
    lfsr_seed = (u16)((l >> 1) | (bit << 15));
    return (u8)lfsr_seed;
}

u8 JnbBanAtCell(u8 row, u8 col)
{
    if(row >= MAP_H || col >= MAP_W)
        return BAN_VOID;
    return pgm_read_byte(&ban_map[row][col]);
}

u8 JnbBanAtPixel(s16 px, s16 py)
{
    if(px < 0 || py < 0)
        return BAN_VOID;
    return JnbBanAtCell((u8)(py >> 4), (u8)(px >> 4));
}

static u8 blocking(u8 tile)
{
    return tile == BAN_SOLID || tile == BAN_ICE || tile == BAN_SPRING;
}

static s32 clamp32(s32 value, s32 lo, s32 hi)
{
    if(value < lo) return lo;
    if(value > hi) return hi;
    return value;
}

static s16 iabs16(s16 value)
{
    return value < 0 ? (s16)-value : value;
}

static void sfx(u8 patch)
{
#ifndef JNB_HOST_TEST
    TriggerFx(patch, 0xffu, true);
#else
    (void)patch;
#endif
}

static u8 player_in_water(const player_t *p)
{
    const s16 x = (s16)(p->x >> 16);
    const s16 y = (s16)(p->y >> 16);
    return JnbBanAtPixel((s16)(x + 3), (s16)(y + 10)) == BAN_WATER ||
           JnbBanAtPixel((s16)(x + 12), (s16)(y + 10)) == BAN_WATER;
}

static u8 player_ground_tile(const player_t *p)
{
    const s16 x = (s16)(p->x >> 16);
    const s16 y = (s16)(p->y >> 16);
    u8 a = JnbBanAtPixel((s16)(x + 3), (s16)(y + JNB_PLAYER_H));
    u8 b = JnbBanAtPixel((s16)(x + 12), (s16)(y + JNB_PLAYER_H));
    if(blocking(a)) return a;
    if(blocking(b)) return b;
    return BAN_VOID;
}

static u8 grounded(const player_t *p)
{
    return blocking(player_ground_tile(p));
}

static void choose_spawn(u8 which)
{
    player_t *p = &player[which];
    u8 tries = 96u;
    u8 col = (u8)(2u + which * 4u);
    u8 row = 3u;

    while(tries--){
        u8 test_col = (u8)(1u + (rand8() % (MAP_W - 2u)));
        u8 test_row = (u8)(1u + (rand8() % (MAP_H - 2u)));
        if(JnbBanAtCell(test_row, test_col) != BAN_VOID)
            continue;
        if(!blocking(JnbBanAtCell((u8)(test_row + 1u), test_col)))
            continue;

        u8 clear = 1u;
        for(u8 other = 0u; other < MAX_PLAYERS; ++other){
            if(other == which || !(player_enabled & (1u << other)) ||
               (player[other].state & STATE_DEAD))
                continue;
            s16 ox = (s16)(player[other].x >> 16);
            s16 oy = (s16)(player[other].y >> 16);
            if(iabs16((s16)((test_col << 4) - ox)) < 32 &&
               iabs16((s16)((test_row << 4) - oy)) < 32){
                clear = 0u;
                break;
            }
        }
        if(clear){
            col = test_col;
            row = test_row;
            break;
        }
    }

    p->x = (s32)col << 20;
    p->y = (s32)row << 20;
    p->x_add = 0;
    p->y_add = 0;
    p->state &= STATE_DIR;
    p->respawn_timer = 0u;
}

static void kill_player(u8 killer, u8 victim)
{
    if(killer >= MAX_PLAYERS || victim >= MAX_PLAYERS || killer == victim)
        return;
    if((player[victim].state & STATE_DEAD) || GET_TEAM(killer) == GET_TEAM(victim))
        return;

    player[victim].state |= STATE_DEAD;
    player[victim].respawn_timer = RESPAWN_FRAMES;
    player[victim].x_add = 0;
    player[victim].y_add = 0;
    if(player[killer].bumps != 0xffu)
        ++player[killer].bumps;
    if(player[killer].bumped[victim] != 0xffu)
        ++player[killer].bumped[victim];
    sfx(SFX_DEATH);
}

#if !JNB_LINK_CABLE
static void bot_input(u8 idx)
{
    player_t *p = &player[idx];
    if(!(bot_enabled & (1u << idx)) || (p->state & STATE_DEAD))
        return;

    u8 target = MAX_PLAYERS;
    s16 best = 32767;
    const s16 px = (s16)(p->x >> 16);
    const s16 py = (s16)(p->y >> 16);
    for(u8 i = 0u; i < MAX_PLAYERS; ++i){
        if(i == idx || !(player_enabled & (1u << i)) ||
           (player[i].state & STATE_DEAD) || GET_TEAM(i) == GET_TEAM(idx))
            continue;
        const s16 dx = (s16)((player[i].x >> 16) - px);
        const s16 dy = (s16)((player[i].y >> 16) - py);
        const s16 taxi = (s16)(iabs16(dx) + iabs16(dy));
        if(taxi < best){
            best = taxi;
            target = i;
        }
    }

    p->pad = 0u;
    if(target == MAX_PLAYERS)
        return;

    const s16 tx = (s16)(player[target].x >> 16);
    const s16 ty = (s16)(player[target].y >> 16);
    if(tx + 3 < px) p->pad |= BTN_LEFT;
    else if(tx > px + 3) p->pad |= BTN_RIGHT;

    const s16 probe_x = (p->pad & BTN_LEFT) ? (s16)(px - 2) : (s16)(px + 17);
    const u8 wall = blocking(JnbBanAtPixel(probe_x, (s16)(py + 8)));
    if(grounded(p) && (ty + 8 < py || wall || ((rand8() & 0x3fu) == 0u)))
        p->pad |= BTN_UP;
}

static void collect_input(void)
{
    for(u8 i = 0u; i < MAX_PLAYERS; ++i){
        player[i].last_pad = player[i].pad;
        if(!(player_enabled & (1u << i))){
            player[i].pad = 0u;
            continue;
        }
        if(bot_enabled & (1u << i))
            bot_input(i);
        else
            player[i].pad = ReadJoypad(i);
    }
}

#endif

static void move_horizontal(player_t *p)
{
    s32 nx = p->x + p->x_add;
    s16 x = (s16)(nx >> 16);
    const s16 y = (s16)(p->y >> 16);

    if(p->x_add > 0){
        const s16 edge = (s16)(x + JNB_PLAYER_W - 1);
        if(blocking(JnbBanAtPixel(edge, (s16)(y + 2))) ||
           blocking(JnbBanAtPixel(edge, (s16)(y + 13)))){
            x = (s16)(((edge >> 4) << 4) - JNB_PLAYER_W);
            nx = (s32)x << 16;
            p->x_add = 0;
        }
    }else if(p->x_add < 0){
        if(blocking(JnbBanAtPixel(x, (s16)(y + 2))) ||
           blocking(JnbBanAtPixel(x, (s16)(y + 13)))){
            x = (s16)(((x >> 4) + 1) << 4);
            nx = (s32)x << 16;
            p->x_add = 0;
        }
    }

    p->x = clamp32(nx, 0, (s32)(JNB_WORLD_W - JNB_PLAYER_W) << 16);
}

static void move_vertical(player_t *p)
{
    s32 ny = p->y + p->y_add;
    s16 x = (s16)(p->x >> 16);
    s16 y = (s16)(ny >> 16);

    if(p->y_add > 0){
        const s16 feet = (s16)(y + JNB_PLAYER_H - 1);
        u8 a = JnbBanAtPixel((s16)(x + 3), feet);
        u8 b = JnbBanAtPixel((s16)(x + 12), feet);
        if(blocking(a) || blocking(b)){
            const s32 old_speed = p->y_add;
            const u8 tile = blocking(a) ? a : b;
            y = (s16)(((feet >> 4) << 4) - JNB_PLAYER_H);
            ny = (s32)y << 16;
            if(tile == BAN_SPRING){
                p->y_add = JUMP_GROUND - 90000L;
                sfx(SFX_SPRING);
            }else{
                p->y_add = 0;
                if(old_speed > 110000L)
                    sfx(SFX_LAND);
            }
        }
    }else if(p->y_add < 0){
        if(blocking(JnbBanAtPixel((s16)(x + 3), y)) ||
           blocking(JnbBanAtPixel((s16)(x + 12), y))){
            y = (s16)(((y >> 4) + 1) << 4);
            ny = (s32)y << 16;
            p->y_add = 0;
        }
    }

    p->y = ny;
    if(p->y > ((s32)(JNB_WORLD_H + 32) << 16)){
        p->state |= STATE_DEAD;
        p->respawn_timer = 1u;
    }
}

static void step_player(u8 idx)
{
    player_t *p = &player[idx];
    if(!(player_enabled & (1u << idx)))
        return;

    if(p->state & STATE_DEAD){
        if(p->respawn_timer)
            --p->respawn_timer;
        if(!p->respawn_timer)
            choose_spawn(idx);
        return;
    }

    const u8 was_water = (p->state & STATE_IN_WATER) != 0u;
    const u8 now_water = player_in_water(p);
    if(now_water) p->state |= STATE_IN_WATER;
    else p->state &= (u8)~STATE_IN_WATER;
    if(now_water != was_water)
        sfx(SFX_SPLASH);

    const u8 on_ground = grounded(p);
    const u8 ice = player_ground_tile(p) == BAN_ICE;
    if((p->pad & BTN_LEFT) && !(p->pad & BTN_RIGHT)){
        p->state |= STATE_DIR;
        p->x_add -= ice ? X_ACCEL_ICE : X_ACCEL_RUN;
    }else if((p->pad & BTN_RIGHT) && !(p->pad & BTN_LEFT)){
        p->state &= (u8)~STATE_DIR;
        p->x_add += ice ? X_ACCEL_ICE : X_ACCEL_RUN;
    }else if(!ice){
        if(p->x_add > 0){
            p->x_add -= X_ACCEL_BRAKE;
            if(p->x_add < 0) p->x_add = 0;
        }else if(p->x_add < 0){
            p->x_add += X_ACCEL_BRAKE;
            if(p->x_add > 0) p->x_add = 0;
        }
    }
    p->x_add = clamp32(p->x_add, -X_SPEED_MAX, X_SPEED_MAX);

    if((p->pad & BTN_UP) && !(p->last_pad & BTN_UP)){
        if(on_ground){
            p->y_add = JUMP_GROUND;
            sfx(SFX_JUMP);
        }else if(now_water){
            p->y_add = JUMP_WATER;
            sfx(SFX_JUMP);
        }
    }

    if(now_water){
        p->x_add -= p->x_add >> 5;
        p->y_add -= GRAVITY_WATER;
        p->y_add -= p->y_add >> 4;
    }else{
        p->y_add += GRAVITY_NORMAL;
    }
    p->y_add = clamp32(p->y_add, -Y_SPEED_MAX, Y_SPEED_MAX);

    move_horizontal(p);
    move_vertical(p);
}

static u8 overlap_players(const player_t *a, const player_t *b)
{
    const s16 ax = (s16)(a->x >> 16);
    const s16 ay = (s16)(a->y >> 16);
    const s16 bx = (s16)(b->x >> 16);
    const s16 by = (s16)(b->y >> 16);
    return ax + 13 >= bx + 2 && bx + 13 >= ax + 2 &&
           ay + 14 >= by + 2 && by + 14 >= ay + 2;
}

static void player_collisions(void)
{
    for(u8 a = 0u; a < MAX_PLAYERS; ++a){
        if(!(player_enabled & (1u << a)) || (player[a].state & STATE_DEAD))
            continue;
        for(u8 b = (u8)(a + 1u); b < MAX_PLAYERS; ++b){
            if(!(player_enabled & (1u << b)) || (player[b].state & STATE_DEAD) ||
               GET_TEAM(a) == GET_TEAM(b) || !overlap_players(&player[a], &player[b]))
                continue;

            const s16 ay = (s16)(player[a].y >> 16);
            const s16 by = (s16)(player[b].y >> 16);
            if(player[a].y_add > 25000L && ay + 10 < by + 7){
                kill_player(a, b);
                player[a].y_add = STOMP_BOUNCE;
            }else if(player[b].y_add > 25000L && by + 10 < ay + 7){
                kill_player(b, a);
                player[b].y_add = STOMP_BOUNCE;
            }else{
                const s32 push = player[a].x < player[b].x ? 12000L : -12000L;
                player[a].x_add -= push;
                player[b].x_add += push;
            }
        }
    }
}

static u8 local_anim_frame(const player_t *p)
{
    if(p->state & STATE_DEAD)
        return 8u;
    if(!grounded(p)){
        if(p->y_add < -45000L) return 4u;
        if(p->y_add > 45000L) return (u8)(6u + ((jnb_frame_counter >> 3) & 1u));
        return 5u;
    }
    if(p->x_add > 6000L || p->x_add < -6000L)
        return (u8)((jnb_frame_counter >> 2) & 3u);
    return 0u;
}

static void hide_player_sprites(u8 idx)
{
    const u8 first = (u8)(idx * 4u);
    for(u8 i = 0u; i < 4u; ++i){
        sprites[first + i].x = 255u;
        sprites[first + i].y = 255u;
        sprites[first + i].tileIndex = 0u;
        sprites[first + i].flags = 0u;
    }
}

static void render_player(u8 idx, u8 camx, u8 camy)
{
    if(!(player_enabled & (1u << idx))){
        hide_player_sprites(idx);
        return;
    }

    const s16 wx = (s16)(player[idx].x >> 16);
    const s16 wy = (s16)(player[idx].y >> 16);
    const s16 sx = (s16)(wx - ((s16)camx << 3));
    const s16 sy = (s16)(wy - ((s16)camy << 3));
    if(sx < 0 || sx > (s16)(JNB_SCREEN_W - JNB_PLAYER_W) ||
       sy < 0 || sy > (s16)(JNB_SCREEN_H - JNB_PLAYER_H)){
        hide_player_sprites(idx);
        return;
    }

    const u8 local = local_anim_frame(&player[idx]);
    const u8 frame = (u8)(idx * JNB_PLAYER_FRAMES_PER_COLOR + local);
    const u8 base_tile = (u8)(frame * 4u);
    const u8 first = (u8)(idx * 4u);
    const u8 flip = (player[idx].state & STATE_DIR) ? SPRITE_FLIP_X : 0u;

    for(u8 part = 0u; part < 4u; ++part){
        const u8 source = flip ? (u8)(part ^ 1u) : part;
        sprites[first + part].x = (u8)(sx + ((part & 1u) << 3));
        sprites[first + part].y = (u8)(sy + ((part >> 1) << 3));
        sprites[first + part].tileIndex = (u8)(base_tile + source);
        sprites[first + part].flags = flip;
    }
}

static void camera_for_player(u8 *out_x, u8 *out_y)
{
    u8 focus = 0u;
    while(focus < MAX_PLAYERS && (!(player_enabled & (1u << focus)) ||
          (player[focus].state & STATE_DEAD)))
        ++focus;
    if(focus == MAX_PLAYERS) focus = 0u;

    s16 px = (s16)(player[focus].x >> 16);
    s16 py = (s16)(player[focus].y >> 16);
    s16 tx = (s16)((px - (s16)(JNB_SCREEN_W / 2u)) >> 3);
    s16 ty = (s16)((py - (s16)(JNB_SCREEN_H / 2u)) >> 3);
    const s16 max_x = (s16)(JNB_BG_WIDTH - 32u);
    const s16 max_y = (s16)(JNB_BG_HEIGHT - 28u);
    if(tx < 0) tx = 0; else if(tx > max_x) tx = max_x;
    if(ty < 0) ty = 0; else if(ty > max_y) ty = max_y;
    *out_x = (u8)tx;
    *out_y = (u8)ty;
}

static void draw_background(u8 camx, u8 camy)
{
    if(camx == camera_tx && camy == camera_ty)
        return;
    camera_tx = camx;
    camera_ty = camy;
    for(u8 y = 0u; y < 28u; ++y){
        const u16 row = (u16)(camy + y) * JNB_BG_WIDTH;
        for(u8 x = 0u; x < 32u; ++x)
            SetTile(x, y, pgm_read_byte(&jnb_bg_map[row + camx + x]));
    }
}

void JnbInitGame(void)
{
    jnb_frame_counter = 0u;
    camera_tx = camera_ty = 0xffu;
#if JNB_LINK_CABLE
    /* Link builds are deliberately two-human only. Both machines run the same
     * deterministic P0/P1 simulation; JNB_LINK_ROLE only decides which input
     * is local. This avoids role negotiation in the wire protocol. */
    player_enabled = 0x03u;
    bot_enabled = 0u;
    teams = 0x04u;
#else
    player_enabled = 0x0fu;
    bot_enabled = 0x0eu;
    teams = 0xe4u;
#endif
    lfsr_seed = 0xace1u;
    for(u8 i = 0u; i < MAX_PLAYERS; ++i){
        player[i].x = player[i].y = 0;
        player[i].x_add = player[i].y_add = 0;
        player[i].pad = player[i].last_pad = 0u;
        player[i].state = 0u;
        player[i].respawn_timer = 0u;
        player[i].bumps = 0u;
        for(u8 j = 0u; j < MAX_PLAYERS; ++j)
            player[i].bumped[j] = 0u;
        choose_spawn(i);
    }
}

void JnbStepGame(void)
{
#if JNB_LINK_CABLE
    u16 p0Pad, p1Pad;
    if(!JnbLink_Field(ReadJoypad(0u), &p0Pad, &p1Pad))
        return;
    player[0].last_pad = player[0].pad;
    player[1].last_pad = player[1].pad;
    player[0].pad = p0Pad;
    player[1].pad = p1Pad;
#else
    collect_input();
#endif
    for(u8 i = 0u; i < MAX_PLAYERS; ++i)
        step_player(i);
    player_collisions();
    ++jnb_frame_counter;
}

void JnbRenderGame(void)
{
    u8 camx, camy;
    camera_for_player(&camx, &camy);
    draw_background(camx, camy);
    for(u8 i = 0u; i < MAX_PLAYERS; ++i)
        render_player(i, camx, camy);
}

#ifndef JNB_HOST_TEST
int main(void)
{
    ClearVram();
    SetTileTable((const char *)tile_data);
    SetSpritesTileBank(0u, (const char *)sprite_data);
    InitMusicPlayer(patches);
    SetMasterVolume(JNB_MASTER_VOLUME);
    for(u8 i = 0u; i < MAX_PLAYERS; ++i)
        hide_player_sprites(i);
#if JNB_LINK_CABLE
    JnbLink_Init();
#endif

    JnbInitGame();
    JnbRenderGame();
    for(;;){
        WaitVsync(1u);
        JnbStepGame();
        JnbRenderGame();
    }
}
#endif
