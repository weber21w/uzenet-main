/*
 * alch_game.c - Core ARPG simulation for Alchemist's Folly:
 *               Up to 8 simultaneous players (Solo / 2..8P Co-op / 2..8P PvP),
 *               level-gated skill unlocks, R1..R5 mechanical rank scaling,
 *               cross-skill alchemy/tech/martial synergies, and full mouse+kbd+pad UI.
 */
#include "alch_game.h"
#include "alch_net.h"
#include "coproc_client.h"
#include <avr/pgmspace.h>
#include <string.h>

GameState g_game;

static const int8_t k_dx8[8] = {  2,  2,  0, -2, -2, -2,  0,  2 };
static const int8_t k_dy8[8] = {  0,  2,  2,  2,  0, -2, -2, -2 };

static uint8_t vec_to_oct(int16_t dx, int16_t dy) {
    if (dx == 0 && dy == 0) return 0u;
    int16_t ax = (dx < 0) ? -dx : dx;
    int16_t ay = (dy < 0) ? -dy : dy;
    if (ax > ay * 2) return (dx >= 0) ? 0u : 4u;
    if (ay > ax * 2) return (dy >= 0) ? 2u : 6u;
    if (dx >= 0) return (dy >= 0) ? 1u : 7u;
    return (dy >= 0) ? 3u : 5u;
}

static int16_t iabs16(int16_t v) { return (v < 0) ? -v : v; }

void game_toast_P(const char *pmsg) {
    uint8_t i = 0;
    while (i < 23u) {
        char c = (char)pgm_read_byte(pmsg + i);
        g_game.toast[i] = c;
        if (!c) break;
        i++;
    }
    g_game.toast[i] = '\0';
    g_game.toast_t = 110u;
}

void game_spawn_fx(uint8_t kind, int16_t x, int16_t y, int16_t x2, int16_t y2, uint8_t col, uint8_t ttl) {
    uint8_t slot = 0u;
    for (uint8_t i = 0; i < MAX_FX; i++) {
        if (g_game.fx[i].ttl == 0u) { slot = i; break; }
        if (g_game.fx[i].ttl < g_game.fx[slot].ttl) slot = i;
    }
    Effect *f = &g_game.fx[slot];
    f->kind = kind; f->ttl = ttl;
    f->x = x; f->y = y; f->x2 = x2; f->y2 = y2; f->col = col;
}

void game_spawn_loot(int16_t x, int16_t y, uint8_t tier, uint8_t force_gear) {
    uint8_t slot = MAX_LOOT;
    for (uint8_t i = 0; i < MAX_LOOT; i++) {
        if (g_game.loot[i].type == ITEM_NONE) { slot = i; break; }
    }
    if (slot == MAX_LOOT) slot = (uint8_t)(alch_rand() % MAX_LOOT);
    GroundLoot *l = &g_game.loot[slot];
    l->x = x; l->y = y;
    uint16_t r = alch_rand();
    uint8_t roll = (uint8_t)(r & 31u);
    if (force_gear || roll < 7u) {
        l->type = (uint8_t)(ITEM_WEAPON + ((r >> 5) % 3u));
        uint8_t rar = RAR_COMMON;
        uint8_t rr = (uint8_t)((r >> 8) & 15u);
        if (force_gear) rar = (tier >= 3u) ? RAR_CRUCIBLE : RAR_MASTERWORK;
        else if (rr == 0u && tier >= 2u) rar = RAR_CRUCIBLE;
        else if (rr < 3u) rar = RAR_MASTERWORK;
        else if (rr < 8u) rar = RAR_TEMPERED;
        l->rarity = rar;
        l->power = (uint8_t)(3u + tier * 3u + rar * 3u + (r & 3u));
        l->sub = (uint8_t)((r >> 12) & 3u);
    } else if (roll < 15u) {
        l->type = ITEM_GOLD;
        l->power = (uint8_t)(8u + tier * 6u + (r & 15u));
        l->rarity = 0u; l->sub = 0u;
    } else if (roll < 21u) {
        l->type = ITEM_SALVE; l->power = 1u; l->rarity = 0u;
    } else if (roll < 26u) {
        l->type = ITEM_REAGENT; l->power = 1u; l->rarity = 0u;
    } else {
        l->type = ITEM_CHEM; l->power = (uint8_t)(1u + (r & 1u)); l->rarity = 0u;
    }
}

static void hero_recalc_stats(Hero *h) {
    int16_t mhp = (int16_t)(55 + (int16_t)h->vit * 8 + (int16_t)h->lvl * 10 + (int16_t)h->eq_arm_pwr * 3);
    int16_t mfu = (int16_t)(40 + (int16_t)h->eng * 7 + (int16_t)h->lvl * 5 + (int16_t)h->eq_gad_pwr * 3);
    h->max_hp = mhp;
    h->max_fuel = mfu;
    if (h->hp > mhp) h->hp = mhp;
    if (h->fuel > mfu) h->fuel = mfu;
}

static uint8_t hero_atk(const Hero *h) {
    uint16_t v = (uint16_t)(6u + h->eq_weap_pwr +
        ((h->cls == CLS_VANGUARD) ? h->str : ((h->cls == CLS_ALCHEMIST) ? h->eng : h->dex)));
    if (h->buff_timer) v += 5u;
    return (v > 99u) ? 99u : (uint8_t)v;
}

static uint8_t hero_def(const Hero *h) {
    uint16_t v = (uint16_t)(2u + h->eq_arm_pwr + (h->vit >> 1));
    if (h->cls == CLS_VANGUARD && h->buff_timer) v += 6u;
    return (v > 60u) ? 60u : (uint8_t)v;
}

static void hero_init(Hero *h, uint8_t cls, uint8_t start_lvl) {
    memset(h, 0, sizeof(*h));
    h->active = 1u;
    h->cls = cls;
    h->dir_x = 1; h->dir_y = 0;
    h->lvl = start_lvl;
    h->salves = 3u;
    h->flasks = 3u;

    /* Level-gated skill unlocks:
     *   Skill 0 & 1 unlocked at Lv 1 (R1)
     *   Skill 2 unlocked at Lv 2 (R0 until Lv 2; R1 if start_lvl >= 2)
     *   Skill 3 unlocked at Lv 4 (R0 until Lv 4; R1 if start_lvl >= 4) */
    hero_set_skill_rank(h, 0u, 1u);
    hero_set_skill_rank(h, 1u, 1u);
    hero_set_skill_rank(h, 2u, (start_lvl >= 2u) ? 1u : 0u);
    hero_set_skill_rank(h, 3u, (start_lvl >= 4u) ? 1u : 0u);

    if (cls == CLS_ALCHEMIST) {
        h->str = 4; h->dex = 6; h->eng = 9; h->vit = 5;
        h->eq_weap_pwr = 5; h->eq_arm_pwr = 3; h->eq_gad_pwr = 4;
    } else if (cls == CLS_ARTIFICER) {
        h->str = 5; h->dex = 8; h->eng = 7; h->vit = 5;
        h->eq_weap_pwr = 5; h->eq_arm_pwr = 4; h->eq_gad_pwr = 4;
    } else {
        h->str = 9; h->dex = 5; h->eng = 4; h->vit = 8;
        h->eq_weap_pwr = 6; h->eq_arm_pwr = 6; h->eq_gad_pwr = 2;
    }
    if (start_lvl > 1u) {
        uint8_t bonus = (uint8_t)(start_lvl - 1u);
        h->str += bonus; h->dex += bonus; h->eng += bonus; h->vit += bonus;
    }
    hero_recalc_stats(h);
    h->hp = h->max_hp;
    h->fuel = h->max_fuel;
}

static void hero_gain_xp(uint16_t xp) {
    /* Local sheet tracks XP/levels & syncs deterministic level growth across Co-op party */
    g_game.sheet.xp = (uint16_t)(g_game.sheet.xp + xp);
    Hero *lh = &g_game.hero[g_game.local_seat];
    while (g_game.sheet.xp >= g_game.sheet.xp_next && lh->lvl < 20u) {
        g_game.sheet.xp = (uint16_t)(g_game.sheet.xp - g_game.sheet.xp_next);
        g_game.sheet.xp_next = (uint16_t)(g_game.sheet.xp_next + 45u + lh->lvl * 15u);
        g_game.sheet.stat_pts += 2u;
        g_game.sheet.skill_pts += 1u;

        /* Advance all active Co-op heroes together in lockstep */
        for (uint8_t s = 0; s < g_game.num_players; s++) {
            Hero *h = &g_game.hero[s];
            if (!h->active) continue;
            h->lvl++;
            /* Auto-unlock Tier 2 (Lv 2) & Tier 3 (Lv 4) skills on reaching level threshold */
            if (h->lvl == 2u && hero_skill_rank(h, 2u) == 0u) hero_set_skill_rank(h, 2u, 1u);
            if (h->lvl == 4u && hero_skill_rank(h, 3u) == 0u) hero_set_skill_rank(h, 3u, 1u);
            if (s != g_game.local_seat) {
                /* Remote peers gain steady primary stat growth in lockstep */
                if (h->cls == CLS_VANGUARD) h->str++;
                else if (h->cls == CLS_ALCHEMIST) h->eng++;
                else h->dex++;
                h->vit++;
            }
            hero_recalc_stats(h);
            h->hp = h->max_hp;
            h->fuel = h->max_fuel;
        }
        cp_sfx_levelup();
        game_spawn_fx(5u, lh->x, lh->y, 0, 0, COL_GOLD, 16u);
        if (lh->lvl == 2u)      game_toast("LV2! SKILL 3 UNLOCKED!");
        else if (lh->lvl == 4u) game_toast("LV4! SKILL 4 UNLOCKED!");
        else                    game_toast("LEVEL UP! PRESS C");
    }
}

void game_init(void) {
    memset(&g_game, 0, sizeof(g_game));
    g_game.screen = SCR_TITLE;
    g_game.rng = 0x51A7C0DEUL;
    g_game.mouse_x = 64u;
    g_game.mouse_y = 48u;
    g_game.num_players = 1u;
}

void game_start_run(uint8_t mode, uint8_t local_seat, uint8_t num_players,
                    uint8_t local_cls, uint32_t seed) {
    if (num_players < 1u) num_players = 1u;
    if (num_players > MAX_PLAYERS) num_players = MAX_PLAYERS;
    g_game.mode = mode;
    g_game.local_seat = local_seat;
    g_game.num_players = num_players;
    g_game.overlay = OVL_NONE;
    g_game.boss_slain_mask = 0u;
    g_game.pvp_round = 1u;
    g_game.pvp_banner_t = 0u;
    g_game.pvp_winner = 0u;
    g_game.rng = seed ? seed : 0xCAFEBABEUL;

    /* PvP Arena starts at Lv 4 with all 4 skills unlocked! Campaign starts at Lv 1 */
    uint8_t slvl = (mode == MODE_PVP_MP) ? 4u : 1u;
    memset(g_game.hero, 0, sizeof(g_game.hero));
    for (uint8_t i = 0; i < num_players; i++) {
        uint8_t cls = (i == local_seat) ? local_cls : (uint8_t)(i % 3u);
        hero_init(&g_game.hero[i], cls, slvl);
    }

    memset(&g_game.sheet, 0, sizeof(g_game.sheet));
    g_game.sheet.xp = 0u;
    g_game.sheet.xp_next = (uint16_t)(50u * slvl);
    g_game.sheet.gold = 35u;
    g_game.sheet.reagents = 4u;

    g_game.screen = SCR_PLAY;
    world_load_zone((mode == MODE_PVP_MP) ? ZONE_PVP_ARENA : ZONE_TOWN, 1u);
}

/* ==================== Collision & Combat Helpers ==================== */
static uint8_t can_walk_at(int16_t wx, int16_t wy) {
    if (wx < 12 || wy < 12 || wx > 243 || wy > 243) return 0u;
    uint8_t tx0 = (uint8_t)((wx - 4) >> 3), tx1 = (uint8_t)((wx + 4) >> 3);
    uint8_t ty0 = (uint8_t)((wy - 3) >> 3), ty1 = (uint8_t)((wy + 4) >> 3);
    if (map_tile_solid(map_get(tx0, ty0))) return 0u;
    if (map_tile_solid(map_get(tx1, ty0))) return 0u;
    if (map_tile_solid(map_get(tx0, ty1))) return 0u;
    if (map_tile_solid(map_get(tx1, ty1))) return 0u;
    return 1u;
}

static void spawn_proj(uint8_t type, uint8_t owner, int16_t x, int16_t y,
                       int8_t vx, int8_t vy, uint8_t dmg, uint8_t ttl, uint8_t param) {
    uint8_t slot = MAX_PROJS;
    for (uint8_t i = 0; i < MAX_PROJS; i++) {
        if (g_game.projs[i].type == PRJ_NONE) { slot = i; break; }
    }
    if (slot == MAX_PROJS) slot = 0u;
    Projectile *p = &g_game.projs[slot];
    p->type = type; p->owner = owner;
    p->x = x; p->y = y; p->vx = vx; p->vy = vy;
    p->dmg = dmg; p->ttl = ttl; p->param = param;
}

static void damage_enemy(Enemy *e, uint8_t dmg, uint8_t attacker_seat, uint8_t col) {
    if (!e->type) return;
    if (e->armor_melt) dmg = (uint8_t)(dmg + (dmg >> 2));
    if (dmg < 1u) dmg = 1u;
    e->hp -= (int16_t)dmg;
    e->flags |= 2u;
    game_spawn_fx(6u, e->x, e->y - 8, dmg, 0, col, 18u);

    if (e->hp <= 0) {
        uint8_t boss = e->is_boss;
        uint8_t etype = e->type;
        int16_t ex = e->x, ey = e->y;
        e->type = EN_NONE;
        game_spawn_fx(1u, ex, ey, 0, 0, COL_SCARLET, 12u);

        uint16_t xp = (uint16_t)(16u + g_game.zone * 12u + (etype == EN_GIANT ? 32u : 0u));
        if (boss) xp = (uint16_t)(xp * 3u);
        hero_gain_xp(xp);

        if (boss) {
            g_game.boss_alive = 0u;
            g_game.boss_slain_mask |= (uint8_t)(1u << g_game.zone);
            g_game.cam_shake = 8u;
            cp_sfx_levelup();
            game_spawn_loot(ex - 6, ey, g_game.zone, 1u);
            game_spawn_loot(ex + 6, ey, g_game.zone, 0u);
            if (g_game.zone == ZONE_STRONGHOLD) {
                game_toast("GOLIATH SLAIN!");
                g_game.screen = SCR_VICTORY;
            } else {
                game_toast("BOSS SLAIN! EXIT OPEN");
            }
        } else if ((alch_rand() & 1u) == 0u) {
            game_spawn_loot(ex, ey, g_game.zone, 0u);
        }
        (void)attacker_seat;
    }
}

static void damage_hero(Hero *h, uint8_t raw_dmg, uint8_t attacker_seat) {
    if (!h->active || h->hp <= 0 || h->invuln) return;
    uint8_t def = hero_def(h);
    if (h->acid_melt_t) raw_dmg = (uint8_t)(raw_dmg + (raw_dmg >> 2));
    int16_t d = (int16_t)raw_dmg - (int16_t)(def >> 2);
    if (d < 2) d = 2;
    h->hp -= d;
    h->invuln = 15u;
    if (h == &g_game.hero[g_game.local_seat]) g_game.cam_shake = 4u;
    cp_sfx_hurt();
    game_spawn_fx(6u, h->x, h->y - 8, d, 0, COL_SCARLET, 18u);

    if (h->hp <= 0) {
        h->hp = 0;
        if (g_game.mode == MODE_PVP_MP) {
            /* 2..8P Crucible Brawl: last standing player wins the round! */
            uint8_t alive_cnt = 0u, last_alive = 0u;
            for (uint8_t i = 0; i < g_game.num_players; i++) {
                if (g_game.hero[i].active && g_game.hero[i].hp > 0) {
                    alive_cnt++; last_alive = i;
                }
            }
            if (alive_cnt <= 1u) {
                g_game.hero[last_alive].pvp_wins++;
                g_game.pvp_winner = last_alive;
                cp_sfx_levelup();
                if (g_game.hero[last_alive].pvp_wins >= 2u) {
                    g_game.screen = SCR_VICTORY;
                    game_toast("CRUCIBLE CHAMPION!");
                } else {
                    g_game.pvp_round++;
                    g_game.pvp_banner_t = 70u;
                    game_toast("ROUND WON! NEXT ROUND");
                    for (uint8_t i = 0; i < g_game.num_players; i++) {
                        Hero *p = &g_game.hero[i];
                        p->hp = p->max_hp; p->fuel = p->max_fuel;
                        p->burn_timer = 0u; p->slow_timer = 0u; p->acid_melt_t = 0u;
                    }
                    world_load_zone(ZONE_PVP_ARENA, 1u);
                }
            }
        } else {
            uint8_t any_alive = 0u;
            for (uint8_t i = 0; i < g_game.num_players; i++) {
                if (g_game.hero[i].active && g_game.hero[i].hp > 0) any_alive = 1u;
            }
            if (!any_alive) g_game.screen = SCR_GAMEOVER;
            else game_toast("ALLY DOWN! A TO REVIVE");
        }
    }
    (void)attacker_seat;
}

/* ==================== 12 Grounded Skills with Rank Scaling & Synergies ==================== */
static void hero_primary_attack(Hero *h, uint8_t seat, uint8_t aim_oct) {
    if (h->cd_prim) return;
    int8_t vx = k_dx8[aim_oct], vy = k_dy8[aim_oct];
    uint8_t atk = hero_atk(h);
    if (h->cls == CLS_ALCHEMIST) {
        h->cd_prim = 14u;
        spawn_proj(PRJ_FIREBOMB, seat, h->x, h->y, (int8_t)(vx + (vx >> 1)), (int8_t)(vy + (vy >> 1)),
                   (uint8_t)(atk + 2u), 20u, 14u);
        cp_sfx_firebomb();
    } else if (h->cls == CLS_ARTIFICER) {
        h->cd_prim = 11u;
        spawn_proj(PRJ_BOLT, seat, h->x, h->y, (int8_t)(vx * 2), (int8_t)(vy * 2),
                   (uint8_t)(atk + 1u), 24u, 0u);
        cp_sfx_bolt();
    } else {
        h->cd_prim = 13u;
        spawn_proj(PRJ_SLASH_ARC, seat, (int16_t)(h->x + vx * 4), (int16_t)(h->y + vy * 4),
                   vx, vy, (uint8_t)(atk + 4u), 6u, 15u);
        cp_sfx_slash();
    }
}

static void hero_cast_skill(Hero *h, uint8_t seat, uint8_t aim_oct) {
    if (h->cd_skill) return;
    uint8_t sk = h->sel_skill & 3u;
    uint8_t rk = hero_skill_rank(h, sk);
    if (rk == 0u) {
        if (seat == g_game.local_seat) {
            game_toast_P((sk == 2u) ? PSTR("LOCKED! REACH LV 2") : PSTR("LOCKED! REACH LV 4"));
        }
        return;
    }

    static const uint8_t k_cost[4] = { 10u, 12u, 14u, 18u };
    if (h->fuel < (int16_t)k_cost[sk]) {
        if (seat == g_game.local_seat) game_toast("LOW REAGENTS! PRESS E");
        return;
    }
    h->fuel -= (int16_t)k_cost[sk];
    h->cd_skill = (uint8_t)((rk >= 4u) ? 18u : 22u);
    int8_t vx = k_dx8[aim_oct], vy = k_dy8[aim_oct];
    uint8_t atk = (uint8_t)(hero_atk(h) + rk * 4u);

    if (h->cls == CLS_ALCHEMIST) {
        if (sk == 0u) {
            /* 1: NAPHTHA FIREBOMB — Radius grows per rank; Synergy: Vitriol (+15%/rk)! */
            uint8_t vit_rk = hero_skill_rank(h, 1u);
            uint8_t syn_dmg = (uint8_t)(atk + 10u + vit_rk * 3u);
            uint8_t blast_r = (uint8_t)(18u + rk * 4u);
            spawn_proj(PRJ_FIREBOMB, seat, h->x, h->y, vx, vy, syn_dmg, 26u, blast_r);
            cp_sfx_firebomb();
        } else if (sk == 1u) {
            /* 2: VITRIOL ACID VIAL — Wider & longer acid pool with rank! */
            spawn_proj(PRJ_ACID_VIAL, seat, h->x, h->y, vx, vy, (uint8_t)(atk + 4u), 22u,
                       (uint8_t)(16u + rk * 2u));
            cp_sfx_acid();
        } else if (sk == 2u) {
            /* 3: CRYO-BRINE FLASK — 3 shards (R1-2), 5 shards (R3+)! */
            int8_t spread = (rk >= 3u) ? 2 : 1;
            for (int8_t d = -spread; d <= spread; d++) {
                uint8_t o = (uint8_t)((aim_oct + d + 8u) & 7u);
                spawn_proj(PRJ_CRYO_SHARD, seat, h->x, h->y,
                           (int8_t)(k_dx8[o] * 2), (int8_t)(k_dy8[o] * 2),
                           (uint8_t)(atk + 3u), 22u, (uint8_t)(75u + rk * 15u));
            }
            cp_sfx_cryo();
        } else {
            /* 4: QUICKLIME FLASH — Wider stun radius + haste scaling! */
            h->buff_timer = (uint8_t)(150u + rk * 20u);
            int16_t rad = (int16_t)(36 + rk * 6);
            cp_sfx_voltaic();
            game_spawn_fx(5u, h->x, h->y, 0, 0, COL_IVORY, 14u);
            for (uint8_t i = 0; i < MAX_ENEMIES; i++) {
                Enemy *e = &g_game.enemies[i];
                if (!e->type) continue;
                if (iabs16(e->x - h->x) < rad && iabs16(e->y - h->y) < rad) {
                    e->stun_t = (uint8_t)(55u + rk * 15u);
                    damage_enemy(e, (uint8_t)(atk >> 1), seat, COL_GOLD);
                }
            }
            if (g_game.mode == MODE_PVP_MP) {
                for (uint8_t p = 0; p < g_game.num_players; p++) {
                    if (p == seat) continue;
                    Hero *foe = &g_game.hero[p];
                    if (foe->active && foe->hp > 0 && iabs16(foe->x - h->x) < rad && iabs16(foe->y - h->y) < rad) {
                        foe->slow_timer = (uint8_t)(65u + rk * 10u);
                        damage_hero(foe, (uint8_t)(atk >> 1), seat);
                    }
                }
            }
        }
    } else if (h->cls == CLS_ARTIFICER) {
        if (sk == 0u) {
            /* 1: VOLTAIC ARC COIL — Chains to (2 + rk) targets! Synergy: Sentry (+3/rk) & +40% vs Chilled! */
            uint8_t max_jumps = (uint8_t)(2u + rk);
            uint8_t sen_rk = hero_skill_rank(h, 3u);
            uint8_t base_d = (uint8_t)(atk + 8u + sen_rk * 3u);
            int16_t range = (int16_t)(56 + rk * 6);
            cp_sfx_voltaic();
            int16_t lx = h->x, ly = h->y;
            uint8_t hits = 0u;
            if (g_game.mode == MODE_PVP_MP) {
                for (uint8_t p = 0; p < g_game.num_players && hits < max_jumps; p++) {
                    if (p == seat) continue;
                    Hero *foe = &g_game.hero[p];
                    if (foe->active && foe->hp > 0 && iabs16(foe->x - lx) < range && iabs16(foe->y - ly) < range) {
                        uint8_t d = foe->slow_timer ? (uint8_t)(base_d + (base_d >> 1)) : base_d;
                        game_spawn_fx(2u, lx, ly, foe->x, foe->y, COL_VOLTAIC, 10u);
                        lx = foe->x; ly = foe->y;
                        damage_hero(foe, d, seat);
                        hits++;
                    }
                }
            }
            for (uint8_t i = 0; i < MAX_ENEMIES && hits < max_jumps; i++) {
                Enemy *e = &g_game.enemies[i];
                if (!e->type) continue;
                if (iabs16(e->x - lx) < range && iabs16(e->y - ly) < range) {
                    uint8_t d = base_d;
                    if (e->slow_t) {
                        d = (uint8_t)(d + (d >> 1)); /* OVERCHARGE SYNERGY! */
                        if (seat == g_game.local_seat) game_toast("VOLTAIC OVERCHARGE!");
                    }
                    game_spawn_fx(2u, lx, ly, e->x, e->y, COL_VOLTAIC, 10u);
                    lx = e->x; ly = e->y;
                    damage_enemy(e, d, seat, COL_VOLTAIC);
                    hits++;
                }
            }
            if (!hits) {
                game_spawn_fx(2u, h->x, h->y, (int16_t)(h->x + vx * 18), (int16_t)(h->y + vy * 18), COL_VOLTAIC, 8u);
            }
        } else if (sk == 1u) {
            /* 2: CLOCKWORK REPEATER — 3 bolts (R1-2), 5 bolts (R3+)! */
            int8_t spread = (rk >= 3u) ? 2 : 1;
            for (int8_t d = -spread; d <= spread; d++) {
                uint8_t o = (uint8_t)((aim_oct + d + 8u) & 7u);
                spawn_proj(PRJ_BOLT, seat, h->x, h->y,
                           (int8_t)(k_dx8[o] * 2), (int8_t)(k_dy8[o] * 2), (uint8_t)(atk + 4u), 24u, 0u);
            }
            cp_sfx_bolt();
        } else if (sk == 2u) {
            /* 3: PNEUMATIC SHOCK-LANCE — Scales knockback & damage with rank! */
            spawn_proj(PRJ_STEAM_LANCE, seat, h->x, h->y, (int8_t)(vx * 2), (int8_t)(vy * 2),
                       (uint8_t)(atk + 11u), (uint8_t)(18u + rk * 2u), (uint8_t)(1u + rk));
            cp_sfx_cryo();
        } else {
            /* 4: CLOCKWORK SENTRY TURRET — Faster fire rate & uptime with rank! */
            uint8_t rate = (rk >= 4u) ? 9u : (uint8_t)(21u - rk * 3u);
            spawn_proj(PRJ_TURRET, seat, h->x, h->y, 0, 0, (uint8_t)(atk + 2u), 240u, rate);
            cp_sfx_ui_click();
            if (seat == g_game.local_seat) game_toast("SENTRY DEPLOYED!");
        }
    } else {
        if (sk == 0u) {
            /* 1: BROADSWORD CLEAVE — Wider arc per rank; Synergy: Bash (+3/rk) & +50% CRUSHING BLOW vs Stunned! */
            uint8_t bsh_rk = hero_skill_rank(h, 1u);
            uint8_t base_d = (uint8_t)(atk + 11u + bsh_rk * 3u);
            int16_t rad = (int16_t)(24 + rk * 4);
            cp_sfx_slash();
            game_spawn_fx(4u, h->x, h->y, 0, 0, COL_STEEL, 10u);
            for (uint8_t i = 0; i < MAX_ENEMIES; i++) {
                Enemy *e = &g_game.enemies[i];
                if (!e->type) continue;
                if (iabs16(e->x - h->x) < rad && iabs16(e->y - h->y) < rad) {
                    uint8_t d = base_d;
                    if (e->stun_t) {
                        d = (uint8_t)(d + (d >> 1)); /* CRUSHING BLOW SYNERGY! */
                        if (seat == g_game.local_seat) game_toast("CRUSHING BLOW!");
                    }
                    damage_enemy(e, d, seat, COL_IVORY);
                }
            }
            if (g_game.mode == MODE_PVP_MP) {
                for (uint8_t p = 0; p < g_game.num_players; p++) {
                    if (p == seat) continue;
                    Hero *foe = &g_game.hero[p];
                    if (foe->active && foe->hp > 0 && iabs16(foe->x - h->x) < rad && iabs16(foe->y - h->y) < rad) {
                        uint8_t d = foe->slow_timer ? (uint8_t)(base_d + (base_d >> 1)) : base_d;
                        damage_hero(foe, d, seat);
                    }
                }
            }
        } else if (sk == 1u) {
            /* 2: IRON BUCKLER BASH — Shield lunge + scaling stun & Iron Guard! */
            h->buff_timer = (uint8_t)(150u + rk * 20u);
            int16_t nx = h->x + vx * (6 + rk), ny = h->y + vy * (6 + rk);
            if (can_walk_at(nx, ny)) { h->x = nx; h->y = ny; }
            cp_sfx_giant_slam();
            game_spawn_fx(4u, h->x, h->y, 0, 0, COL_GOLD, 10u);
            for (uint8_t i = 0; i < MAX_ENEMIES; i++) {
                Enemy *e = &g_game.enemies[i];
                if (!e->type) continue;
                if (iabs16(e->x - h->x) < 26 && iabs16(e->y - h->y) < 26) {
                    e->stun_t = (uint8_t)(50u + rk * 12u);
                    damage_enemy(e, (uint8_t)(atk + 7u), seat, COL_GOLD);
                }
            }
            if (g_game.mode == MODE_PVP_MP) {
                for (uint8_t p = 0; p < g_game.num_players; p++) {
                    if (p == seat) continue;
                    Hero *foe = &g_game.hero[p];
                    if (foe->active && foe->hp > 0 && iabs16(foe->x - h->x) < 26 && iabs16(foe->y - h->y) < 26) {
                        foe->slow_timer = (uint8_t)(55u + rk * 10u);
                        damage_hero(foe, (uint8_t)(atk + 6u), seat);
                    }
                }
            }
        } else if (sk == 2u) {
            /* 3: FRANCISCA THROWING AXE — Twin axes at R3+! */
            spawn_proj(PRJ_AXE, seat, h->x, h->y, (int8_t)(vx * 2), (int8_t)(vy * 2),
                       (uint8_t)(atk + 11u), 24u, 1u);
            if (rk >= 3u) {
                uint8_t o2 = (uint8_t)((aim_oct + 1u) & 7u);
                spawn_proj(PRJ_AXE, seat, h->x, h->y, (int8_t)(k_dx8[o2] * 2), (int8_t)(k_dy8[o2] * 2),
                           (uint8_t)(atk + 9u), 24u, 1u);
            }
            cp_sfx_slash();
        } else {
            /* 4: FORGE-HORN WARCRY — Rallies ALL 2..8 Co-op party allies! */
            uint8_t dur = (uint8_t)(180u + rk * 15u);
            h->buff_timer = dur;
            if (g_game.mode == MODE_COOP_MP) {
                for (uint8_t p = 0; p < g_game.num_players; p++) {
                    if (g_game.hero[p].active && g_game.hero[p].hp > 0) {
                        g_game.hero[p].buff_timer = dur;
                    }
                }
            }
            cp_sfx_levelup();
            game_spawn_fx(4u, h->x, h->y, 0, 0, COL_EMBER, 14u);
            if (seat == g_game.local_seat) game_toast("PARTY WARCRY! ATK+DEF");
        }
    }
}

static void hero_interact(Hero *h, uint8_t seat) {
    /* 1. Revive any fallen Co-op ally (2..8P) */
    if (g_game.mode == MODE_COOP_MP) {
        for (uint8_t p = 0; p < g_game.num_players; p++) {
            if (p == seat) continue;
            Hero *ally = &g_game.hero[p];
            if (ally->active && ally->hp <= 0 && iabs16(ally->x - h->x) < 22 && iabs16(ally->y - h->y) < 22) {
                ally->hp = (int16_t)(ally->max_hp >> 1);
                cp_sfx_tonic();
                game_toast("ALLY REVIVED!");
                return;
            }
        }
    }

    /* 2. Pick up nearby Ground Loot */
    for (uint8_t i = 0; i < MAX_LOOT; i++) {
        GroundLoot *l = &g_game.loot[i];
        if (l->type == ITEM_NONE) continue;
        if (iabs16(l->x - h->x) < 16 && iabs16(l->y - h->y) < 16) {
            if (l->type == ITEM_GOLD) {
                if (seat == g_game.local_seat) {
                    g_game.sheet.gold = (uint16_t)(g_game.sheet.gold + l->power);
                    game_toast("FOUND GOLD COINS");
                }
                cp_sfx_loot(); l->type = ITEM_NONE; return;
            } else if (l->type == ITEM_SALVE) {
                if (h->salves < 9u) h->salves++;
                cp_sfx_loot();
                if (seat == g_game.local_seat) game_toast("HEALTH SALVE +1");
                l->type = ITEM_NONE; return;
            } else if (l->type == ITEM_REAGENT) {
                if (h->flasks < 9u) h->flasks++;
                cp_sfx_loot();
                if (seat == g_game.local_seat) game_toast("REAGENT FLASK +1");
                l->type = ITEM_NONE; return;
            } else if (l->type == ITEM_CHEM) {
                if (seat == g_game.local_seat) {
                    if (g_game.sheet.reagents < 25u) g_game.sheet.reagents = (uint8_t)(g_game.sheet.reagents + l->power);
                    game_toast("SULFUR & SALTPETER");
                }
                cp_sfx_loot(); l->type = ITEM_NONE; return;
            } else {
                uint8_t *eqp = (l->type == ITEM_WEAPON) ? &h->eq_weap_pwr :
                               ((l->type == ITEM_ARMOR) ? &h->eq_arm_pwr : &h->eq_gad_pwr);
                uint8_t eq_idx = (uint8_t)(l->type - ITEM_WEAPON);
                if (l->power > *eqp) {
                    uint8_t old_pwr = *eqp;
                    *eqp = l->power;
                    hero_recalc_stats(h);
                    if (seat == g_game.local_seat) {
                        uint8_t old_rar = g_game.sheet.eq_rar[eq_idx];
                        g_game.sheet.eq_rar[eq_idx] = l->rarity;
                        for (uint8_t b = 0; b < INV_SLOTS; b++) {
                            if (g_game.sheet.bag[b].type == ITEM_NONE) {
                                g_game.sheet.bag[b].type = l->type;
                                g_game.sheet.bag[b].power = old_pwr;
                                g_game.sheet.bag[b].rarity = old_rar;
                                break;
                            }
                        }
                        game_toast("EQUIPPED BETTER GEAR!");
                    }
                    cp_sfx_levelup(); l->type = ITEM_NONE; return;
                }
                if (seat == g_game.local_seat) {
                    for (uint8_t b = 0; b < INV_SLOTS; b++) {
                        if (g_game.sheet.bag[b].type == ITEM_NONE) {
                            g_game.sheet.bag[b].type = l->type;
                            g_game.sheet.bag[b].rarity = l->rarity;
                            g_game.sheet.bag[b].power = l->power;
                            g_game.sheet.bag[b].sub = l->sub;
                            cp_sfx_loot(); game_toast("STOWED IN PACK");
                            l->type = ITEM_NONE; return;
                        }
                    }
                    game_toast("PACK FULL! SALVAGE [I]");
                }
                return;
            }
        }
    }

    /* 3. Open Iron Treasure Chests */
    for (uint8_t i = 0; i < MAX_CHESTS; i++) {
        Chest *c = &g_game.chests[i];
        if (c->opened || (c->tx == 0u && c->ty == 0u)) continue;
        int16_t cx = (int16_t)c->tx * 8 + 4, cy = (int16_t)c->ty * 8 + 4;
        if (iabs16(cx - h->x) < 18 && iabs16(cy - h->y) < 18) {
            c->opened = 1u;
            cp_sfx_loot();
            game_spawn_loot(cx, cy + 4, c->tier, 1u);
            game_spawn_loot(cx - 6, cy + 4, c->tier, 0u);
            if (seat == g_game.local_seat) game_toast("IRON CHEST OPENED!");
            return;
        }
    }

    /* 4. Town NPCs & Alchemy Crucible Bench */
    if (g_game.zone == ZONE_TOWN && seat == g_game.local_seat) {
        if (iabs16(h->x - 60) < 22 && iabs16(h->y - 76) < 22) {
            h->hp = h->max_hp; h->fuel = h->max_fuel;
            g_game.npc_id = 0u; g_game.overlay = OVL_NPC_TOWN; g_game.ovl_cur = 0u;
            cp_sfx_tonic(); return;
        }
        if (iabs16(h->x - 188) < 22 && iabs16(h->y - 76) < 22) {
            g_game.npc_id = 1u; g_game.overlay = OVL_NPC_TOWN; g_game.ovl_cur = 0u;
            cp_sfx_ui_click(); return;
        }
        if (iabs16(h->x - 84) < 22 && iabs16(h->y - 168) < 22) {
            g_game.npc_id = 2u; g_game.overlay = OVL_NPC_TOWN; g_game.ovl_cur = 0u;
            cp_sfx_ui_click(); return;
        }
    }

    /* 5. Stairs / Zone Portals */
    uint8_t tx = (uint8_t)(h->x >> 3), ty = (uint8_t)(h->y >> 3);
    for (int8_t dy = -1; dy <= 1; dy++) {
        for (int8_t dx = -1; dx <= 1; dx++) {
            uint8_t lt = map_get((uint8_t)(tx + dx), (uint8_t)(ty + dy));
            if (lt == LT_STAIRS_DOWN && g_game.zone < ZONE_STRONGHOLD && g_game.zone != ZONE_PVP_ARENA) {
                if (g_game.zone != ZONE_TOWN && g_game.boss_alive) {
                    if (seat == g_game.local_seat) game_toast("SLAY ZONE BOSS FIRST!");
                    return;
                }
                cp_sfx_ui_click();
                world_load_zone((uint8_t)(g_game.zone + 1u), 1u);
                return;
            }
            if (lt == LT_STAIRS_UP && g_game.zone > ZONE_TOWN && g_game.zone != ZONE_PVP_ARENA) {
                cp_sfx_ui_click();
                world_load_zone(ZONE_TOWN, 0u);
                return;
            }
        }
    }
}

/* ==================== Input Packing & Full Mouse+Pad+Kbd Overlays ==================== */
static void update_mouse_pos(const SnesPadState *pad) {
    if (!pad->mouse_present) return;
    g_game.mouse_active = 1u;
    int16_t mx = (int16_t)g_game.mouse_x + pad->mouse_dx;
    int16_t my = (int16_t)g_game.mouse_y + pad->mouse_dy;
    if (mx < 0) mx = 0; else if (mx >= (int16_t)FB_W) mx = (int16_t)(FB_W - 1u);
    if (my < 0) my = 0; else if (my >= (int16_t)FB_H) my = (int16_t)(FB_H - 1u);
    g_game.mouse_x = (uint8_t)mx;
    g_game.mouse_y = (uint8_t)my;
}

uint16_t game_build_local_net_input(const SnesPadState *pad) {
    Hero *h = &g_game.hero[g_game.local_seat];
    uint16_t out = 0u;

    update_mouse_pos(pad);

    if (g_game.overlay != OVL_NONE) {
        out |= (uint16_t)(h->sel_skill & 3u) << 6;
        out |= (uint16_t)(h->cls & 3u) << 14;
        return out;
    }

    uint8_t up = ((pad->held & BTN_UP)    || (pad->kbd_move_held & 1u)) ? 1u : 0u;
    uint8_t dn = ((pad->held & BTN_DOWN)  || (pad->kbd_move_held & 2u)) ? 1u : 0u;
    uint8_t lt = ((pad->held & BTN_LEFT)  || (pad->kbd_move_held & 4u)) ? 1u : 0u;
    uint8_t rt = ((pad->held & BTN_RIGHT) || (pad->kbd_move_held & 8u)) ? 1u : 0u;

    uint8_t prim  = ((pad->held & BTN_Y) || (pad->kbd_act_held & 1u)) ? 1u : 0u;
    uint8_t skill = ((pad->held & BTN_B) || (pad->kbd_act_held & 2u)) ? 1u : 0u;
    uint8_t inter = ((pad->pressed & BTN_A) || pad->key == 'G' || pad->key == KEY_ENTER) ? 1u : 0u;
    uint8_t salve = (((pad->pressed & BTN_X) && !(pad->held & BTN_L)) || pad->key == 'Q') ? 1u : 0u;
    uint8_t flask = (((pad->pressed & BTN_X) &&  (pad->held & BTN_L)) || pad->key == 'E') ? 1u : 0u;

    if (pad->pressed & BTN_L) h->sel_skill = (uint8_t)((h->sel_skill + 3u) & 3u);
    if (pad->pressed & BTN_R) h->sel_skill = (uint8_t)((h->sel_skill + 1u) & 3u);
    if (pad->key >= '1' && pad->key <= '4') h->sel_skill = (uint8_t)(pad->key - '1');

    uint8_t aim_oct = vec_to_oct(h->dir_x, h->dir_y);

    if (g_game.mouse_active && g_game.mouse_y < VIEW_H) {
        int16_t wx = g_game.cam_x + g_game.mouse_x;
        int16_t wy = g_game.cam_y + g_game.mouse_y;
        int16_t mdx = wx - h->x, mdy = wy - h->y;
        if (pad->mouse_btn_held & (MOUSE_BTN_LEFT | MOUSE_BTN_RIGHT)) {
            aim_oct = vec_to_oct(mdx, mdy);
        }
        if (pad->mouse_btn_held & MOUSE_BTN_LEFT) {
            uint8_t clicked_target = 0u;
            for (uint8_t i = 0; i < MAX_ENEMIES; i++) {
                if (g_game.enemies[i].type &&
                    iabs16(g_game.enemies[i].x - wx) < 14 && iabs16(g_game.enemies[i].y - wy) < 14) {
                    prim = 1u; clicked_target = 1u; break;
                }
            }
            if (!clicked_target && (pad->mouse_btn_pressed & MOUSE_BTN_LEFT)) inter = 1u;
            if (!clicked_target) {
                if (mdx < -5) lt = 1u; else if (mdx > 5) rt = 1u;
                if (mdy < -5) up = 1u; else if (mdy > 5) dn = 1u;
            }
        }
        if (pad->mouse_btn_held & MOUSE_BTN_RIGHT) skill = 1u;
    } else if (g_game.mouse_active && (pad->mouse_btn_pressed & MOUSE_BTN_LEFT) && g_game.mouse_y >= HUD_Y0) {
        /* Click HUD Orbs, Skill Slots 1..4, or bottom I/C/M quick tabs! */
        if (g_game.mouse_x < 22u) salve = 1u;
        else if (g_game.mouse_x >= 106u) flask = 1u;
        else if (g_game.mouse_y < 88u && g_game.mouse_x >= 32u && g_game.mouse_x < 96u) {
            h->sel_skill = (uint8_t)((g_game.mouse_x - 32u) >> 4);
            cp_sfx_ui_click();
        } else if (g_game.mouse_y >= 88u && g_game.mouse_x >= 88u && g_game.mouse_x < 105u) {
            /* Click '+' / stats corner to open Character & Skill Sheet! */
            g_game.overlay = OVL_CHARACTER; g_game.ovl_cur = 0u; cp_sfx_ui_click();
        }
    } else if (up || dn || lt || rt) {
        int8_t mx = (int8_t)(rt ? 1 : (lt ? -1 : 0));
        int8_t my = (int8_t)(dn ? 1 : (up ? -1 : 0));
        aim_oct = vec_to_oct(mx, my);
    }

    if (up) out |= 1u << 0;
    if (dn) out |= 1u << 1;
    if (lt) out |= 1u << 2;
    if (rt) out |= 1u << 3;
    if (prim)  out |= 1u << 4;
    if (skill) out |= 1u << 5;
    out |= (uint16_t)(h->sel_skill & 3u) << 6;
    if (inter) out |= 1u << 8;
    if (salve) out |= 1u << 9;
    if (flask) out |= 1u << 10;
    out |= (uint16_t)(aim_oct & 7u) << 11;
    out |= (uint16_t)(h->cls & 3u) << 14;
    return out;
}

static const char k_qc0[] PROGMEM = "FOLLOW ME!";
static const char k_qc1[] PROGMEM = "NEED HEALING!";
static const char k_qc2[] PROGMEM = "ATTACK BOSS!";
static const char k_qc3[] PROGMEM = "HOLD POSITION!";
static const char k_qc4[] PROGMEM = "GOOD FIGHT!";
static const char k_qc5[] PROGMEM = "READY UP!";

static void send_quick_callout(uint8_t idx) {
    static const char *const k_qcs[6] PROGMEM = { k_qc0, k_qc1, k_qc2, k_qc3, k_qc4, k_qc5 };
    if (idx >= 6u) idx = 0u;
    const char *ps = (const char *)pgm_read_word(&k_qcs[idx]);
    char buf[20];
    uint8_t i = 0u;
    while (i < 19u) {
        char c = (char)pgm_read_byte(ps + i);
        buf[i] = c;
        if (!c) break;
        i++;
    }
    buf[i] = '\0';
    alch_net_send_chat((uint8_t)(idx + 1u), buf);
}

static void toast_voice_mode(void) {
    if (g_net.voice_mode == VOICE_MODE_PTT)       game_toast("VOICE: PTT (V / L+R)");
    else if (g_net.voice_mode == VOICE_MODE_OPEN) game_toast("VOICE: OPEN MIC");
    else                                          game_toast("VOICE: MUTED");
}

static void handle_chat_overlay_input(const SnesPadState *pad, uint8_t mclick, uint8_t mx, uint8_t my) {
    if (pad->key == KEY_ESC || (mclick && mx >= 106u && mx <= 122u && my >= 2u && my <= 13u)) {
        g_game.overlay = OVL_NONE; g_game.chat_len = 0u; g_game.chat_in[0] = '\0';
        cp_sfx_ui_click(); return;
    }
    /* Keyboard live typing inside Party Chat */
    if (pad->key == KEY_BACKSPACE) {
        if (g_game.chat_len > 0u) g_game.chat_in[--g_game.chat_len] = '\0';
        return;
    }
    if (pad->key >= 0x20u && pad->key <= 0x5Fu && g_game.chat_len < 20u) {
        g_game.chat_in[g_game.chat_len++] = (char)pad->key;
        g_game.chat_in[g_game.chat_len] = '\0';
        return;
    }
    uint8_t nav_u = ((pad->pressed & BTN_UP)   || pad->key == KEY_UP) ? 1u : 0u;
    uint8_t nav_d = ((pad->pressed & BTN_DOWN) || pad->key == KEY_DOWN) ? 1u : 0u;
    uint8_t ok    = ((pad->pressed & (BTN_A | BTN_Y)) || pad->key == KEY_ENTER) ? 1u : 0u;
    if (nav_u) g_game.ovl_cur = (uint8_t)((g_game.ovl_cur + 6u) % 7u);
    if (nav_d) g_game.ovl_cur = (uint8_t)((g_game.ovl_cur + 1u) % 7u);
    if (mclick && mx >= 10u && mx <= 118u && my >= 16u && my < 58u) {
        g_game.ovl_cur = (uint8_t)((my - 16u) / 6u);
        if (g_game.ovl_cur > 6u) g_game.ovl_cur = 6u;
        ok = 1u;
    }
    if (ok) {
        if (g_game.chat_len > 0u && pad->key == KEY_ENTER) {
            alch_net_send_chat(0u, g_game.chat_in);
            g_game.chat_len = 0u; g_game.chat_in[0] = '\0';
            g_game.overlay = OVL_NONE;
        } else if (g_game.ovl_cur < 6u) {
            send_quick_callout(g_game.ovl_cur);
            g_game.overlay = OVL_NONE;
        } else {
            alch_net_cycle_voice_mode();
            toast_voice_mode();
        }
    } else if ((pad->pressed & BTN_B) && g_game.chat_len == 0u) {
        g_game.overlay = OVL_NONE; cp_sfx_ui_click();
    }
}

static void handle_local_overlays(const SnesPadState *pad) {
    Hero *h = &g_game.hero[g_game.local_seat];

    /* If Chat overlay is active, route keyboard typing directly to it first! */
    if (g_game.overlay == OVL_CHAT) {
        uint8_t mc = (g_game.mouse_active && (pad->mouse_btn_pressed & MOUSE_BTN_LEFT)) ? 1u : 0u;
        handle_chat_overlay_input(pad, mc, g_game.mouse_x, g_game.mouse_y);
        return;
    }

    /* Quick voice mode toggle: N key or L+B chord */
    if (pad->key == 'N' || ((pad->held & BTN_L) && (pad->pressed & BTN_B))) {
        alch_net_cycle_voice_mode();
        toast_voice_mode();
        return;
    }
    /* Open Party Chat & Voice overlay: T / '/' key or L+SELECT chord */
    if (pad->key == 'T' || pad->key == '/' || ((pad->held & BTN_L) && (pad->pressed & BTN_SELECT))) {
        g_game.overlay = OVL_CHAT;
        g_game.ovl_cur = 0u; g_game.chat_len = 0u; g_game.chat_in[0] = '\0';
        cp_sfx_ui_click(); return;
    }

    if (pad->key == 'M' || pad->key == KEY_TAB) {
        g_game.overlay = (g_game.overlay == OVL_AUTOMAP) ? OVL_NONE : OVL_AUTOMAP;
        cp_sfx_ui_click(); return;
    }
    if (pad->key == 'I') {
        g_game.overlay = (g_game.overlay == OVL_INVENTORY) ? OVL_NONE : OVL_INVENTORY;
        g_game.ovl_cur = 0u; cp_sfx_ui_click(); return;
    }
    if (pad->key == 'C') {
        g_game.overlay = (g_game.overlay == OVL_CHARACTER) ? OVL_NONE : OVL_CHARACTER;
        g_game.ovl_cur = 0u; cp_sfx_ui_click(); return;
    }
    if (pad->pressed & BTN_SELECT) {
        /* Cycle Automap(1) -> Pack(2) -> Stats(3) -> Chat&Voice(6) -> None(0) */
        if (g_game.overlay == OVL_NONE)           g_game.overlay = OVL_AUTOMAP;
        else if (g_game.overlay == OVL_AUTOMAP)   g_game.overlay = OVL_INVENTORY;
        else if (g_game.overlay == OVL_INVENTORY) g_game.overlay = OVL_CHARACTER;
        else if (g_game.overlay == OVL_CHARACTER) g_game.overlay = OVL_CHAT;
        else                                      g_game.overlay = OVL_NONE;
        g_game.ovl_cur = 0u; g_game.chat_len = 0u; g_game.chat_in[0] = '\0';
        cp_sfx_ui_click(); return;
    }
    if ((pad->pressed & BTN_START) || pad->key == KEY_ESC) {
        if (g_game.overlay != OVL_NONE) g_game.overlay = OVL_NONE;
        else { g_game.overlay = OVL_PAUSE; g_game.ovl_cur = 0u; }
        cp_sfx_ui_click(); return;
    }

    if (g_game.overlay == OVL_NONE) return;

    uint8_t mclick = (g_game.mouse_active && (pad->mouse_btn_pressed & MOUSE_BTN_LEFT)) ? 1u : 0u;
    uint8_t rclick = (g_game.mouse_active && (pad->mouse_btn_pressed & MOUSE_BTN_RIGHT)) ? 1u : 0u;
    uint8_t mx = g_game.mouse_x, my = g_game.mouse_y;

    /* Clicking top-right [X] close button on any overlay closes it! */
    if (mclick && mx >= 106u && mx <= 122u && my >= 2u && my <= 13u) {
        g_game.overlay = OVL_NONE; cp_sfx_ui_click(); return;
    }

    uint8_t nav_u = ((pad->pressed & BTN_UP)   || pad->key == 'W' || pad->key == KEY_UP) ? 1u : 0u;
    uint8_t nav_d = ((pad->pressed & BTN_DOWN) || pad->key == 'S' || pad->key == KEY_DOWN) ? 1u : 0u;
    uint8_t ok    = ((pad->pressed & (BTN_A | BTN_Y)) || pad->key == KEY_ENTER || pad->key == ' ') ? 1u : 0u;
    uint8_t alt   = ((pad->pressed & BTN_B) || pad->key == 'X') ? 1u : 0u;

    if (g_game.overlay == OVL_INVENTORY) {
        if (nav_u) g_game.ovl_cur = (uint8_t)((g_game.ovl_cur + 7u) & 7u);
        if (nav_d) g_game.ovl_cur = (uint8_t)((g_game.ovl_cur + 1u) & 7u);
        /* Mouse direct hit-testing on Pack rows (y=21..56) and Alchemy Craft rows (y=58..71)! */
        if ((mclick || rclick) && mx >= 10u && mx <= 118u) {
            if (my >= 21u && my < 57u) {
                g_game.ovl_cur = (uint8_t)((my - 21u) / 6u);
                if (mclick) ok = 1u; else alt = 1u;
            } else if (my >= 57u && my < 64u) {
                g_game.ovl_cur = 6u; if (mclick) ok = 1u;
            } else if (my >= 64u && my <= 72u) {
                g_game.ovl_cur = 7u; if (mclick) ok = 1u;
            }
        }
        if (ok) {
            if (g_game.ovl_cur < INV_SLOTS) {
                ItemSlot *it = &g_game.sheet.bag[g_game.ovl_cur];
                if (it->type >= ITEM_WEAPON && it->type <= ITEM_GADGET) {
                    uint8_t eqi = (uint8_t)(it->type - ITEM_WEAPON);
                    uint8_t *eqp = (eqi == 0u) ? &h->eq_weap_pwr : ((eqi == 1u) ? &h->eq_arm_pwr : &h->eq_gad_pwr);
                    uint8_t op = *eqp, orar = g_game.sheet.eq_rar[eqi];
                    *eqp = it->power; g_game.sheet.eq_rar[eqi] = it->rarity;
                    it->power = op; it->rarity = orar;
                    hero_recalc_stats(h); cp_sfx_ui_click(); game_toast("SWAPPED GEAR");
                }
            } else if (g_game.ovl_cur == 6u) {
                if (g_game.sheet.reagents >= 2u) {
                    g_game.sheet.reagents -= 2u;
                    if (h->salves < 9u) h->salves++;
                    if (h->flasks < 9u) h->flasks++;
                    cp_sfx_tonic(); game_toast("BREWED SALVE+FLASK");
                } else game_toast("NEED 2 REAGENTS");
            } else {
                if (g_game.sheet.reagents >= 3u) {
                    g_game.sheet.reagents -= 3u;
                    h->eq_weap_pwr += 2u;
                    if (g_game.sheet.eq_rar[0] < RAR_CRUCIBLE) g_game.sheet.eq_rar[0]++;
                    cp_sfx_levelup(); game_toast("TEMPERED WEAPON +2");
                } else game_toast("NEED 3 REAGENTS");
            }
        } else if (alt && g_game.ovl_cur < INV_SLOTS) {
            if (g_game.sheet.bag[g_game.ovl_cur].type != ITEM_NONE) {
                g_game.sheet.gold = (uint16_t)(g_game.sheet.gold + 10u + g_game.sheet.bag[g_game.ovl_cur].power);
                if (g_game.sheet.reagents < 25u) g_game.sheet.reagents++;
                g_game.sheet.bag[g_game.ovl_cur].type = ITEM_NONE;
                cp_sfx_loot(); game_toast("SALVAGED FOR GOLD+CHEM");
            }
        }
    } else if (g_game.overlay == OVL_CHARACTER) {
        if (nav_u) g_game.ovl_cur = (uint8_t)((g_game.ovl_cur + 7u) & 7u);
        if (nav_d) g_game.ovl_cur = (uint8_t)((g_game.ovl_cur + 1u) & 7u);
        /* Mouse direct hit-testing on Left column (STR/DEX/ENG/VIT) & Right column (4 Skills)! */
        if (mclick && my >= 22u && my < 50u) {
            uint8_t row = (uint8_t)((my - 22u) / 7u);
            if (row < 4u) {
                if (mx >= 12u && mx < 58u)      { g_game.ovl_cur = row; ok = 1u; }
                else if (mx >= 58u && mx < 118u){ g_game.ovl_cur = (uint8_t)(4u + row); ok = 1u; }
            }
        }
        if (ok) {
            if (g_game.ovl_cur < 4u && g_game.sheet.stat_pts > 0u) {
                g_game.sheet.stat_pts--;
                if (g_game.ovl_cur == 0u) h->str++;
                else if (g_game.ovl_cur == 1u) h->dex++;
                else if (g_game.ovl_cur == 2u) h->eng++;
                else h->vit++;
                hero_recalc_stats(h); cp_sfx_ui_click();
            } else if (g_game.ovl_cur >= 4u && g_game.sheet.skill_pts > 0u) {
                uint8_t si = (uint8_t)(g_game.ovl_cur - 4u);
                uint8_t rk = hero_skill_rank(h, si);
                if (h->lvl < SKILL_REQ_LVL(si)) {
                    game_toast_P((si == 2u) ? PSTR("REQUIRES LEVEL 2") : PSTR("REQUIRES LEVEL 4"));
                } else if (rk < 5u) {
                    g_game.sheet.skill_pts--;
                    hero_set_skill_rank(h, si, (uint8_t)(rk + 1u));
                    cp_sfx_levelup();
                }
            }
        }
    } else if (g_game.overlay == OVL_NPC_TOWN) {
        if (nav_u) g_game.ovl_cur = (uint8_t)((g_game.ovl_cur + 2u) % 3u);
        if (nav_d) g_game.ovl_cur = (uint8_t)((g_game.ovl_cur + 1u) % 3u);
        if (mclick && mx >= 14u && mx <= 114u && my >= 26u && my < 56u) {
            g_game.ovl_cur = (uint8_t)((my - 26u) / 10u);
            if (g_game.ovl_cur > 2u) g_game.ovl_cur = 2u;
            ok = 1u;
        }
        if (ok) {
            if (g_game.ovl_cur == 2u) { g_game.overlay = OVL_NONE; cp_sfx_ui_click(); return; }
            if (g_game.npc_id == 0u) {
                if (g_game.ovl_cur == 0u && g_game.sheet.gold >= 15u && h->salves < 9u) {
                    g_game.sheet.gold -= 15u; h->salves++; cp_sfx_tonic(); game_toast("BOUGHT HEALTH SALVE");
                } else if (g_game.ovl_cur == 1u && g_game.sheet.gold >= 15u && h->flasks < 9u) {
                    g_game.sheet.gold -= 15u; h->flasks++; cp_sfx_tonic(); game_toast("BOUGHT REAGENT FLASK");
                } else game_toast("NEED 15G OR FULL");
            } else if (g_game.npc_id == 1u) {
                if (g_game.ovl_cur == 0u && g_game.sheet.gold >= 30u) {
                    g_game.sheet.gold -= 30u; h->eq_weap_pwr += 3u; cp_sfx_levelup(); game_toast("FORGED WEAPON +3");
                } else if (g_game.ovl_cur == 1u && g_game.sheet.gold >= 30u) {
                    g_game.sheet.gold -= 30u; h->eq_arm_pwr += 3u; hero_recalc_stats(h);
                    cp_sfx_levelup(); game_toast("REINFORCED ARMOR +3");
                } else game_toast("NEED 30 GOLD");
            } else {
                if (g_game.ovl_cur == 0u && g_game.sheet.reagents >= 2u) {
                    g_game.sheet.reagents -= 2u;
                    if (h->salves < 9u) h->salves++;
                    if (h->flasks < 9u) h->flasks++;
                    cp_sfx_tonic(); game_toast("DISTILLED TONICS!");
                } else if (g_game.ovl_cur == 1u && g_game.sheet.reagents >= 3u) {
                    g_game.sheet.reagents -= 3u; h->eq_gad_pwr += 3u; hero_recalc_stats(h);
                    cp_sfx_levelup(); game_toast("UPGRADED CATALYST +3");
                } else game_toast("NEED MORE REAGENTS");
            }
        }
    } else if (g_game.overlay == OVL_PAUSE) {
        if (nav_u || nav_d) g_game.ovl_cur ^= 1u;
        if (mclick && mx >= 30u && mx <= 98u && my >= 33u && my < 53u) {
            g_game.ovl_cur = (my < 43u) ? 0u : 1u;
            ok = 1u;
        }
        if (ok) {
            if (g_game.ovl_cur == 0u) g_game.overlay = OVL_NONE;
            else { alch_net_leave(); g_game.overlay = OVL_NONE; g_game.screen = SCR_TITLE; }
            cp_sfx_ui_click();
        }
    }
}

/* ==================== Hero / Projectile / Enemy Ticks ==================== */
static void tick_hero(Hero *h, uint8_t seat, uint16_t inp) {
    if (!h->active || h->hp <= 0) return;

    if (h->cd_prim)     h->cd_prim--;
    if (h->cd_skill)    h->cd_skill--;
    if (h->cd_tonic)    h->cd_tonic--;
    if (h->invuln)      h->invuln--;
    if (h->buff_timer)  h->buff_timer--;
    if (h->slow_timer)  h->slow_timer--;
    if (h->acid_melt_t) h->acid_melt_t--;
    if (h->burn_timer) {
        h->burn_timer--;
        if ((h->burn_timer & 31u) == 0u) damage_hero(h, 4u, 8u);
    }

    if ((g_game.tick & 15u) == 0u && h->fuel < h->max_fuel) h->fuel++;
    if (g_game.zone == ZONE_TOWN && (g_game.tick & 7u) == 0u && h->hp < h->max_hp) h->hp++;

    uint8_t net_cls = (uint8_t)((inp >> 14) & 3u);
    if (g_game.tick <= 2u && net_cls <= CLS_VANGUARD && net_cls != h->cls) {
        hero_init(h, net_cls, h->lvl);
    }
    h->sel_skill = (uint8_t)((inp >> 6) & 3u);
    uint8_t aim_oct = (uint8_t)((inp >> 11) & 7u);

    int8_t mx = 0, my = 0;
    if (inp & (1u << 0)) my -= 1;
    if (inp & (1u << 1)) my += 1;
    if (inp & (1u << 2)) mx -= 1;
    if (inp & (1u << 3)) mx += 1;

    uint8_t spd = 2u;
    if (h->buff_timer) spd = 3u;
    if (h->slow_timer) spd = 1u;

    if (mx || my) {
        h->dir_x = mx; h->dir_y = my;
        if (mx < 0) h->facing_left = 1u;
        else if (mx > 0) h->facing_left = 0u;
        h->anim++;
        int16_t nx = h->x + (int16_t)mx * spd;
        int16_t ny = h->y + (int16_t)my * spd;
        if (can_walk_at(nx, h->y)) h->x = nx;
        if (can_walk_at(h->x, ny)) h->y = ny;
        world_reveal_fog(h->x, h->y);
        uint8_t cur_lt = map_get((uint8_t)(h->x >> 3), (uint8_t)(h->y >> 3));
        if (cur_lt == LT_STAIRS_DOWN && g_game.zone < ZONE_STRONGHOLD && g_game.zone != ZONE_PVP_ARENA) {
            if (g_game.zone == ZONE_TOWN || !g_game.boss_alive) {
                cp_sfx_ui_click();
                world_load_zone((uint8_t)(g_game.zone + 1u), 1u);
                return;
            }
        }
    }

    if (inp & (1u << 4)) hero_primary_attack(h, seat, aim_oct);
    if (inp & (1u << 5)) hero_cast_skill(h, seat, aim_oct);
    if (inp & (1u << 8)) hero_interact(h, seat);
    if ((inp & (1u << 9)) && !h->cd_tonic && h->salves > 0u && h->hp < h->max_hp) {
        h->salves--; h->cd_tonic = 20u;
        h->hp += (int16_t)(30 + h->vit * 3);
        if (h->hp > h->max_hp) h->hp = h->max_hp;
        cp_sfx_tonic();
        game_spawn_fx(5u, h->x, h->y, 0, 0, COL_SCARLET, 10u);
    }
    if ((inp & (1u << 10)) && !h->cd_tonic && h->flasks > 0u && h->fuel < h->max_fuel) {
        h->flasks--; h->cd_tonic = 20u;
        h->fuel += (int16_t)(30 + h->eng * 3);
        if (h->fuel > h->max_fuel) h->fuel = h->max_fuel;
        cp_sfx_tonic();
        game_spawn_fx(5u, h->x, h->y, 0, 0, COL_VOLTAIC, 10u);
    }
}

static void tick_projectiles(void) {
    for (uint8_t i = 0; i < MAX_PROJS; i++) {
        Projectile *p = &g_game.projs[i];
        if (p->type == PRJ_NONE) continue;
        if (p->ttl == 0u) { p->type = PRJ_NONE; continue; }
        p->ttl--;

        if (p->type == PRJ_TURRET) {
            if ((p->ttl % (p->param ? p->param : 18u)) != 0u) continue;
            int16_t best_d = 94, tx = 0, ty = 0;
            uint8_t found = 0u;
            if (g_game.mode == MODE_PVP_MP) {
                for (uint8_t s = 0; s < g_game.num_players; s++) {
                    if (s == p->owner) continue;
                    Hero *foe = &g_game.hero[s];
                    if (!foe->active || foe->hp <= 0) continue;
                    int16_t d = iabs16(foe->x - p->x) + iabs16(foe->y - p->y);
                    if (d < best_d) { best_d = d; tx = foe->x; ty = foe->y; found = 1u; }
                }
            }
            for (uint8_t j = 0; j < MAX_ENEMIES; j++) {
                if (!g_game.enemies[j].type) continue;
                int16_t d = iabs16(g_game.enemies[j].x - p->x) + iabs16(g_game.enemies[j].y - p->y);
                if (d < best_d) { best_d = d; tx = g_game.enemies[j].x; ty = g_game.enemies[j].y; found = 1u; }
            }
            if (found) {
                uint8_t o = vec_to_oct(tx - p->x, ty - p->y);
                spawn_proj(PRJ_BOLT, p->owner, p->x, p->y, (int8_t)(k_dx8[o] * 2), (int8_t)(k_dy8[o] * 2),
                           p->dmg, 22u, 0u);
                cp_sfx_bolt();
            }
            continue;
        }

        if (p->type == PRJ_ACID_POOL) {
            if ((p->ttl & 15u) == 0u) {
                int16_t rad = (int16_t)(p->param ? p->param : 18);
                for (uint8_t j = 0; j < MAX_ENEMIES; j++) {
                    Enemy *e = &g_game.enemies[j];
                    if (!e->type) continue;
                    if (iabs16(e->x - p->x) < rad && iabs16(e->y - p->y) < rad) {
                        e->armor_melt = 110u;
                        damage_enemy(e, (uint8_t)(p->dmg >> 1), p->owner, COL_VITRIOL);
                    }
                }
                if (g_game.mode == MODE_PVP_MP && p->owner < MAX_PLAYERS) {
                    for (uint8_t s = 0; s < g_game.num_players; s++) {
                        if (s == p->owner) continue;
                        Hero *foe = &g_game.hero[s];
                        if (foe->active && foe->hp > 0 && iabs16(foe->x - p->x) < rad && iabs16(foe->y - p->y) < rad) {
                            foe->acid_melt_t = 90u;
                            damage_hero(foe, (uint8_t)(p->dmg >> 1), p->owner);
                        }
                    }
                }
            }
            continue;
        }

        p->x += p->vx;
        p->y += p->vy;

        uint8_t tx = (uint8_t)(p->x >> 3), ty = (uint8_t)(p->y >> 3);
        uint8_t lt = map_get(tx, ty);
        uint8_t hit_wall = 0u;
        if (lt == LT_CRATE || lt == LT_BARREL) {
            world_break_tile(tx, ty, p->owner);
            hit_wall = 1u;
        } else if (map_tile_solid(lt) && p->type != PRJ_SLASH_ARC) {
            hit_wall = 1u;
        }

        uint8_t detonate = (hit_wall || p->ttl == 0u) ? 1u : 0u;

        if (p->owner < MAX_PLAYERS) {
            for (uint8_t j = 0; j < MAX_ENEMIES; j++) {
                Enemy *e = &g_game.enemies[j];
                if (!e->type) continue;
                int16_t rad = (e->type == EN_GIANT) ? 14 : 10;
                if (iabs16(e->x - p->x) < rad && iabs16(e->y - p->y) < rad) {
                    if (p->type == PRJ_FIREBOMB || p->type == PRJ_ACID_VIAL) {
                        detonate = 1u;
                    } else {
                        uint8_t col = (p->type == PRJ_CRYO_SHARD) ? COL_VOLTAIC : COL_IVORY;
                        damage_enemy(e, p->dmg, p->owner, col);
                        if (p->type == PRJ_CRYO_SHARD) e->slow_t = p->param ? p->param : 90u;
                        if (p->type == PRJ_STEAM_LANCE) {
                            int16_t kb = (int16_t)(p->param ? p->param : 2);
                            int16_t kx = e->x + p->vx * kb, ky = e->y + p->vy * kb;
                            if (can_walk_at(kx, ky)) { e->x = kx; e->y = ky; }
                        }
                        if (p->type != PRJ_AXE && p->type != PRJ_STEAM_LANCE && p->type != PRJ_SLASH_ARC) {
                            p->type = PRJ_NONE; break;
                        }
                    }
                }
            }
            if (g_game.mode == MODE_PVP_MP && p->type != PRJ_NONE) {
                for (uint8_t s = 0; s < g_game.num_players; s++) {
                    if (s == p->owner) continue;
                    Hero *foe = &g_game.hero[s];
                    if (!foe->active || foe->hp <= 0) continue;
                    if (iabs16(foe->x - p->x) < 10 && iabs16(foe->y - p->y) < 10) {
                        if (p->type == PRJ_FIREBOMB || p->type == PRJ_ACID_VIAL) detonate = 1u;
                        else {
                            damage_hero(foe, p->dmg, p->owner);
                            if (p->type == PRJ_CRYO_SHARD) foe->slow_timer = 75u;
                            if (p->type != PRJ_AXE && p->type != PRJ_STEAM_LANCE) { p->type = PRJ_NONE; break; }
                        }
                    }
                }
            }
        } else {
            for (uint8_t s = 0; s < g_game.num_players; s++) {
                Hero *h = &g_game.hero[s];
                if (!h->active || h->hp <= 0) continue;
                if (iabs16(h->x - p->x) < 9 && iabs16(h->y - p->y) < 9) {
                    damage_hero(h, p->dmg, 8u);
                    if (p->type == PRJ_EN_BOMB) detonate = 1u;
                    else { p->type = PRJ_NONE; break; }
                }
            }
        }

        if (detonate && p->type != PRJ_NONE) {
            if (p->type == PRJ_FIREBOMB || p->type == PRJ_EN_BOMB) {
                int16_t rad = (int16_t)(p->param ? p->param : 18);
                game_spawn_fx(1u, p->x, p->y, 0, 0, COL_EMBER, 12u);
                if (p->owner < MAX_PLAYERS) {
                    for (uint8_t j = 0; j < MAX_ENEMIES; j++) {
                        Enemy *e = &g_game.enemies[j];
                        if (!e->type) continue;
                        if (iabs16(e->x - p->x) < rad && iabs16(e->y - p->y) < rad) {
                            uint8_t d = p->dmg;
                            /* CHEMICAL DETONATION SYNERGY: Firebomb + Acid-Melted foe! */
                            if (e->armor_melt) {
                                d = (uint8_t)(d + (d >> 1));
                                e->armor_melt = 0u;
                                game_spawn_fx(5u, e->x, e->y, 0, 0, COL_GOLD, 10u);
                                if (p->owner == g_game.local_seat) game_toast("CHEMICAL DETONATION!");
                            }
                            e->burn_t = 95u;
                            damage_enemy(e, d, p->owner, COL_EMBER);
                        }
                    }
                    if (g_game.mode == MODE_PVP_MP) {
                        for (uint8_t s = 0; s < g_game.num_players; s++) {
                            if (s == p->owner) continue;
                            Hero *foe = &g_game.hero[s];
                            if (foe->active && foe->hp > 0 && iabs16(foe->x - p->x) < rad && iabs16(foe->y - p->y) < rad) {
                                uint8_t d = foe->acid_melt_t ? (uint8_t)(p->dmg + (p->dmg >> 1)) : p->dmg;
                                foe->burn_timer = 70u;
                                damage_hero(foe, d, p->owner);
                            }
                        }
                    }
                } else {
                    for (uint8_t s = 0; s < g_game.num_players; s++) {
                        Hero *h = &g_game.hero[s];
                        if (h->active && iabs16(h->x - p->x) < 16 && iabs16(h->y - p->y) < 16) {
                            damage_hero(h, p->dmg, 8u);
                        }
                    }
                }
                p->type = PRJ_NONE;
            } else if (p->type == PRJ_ACID_VIAL) {
                p->type = PRJ_ACID_POOL;
                p->vx = 0; p->vy = 0;
                p->ttl = (uint8_t)(100u + (p->param & 0x3Fu) * 3u);
                cp_sfx_acid();
            } else if (hit_wall) {
                p->type = PRJ_NONE;
            }
        }
    }
}

static void tick_enemies(void) {
    for (uint8_t i = 0; i < MAX_ENEMIES; i++) {
        Enemy *e = &g_game.enemies[i];
        if (!e->type) continue;
        e->flags &= (uint8_t)~2u;
        if (e->slow_t)     e->slow_t--;
        if (e->armor_melt) e->armor_melt--;
        if (e->burn_t) {
            e->burn_t--;
            if ((e->burn_t & 31u) == 0u) {
                damage_enemy(e, 4u, 0u, COL_EMBER);
                if (!e->type) continue;
            }
        }
        if (e->stun_t) { e->stun_t--; continue; }

        Hero *tgt = NULL;
        int16_t best_d = 999;
        for (uint8_t s = 0; s < g_game.num_players; s++) {
            Hero *h = &g_game.hero[s];
            if (!h->active || h->hp <= 0) continue;
            int16_t d = iabs16(h->x - e->x) + iabs16(h->y - e->y);
            if (d < best_d) { best_d = d; tgt = h; }
        }
        if (!tgt || best_d > 115) continue;

        int16_t dx = tgt->x - e->x, dy = tgt->y - e->y;
        if (dx < 0) e->flags |= 1u; else if (dx > 0) e->flags &= (uint8_t)~1u;

        uint8_t move_mask = e->slow_t ? 3u : ((e->type == EN_BARBARIAN) ? 0u : 1u);
        if ((g_game.tick & move_mask) == 0u) {
            int8_t sx = (dx > 4) ? 1 : ((dx < -4) ? -1 : 0);
            int8_t sy = (dy > 4) ? 1 : ((dy < -4) ? -1 : 0);
            if ((e->type == EN_CROSSBOW || e->type == EN_PYROTECH) && best_d < 34) {
                sx = (int8_t)-sx; sy = (int8_t)-sy;
            }
            if (sx && can_walk_at(e->x + sx, e->y)) e->x += sx;
            if (sy && can_walk_at(e->x, e->y + sy)) e->y += sy;
            e->anim++;
        }

        if (e->state_t) { e->state_t--; continue; }

        uint8_t dmg = (uint8_t)(6u + g_game.zone * 3u + (e->is_boss ? 6u : 0u));
        if (e->type == EN_CROSSBOW) {
            uint8_t o = vec_to_oct(dx, dy);
            spawn_proj(PRJ_BOLT, 8u, e->x, e->y, k_dx8[o], k_dy8[o], dmg, 34u, 0u);
            e->state_t = 55u;
        } else if (e->type == EN_PYROTECH) {
            uint8_t o = vec_to_oct(dx, dy);
            spawn_proj(PRJ_EN_BOMB, 8u, e->x, e->y, k_dx8[o], k_dy8[o], (uint8_t)(dmg + 3u), 30u, 16u);
            cp_sfx_firebomb();
            e->state_t = 65u;
        } else if (e->type == EN_GIANT) {
            if (best_d < 28) {
                cp_sfx_giant_slam();
                g_game.cam_shake = 7u;
                game_spawn_fx(4u, e->x, e->y, 0, 0, COL_BRONZE, 14u);
                for (uint8_t s = 0; s < g_game.num_players; s++) {
                    Hero *h = &g_game.hero[s];
                    if (h->active && iabs16(h->x - e->x) < 28 && iabs16(h->y - e->y) < 28) {
                        damage_hero(h, (uint8_t)(dmg + 8u), 8u);
                    }
                }
                e->state_t = 52u;
            } else {
                uint8_t o = vec_to_oct(dx, dy);
                spawn_proj(PRJ_BOULDER, 8u, e->x, e->y, k_dx8[o], k_dy8[o], (uint8_t)(dmg + 5u), 32u, 0u);
                cp_sfx_giant_slam();
                e->state_t = 60u;
            }
        } else if (best_d < 16) {
            damage_hero(tgt, dmg, 8u);
            e->state_t = (e->type == EN_BARBARIAN) ? 24u : 34u;
        }
    }
}

/* ==================== Top-Level Screen Ticks ==================== */
void game_tick_title(const SnesPadState *pad) {
    g_game.tick++;
    update_mouse_pos(pad);

    if ((pad->pressed & BTN_LEFT)  || pad->key == 'A' || pad->key == KEY_LEFT)  { g_game.cls_sel = (uint8_t)((g_game.cls_sel + 2u) % 3u); cp_sfx_ui_click(); }
    if ((pad->pressed & BTN_RIGHT) || pad->key == 'D' || pad->key == KEY_RIGHT) { g_game.cls_sel = (uint8_t)((g_game.cls_sel + 1u) % 3u); cp_sfx_ui_click(); }
    if ((pad->pressed & BTN_UP)    || pad->key == 'W' || pad->key == KEY_UP)    { g_game.menu_cur = (uint8_t)((g_game.menu_cur + 2u) % 3u); cp_sfx_ui_click(); }
    if ((pad->pressed & BTN_DOWN)  || pad->key == 'S' || pad->key == KEY_DOWN)  { g_game.menu_cur = (uint8_t)((g_game.menu_cur + 1u) % 3u); cp_sfx_ui_click(); }

    uint8_t launch = ((pad->pressed & (BTN_START | BTN_A | BTN_B | BTN_Y)) ||
                      pad->key == KEY_ENTER || pad->key == ' ') ? 1u : 0u;

    /* Full Mouse-Click interaction on Title Screen! */
    if (g_game.mouse_active && (pad->mouse_btn_pressed & MOUSE_BTN_LEFT)) {
        uint8_t mx = g_game.mouse_x, my = g_game.mouse_y;
        if (my >= 23u && my <= 49u) {
            if (mx < 60u) g_game.cls_sel = (uint8_t)((g_game.cls_sel + 2u) % 3u);
            else          g_game.cls_sel = (uint8_t)((g_game.cls_sel + 1u) % 3u);
            cp_sfx_ui_click();
        } else if (my >= 52u && my < 82u) {
            g_game.menu_cur = (uint8_t)((my - 52u) / 10u);
            if (g_game.menu_cur > 2u) g_game.menu_cur = 2u;
            launch = 1u;
        }
    }

    if (launch) {
        cp_sfx_levelup();
        if (g_game.menu_cur == 0u) {
            game_start_run(MODE_SOLO, 0u, 1u, g_game.cls_sel, 0x13572468UL ^ g_game.tick);
        } else {
            uint8_t want = (g_game.menu_cur == 1u) ? MODE_COOP_MP : MODE_PVP_MP;
            g_game.mode = want;
            g_game.screen = SCR_LOBBY;
            if (!alch_net_matchmake(want, MAX_PLAYERS)) {
                game_toast("OFFLINE: LOCAL LAUNCH");
                game_start_run(MODE_SOLO, 0u, 1u, g_game.cls_sel, 0x2468ACE0UL ^ g_game.tick);
            }
        }
    }
}

void game_tick_lobby(const SnesPadState *pad) {
    g_game.tick++;
    update_mouse_pos(pad);

    if (g_game.overlay == OVL_CHAT) {
        uint8_t mc = (g_game.mouse_active && (pad->mouse_btn_pressed & MOUSE_BTN_LEFT)) ? 1u : 0u;
        handle_chat_overlay_input(pad, mc, g_game.mouse_x, g_game.mouse_y);
    } else {
        if (pad->key == 'T' || (pad->pressed & BTN_Y)) {
            g_game.overlay = OVL_CHAT; g_game.ovl_cur = 5u; /* default to READY UP! */
            g_game.chat_len = 0u; g_game.chat_in[0] = '\0';
            cp_sfx_ui_click();
        } else if (pad->key == 'N' || (pad->pressed & BTN_X)) {
            alch_net_cycle_voice_mode();
        } else if (g_net.state == NET_HOSTING && g_net.seat == 0u && g_net.room_players >= 2u &&
                   ((pad->pressed & (BTN_START | BTN_A)) || pad->key == KEY_ENTER || pad->key == ' ' ||
                    (g_game.mouse_active && (pad->mouse_btn_pressed & MOUSE_BTN_LEFT)))) {
            (void)alch_net_host_start();
            cp_sfx_ui_click();
        } else if ((pad->pressed & BTN_B) || pad->key == KEY_ESC) {
            alch_net_leave();
            g_game.screen = SCR_TITLE;
            cp_sfx_ui_click();
            return;
        }
    }

    if (alch_net_poll_lobby()) {
        g_game.overlay = OVL_NONE;
        cp_sfx_levelup();
        game_start_run(g_net.mode, g_net.seat, g_net.num_players, g_game.cls_sel, g_net.seed);
    }
}

void game_tick_play(const SnesPadState *pad, const uint16_t ins[MAX_PLAYERS]) {
    g_game.tick++;
    if (g_game.toast_t) g_game.toast_t--;
    if (g_game.cam_shake) g_game.cam_shake--;
    if (g_game.pvp_banner_t) g_game.pvp_banner_t--;

    if (g_game.screen == SCR_VICTORY || g_game.screen == SCR_GAMEOVER) {
        if ((pad->pressed & (BTN_START | BTN_A)) || pad->key == KEY_ENTER || pad->key == ' ') {
            alch_net_leave();
            g_game.screen = SCR_TITLE;
            cp_music_select(0u, 1u);
            cp_sfx_ui_click();
        }
        return;
    }

    handle_local_overlays(pad);

    uint8_t sim_paused = (g_game.mode == MODE_SOLO &&
                          (g_game.overlay == OVL_PAUSE || g_game.overlay == OVL_NPC_TOWN)) ? 1u : 0u;

    if (!sim_paused) {
        for (uint8_t s = 0; s < g_game.num_players; s++) {
            tick_hero(&g_game.hero[s], s, ins[s]);
        }
        tick_projectiles();
        tick_enemies();
        for (uint8_t i = 0; i < MAX_FX; i++) {
            if (g_game.fx[i].ttl) g_game.fx[i].ttl--;
        }
    }

    Hero *lh = &g_game.hero[g_game.local_seat];
    int16_t cx = lh->x - (int16_t)(FB_W >> 1);
    int16_t cy = lh->y - (int16_t)(VIEW_H >> 1);
    if (cx < 0) cx = 0;
    if (cx > (int16_t)(MAP_W * 8 - FB_W)) cx = (int16_t)(MAP_W * 8 - FB_W);
    if (cy < 0) cy = 0;
    if (cy > (int16_t)(MAP_H * 8 - VIEW_H)) cy = (int16_t)(MAP_H * 8 - VIEW_H);
    if (g_game.cam_shake) {
        cx += (int16_t)((g_game.tick & 1u) ? 2 : -2);
        cy += (int16_t)((g_game.tick & 2u) ? 1 : -1);
    }
    g_game.cam_x = cx;
    g_game.cam_y = cy;
}
