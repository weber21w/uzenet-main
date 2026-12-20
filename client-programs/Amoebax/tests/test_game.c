#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "amoebax_game.h"
#include "amoebax_ai.h"

static void blank_board(AX_Board *b)
{
	memset(b,0,sizeof(*b));
	b->rng=1u;
	b->phase=AX_PHASE_GARBAGE;
}

static void test_pair_stream(void)
{
	static const u8 expected[8][2] = {
		{5u,5u},{1u,4u},{4u,1u},{1u,2u},
		{5u,5u},{3u,2u},{1u,5u},{2u,2u}
	};
	u16 i;
	for(i=0;i<200u;++i){
		u8 a,b,c,d;
		AX_BoardPairColors(0x12345678UL,i,&a,&b);
		AX_BoardPairColors(0x12345678UL,i,&c,&d);
		assert(a==c && b==d);
		assert(a>=AX_RED && a<=AX_PURPLE);
		assert(b>=AX_RED && b<=AX_PURPLE);
		if(i<8u) { assert(a==expected[i][0]); assert(b==expected[i][1]); }
	}
}


static u32 ref_mix32(u32 x)
{
	x ^= x >> 16;
	x *= 0x7feb352dUL;
	x ^= x >> 15;
	x *= 0x846ca68bUL;
	x ^= x >> 16;
	return x;
}

static void test_pair_stream_arbitrary_indices(void)
{
	static const u16 indices[] = {0u,1u,2u,65534u,65535u,0u,65535u,17u,18u,4u,40000u,39999u};
	static const u32 seeds[] = {0u,1u,0x12345678UL,0xffffffffUL};
	u8 si, i;
	for (si = 0u; si < (u8)(sizeof(seeds)/sizeof(seeds[0])); ++si) {
		for (i = 0u; i < (u8)(sizeof(indices)/sizeof(indices[0])); ++i) {
			u32 x;
			u8 a, b, ea, eb;
			u16 index = indices[i];
			x = ref_mix32(seeds[si] ^ ((u32)index * 0x9e3779b9UL));
			ea = (u8)(AX_RED + (u8)(x % AX_COLOR_COUNT));
			x = ref_mix32(x + 0x6d2b79f5UL);
			eb = (u8)(AX_RED + (u8)(x % AX_COLOR_COUNT));
			AX_BoardPairColors(seeds[si], index, &a, &b);
			assert(a == ea && b == eb);
		}
	}
}

static void test_basic_clear_and_ghost(void)
{
	AX_Board b; u8 x;
	blank_board(&b);
	for(x=0;x<4u;++x) AX_BoardSetCell(&b,x,14u,AX_RED);
	AX_BoardSetCell(&b,0u,13u,AX_GHOST);
	AX_BoardResolveNow(&b);
	for(x=0;x<4u;++x) assert(AX_BoardGetCell(&b,x,14u)==AX_EMPTY);
	assert(AX_BoardGetCell(&b,0u,13u)==AX_EMPTY);
	assert(b.score==40u);
	assert(b.outgoing_garbage==1u);
}


static void test_hard_garbage_degrades_then_clears(void)
{
	AX_Board b; u8 x;
	blank_board(&b);
	for(x=0u;x<4u;++x) AX_BoardSetCell(&b,x,14u,AX_RED);
	AX_BoardSetCell(&b,0u,13u,AX_HARD);
	AX_BoardResolveNow(&b);
	/* First adjacent clear damages white hard garbage into normal gray. */
	assert(AX_BoardGetCell(&b,0u,14u)==AX_GHOST);

	/* A later, separate clear can remove the degraded normal garbage. */
	for(x=1u;x<5u;++x) AX_BoardSetCell(&b,x,14u,AX_BLUE);
	AX_BoardResolveNow(&b);
	assert(AX_BoardGetCell(&b,0u,14u)==AX_EMPTY);
}

static void test_chain_score(void)
{
	AX_Board b;
	blank_board(&b);
	AX_BoardSetCell(&b,0u,14u,AX_RED);
	AX_BoardSetCell(&b,1u,14u,AX_RED);
	AX_BoardSetCell(&b,2u,14u,AX_RED);
	AX_BoardSetCell(&b,3u,13u,AX_RED);
	AX_BoardSetCell(&b,3u,14u,AX_GREEN);
	AX_BoardSetCell(&b,4u,14u,AX_GREEN);
	AX_BoardSetCell(&b,4u,13u,AX_GREEN);
	AX_BoardSetCell(&b,5u,14u,AX_GREEN);
	AX_BoardResolveNow(&b);
	assert(b.score==120u); /* 40 + chain-step-2 80 */
	assert(b.chain_step==2u);
}

static void test_garbage_cancel(void)
{
	AX_Board b; u8 x;
	blank_board(&b); b.pending_garbage=1u;
	for(x=0;x<4u;++x) AX_BoardSetCell(&b,x,14u,AX_BLUE);
	AX_BoardResolveNow(&b);
	assert(b.pending_garbage==0u);
	assert(b.outgoing_garbage==0u);
}


static void test_large_garbage_contains_hard_cell(void)
{
	AX_Match m;
	u8 i, hard=0u, ghost=0u;
	unsigned guard=0u;
	AX_MatchInit(&m,0x31415926UL,AX_MODE_VERSUS,3u);
	memset(m.board[0].cells,0,sizeof(m.board[0].cells));
	m.board[0].pair.active=0u;
	m.board[0].phase=AX_PHASE_GARBAGE;
	m.board[0].pending_garbage=12u;
	while(m.board[0].pending_garbage!=0u || m.board[0].phase!=AX_PHASE_FALLING) {
		AX_MatchStep(&m,0u,0u);
		assert(++guard < 500u);
	}
	for(i=0u;i<AX_CELL_COUNT;++i) {
		if(m.board[0].cells[i]==AX_HARD) hard++;
		else if(m.board[0].cells[i]==AX_GHOST) ghost++;
	}
	assert(hard==1u);
	assert(ghost==11u);
}

static void test_garbage_enters_as_visible_gravity_wave(void)
{
	AX_Match m;
	u8 x;
	unsigned guard=0u;
	AX_MatchInit(&m,0x11223344UL,AX_MODE_VERSUS,3u);
	memset(m.board[0].cells,0,sizeof(m.board[0].cells));
	m.board[0].pair.active=0u;
	m.board[0].phase=AX_PHASE_GARBAGE;
	m.board[0].pending_garbage=6u;

	/* One resolver tick stages a shuffled six-piece row in the hidden area and
	 * immediately advances it one gravity row; it must not teleport to bottom. */
	AX_MatchStep(&m,0u,0u);
	assert(m.board[0].pending_garbage==0u);
	assert(m.board[0].phase==AX_PHASE_GRAVITY);
	/* Staging in hidden row 0 is silent; the PCM must wait for impact. */
	assert((m.board[0].sound_events & AX_SOUND_GARBAGE_DROP) == 0u);
	for(x=0u;x<AX_BOARD_W;++x) {
		assert(AX_BoardGetCell(&m.board[0],x,1u)==AX_GHOST);
		assert(AX_BoardGetCell(&m.board[0],x,AX_BOARD_H-1u)==AX_EMPTY);
	}

	{
		u8 heard_landing = 0u;
		while(m.board[0].phase!=AX_PHASE_FALLING) {
			AX_MatchStep(&m,0u,0u);
			if (!heard_landing && (m.board[0].sound_events & AX_SOUND_GARBAGE_DROP)) {
				heard_landing = 1u;
				assert(m.board[0].phase == AX_PHASE_GRAVITY);
				assert((m.board[0].gravity_landing & AX_GRAVITY_FLAG_LANDING) != 0u);
			}
			assert(++guard < 300u);
		}
		assert(heard_landing);
	}
	for(x=0u;x<AX_BOARD_W;++x)
		assert(AX_BoardGetCell(&m.board[0],x,AX_BOARD_H-1u)==AX_GHOST);
}


static void test_attack_fx_routes(void)
{
	AX_Board b;
	u8 x;

	/* No incoming garbage: attack flies directly to the opponent counter. */
	blank_board(&b);
	for (x = 0u; x < 4u; ++x) AX_BoardSetCell(&b, x, 14u, AX_RED);
	AX_BoardResolveNow(&b);
	assert((b.attack_fx_event & AX_ATTACK_FX_ROUTE_MASK) == AX_ATTACK_FX_DIRECT);

	/* Fully absorbed by queued garbage: score -> own counter only. */
	blank_board(&b);
	b.pending_garbage = 3u;
	for (x = 0u; x < 4u; ++x) AX_BoardSetCell(&b, x, 14u, AX_BLUE);
	AX_BoardResolveNow(&b);
	assert((b.attack_fx_event & AX_ATTACK_FX_ROUTE_MASK) == AX_ATTACK_FX_COUNTER);
	assert(b.pending_garbage == 2u);
	assert(b.outgoing_garbage == 0u);

	/* Six cleared colors score 80 = two garbage. With one queued, one is
	 * countered and the remainder continues from our counter to the enemy. */
	blank_board(&b);
	b.pending_garbage = 1u;
	for (x = 0u; x < AX_BOARD_W; ++x) AX_BoardSetCell(&b, x, 14u, AX_GREEN);
	AX_BoardResolveNow(&b);
	assert((b.attack_fx_event & AX_ATTACK_FX_ROUTE_MASK) == AX_ATTACK_FX_COUNTER_SEND);
	assert(b.pending_garbage == 0u);
	assert(b.outgoing_garbage == 1u);
}

static void test_single_cpu_progress(void)
{
	AX_Match m;
	unsigned i;
	u8 saw_rotation = 0u, saw_left = 0u, saw_right = 0u;
	u8 target_columns = 0u, target_rotations = 0u;
	u16 last_pair_index;
	AX_MatchInit(&m,0x24681357UL,AX_MODE_SINGLE,5u);
	assert(m.board[0].pair.main_color==m.board[1].pair.main_color);
	assert(m.board[0].pair.satellite_color==m.board[1].pair.satellite_color);
	last_pair_index = m.board[1].pair_index;
	target_columns |= (u8)(1u << m.board[1].ai_target_x);
	target_rotations |= (u8)(1u << m.board[1].ai_target_rotation);
	for(i=0;i<1800u && !m.finished;++i) {
		AX_MatchStep(&m,0u,0u);
		if (m.board[1].pair.rotation != 0u) saw_rotation = 1u;
		if (m.board[1].pair.x < 3) saw_left = 1u;
		if (m.board[1].pair.x > 3) saw_right = 1u;
		if (m.board[1].pair_index != last_pair_index) {
			last_pair_index = m.board[1].pair_index;
			/* AX_AIStep plans on the first falling frame of a new pair. */
			AX_MatchStep(&m,0u,0u);
			target_columns |= (u8)(1u << m.board[1].ai_target_x);
			target_rotations |= (u8)(1u << m.board[1].ai_target_rotation);
		}
	}
	assert(m.board[1].pair_index>=2u || m.board[1].phase!=AX_PHASE_FALLING);
	assert(m.board[1].ai_target_x<AX_BOARD_W);
	assert(m.board[1].ai_target_rotation<4u);
	/* Regression guard for the hardware symptom where the CPU appeared to stack
	 * vertically in the left column: across this deterministic run the CPU must
	 * demonstrably rotate and steer to both sides of its spawn column. */
	assert(saw_rotation);
	assert(saw_left);
	assert(saw_right);
	/* More than one target column and orientation must be used; this catches the
	 * observed all-left/no-rotation CPU failure directly. */
	assert((target_columns & (u8)(target_columns - 1u)) != 0u);
	assert((target_rotations & (u8)(target_rotations - 1u)) != 0u);
}



static void test_ai_plan_regression(void)
{
	AX_Board b;
	memset(&b, 0, sizeof(b));
	b.phase = AX_PHASE_FALLING;
	b.pair.active = 1u;
	b.pair.x = 3;
	b.pair.y = 1;
	b.pair.main_color = AX_RED;
	b.pair.satellite_color = AX_GREEN;
	/* A greedy CPU completes these three reds immediately and sends the exact
	 * one-piece nuisance attack that made the hardware opponent so repetitive.
	 * On a safe board, the chain-oriented planner must preserve the trigger and
	 * place the red somewhere else. */
	AX_BoardSetCell(&b,0u,14u,AX_RED);
	AX_BoardSetCell(&b,1u,14u,AX_RED);
	AX_BoardSetCell(&b,2u,14u,AX_RED);
	AX_AIPlan(&b,5u);
	assert(b.ai_target_x != 3u);
	assert(b.ai_target_x < AX_BOARD_W);
	assert(b.ai_target_rotation < 4u);
}

static void test_ai_builds_before_attacking(void)
{
	AX_Match m;
	unsigned i;
	u16 first_pair;
	u16 pairs;
	u8 attack_sequences = 0u;
	u8 multi_chains = 0u;

	AX_MatchInit(&m,0x01234567UL,AX_MODE_SINGLE,5u);
	first_pair = m.board[1].pair_index;
	for(i=0u;i<5000u && !m.board[1].lost;++i) {
		AX_MatchStep(&m,BTN_DOWN,0u);
		if(m.board[1].sound_events & AX_SOUND_CLEAR) {
			if(m.board[1].sound_chain_depth==1u) attack_sequences++;
			else if(m.board[1].sound_chain_depth==2u) multi_chains++;
			m.board[1].sound_events &= (u8)~AX_SOUND_CLEAR;
		}
		/* Keep the human side out of this AI-only endurance test. */
		m.board[0].pending_garbage=0u;
		memset(m.board[0].cells,0,sizeof(m.board[0].cells));
		m.board[0].lost=0u;
		m.finished=0u;
	}
	pairs=(u16)(m.board[1].pair_index-first_pair);
	assert(!m.board[1].lost);
	assert(pairs>=40u);
	assert(multi_chains>=2u);
	/* The old greedy planner attacked about every 2.3 pairs in this style of
	 * simulation. Require substantial build time between attack sequences. */
	assert((u16)attack_sequences*4u <= pairs);
}

static void test_ai_does_not_fill_its_own_well(void)
{
	u8 seed_index;
	for (seed_index = 0u; seed_index < 8u; ++seed_index) {
		AX_Match m;
		unsigned i;
		u16 first_pair;
		u32 seed = 0x13579bdfUL + (u32)seed_index * 0x1020304UL;
		AX_MatchInit(&m, seed, AX_MODE_SINGLE, 5u);
		first_pair = m.board[1].pair_index;
		for (i = 0u; i < 8000u && !m.board[1].lost; ++i) {
			AX_MatchStep(&m, 0u, 0u);
			/* No human attacks: this is specifically a self-preservation test. */
			m.board[0].pending_garbage = 0u;
			memset(m.board[0].cells, 0, sizeof(m.board[0].cells));
			m.board[0].lost = 0u;
			m.finished = 0u;
		}
		assert(!m.board[1].lost);
		assert((u16)(m.board[1].pair_index - first_pair) >= 55u);
	}
}

static void test_halfstep_side_collision_uses_full_visual_footprint(void)
{
	AX_Board b;
	memset(&b,0,sizeof(b));
	b.phase=AX_PHASE_FALLING;
	b.pair.active=1u;
	b.pair.x=2;
	b.pair.y=6;
	b.pair.rotation=0u; /* satellite above main: rows 5+6, half-step overlaps 5+6+7 */
	b.pair.main_color=AX_RED;
	b.pair.satellite_color=AX_BLUE;
	b.pair.half_offset=1u;
	b.pair.visual_state=AX_PAIR_VIS_STRETCH;

	/* This block is only in the lower half-row footprint. The old aligned-cell
	 * collision test missed it and incorrectly allowed the pair to move left. */
	AX_BoardSetCell(&b,1u,7u,AX_GHOST);
	AX_BoardMoveLeft(&b);
	assert(b.pair.x==2);

	/* Once that lower-overlap cell is free, the same half-dropped pair may move. */
	AX_BoardSetCell(&b,1u,7u,AX_EMPTY);
	AX_BoardMoveLeft(&b);
	assert(b.pair.x==1);

	/* Check the symmetric right-side case too. */
	b.pair.x=2;
	AX_BoardSetCell(&b,3u,7u,AX_GHOST);
	AX_BoardMoveRight(&b);
	assert(b.pair.x==2);
}

static void test_soft_drop_and_landing_animation(void)
{
	AX_Board b;
	u8 i;
	memset(&b,0,sizeof(b));
	b.phase=AX_PHASE_FALLING;
	b.pair.active=1u;
	b.pair.x=0;
	b.pair.y=3;
	b.pair.rotation=0u;
	b.pair.main_color=AX_RED;
	b.pair.satellite_color=AX_BLUE;
	b.pair.drop_timer=60u;
	b.pair.visual_state=AX_PAIR_VIS_NORMAL;
	b.pair.support_dirty=1u;

	/* DOWN is deliberately no longer one complete grid row per frame. */
	for(i=0u;i<2u;++i) AX_BoardDropTick(&b,1u);
	assert(b.pair.y==3 && b.pair.half_offset==0u);
	AX_BoardDropTick(&b,1u);
	assert(b.pair.y==3 && b.pair.half_offset==1u);
	assert(b.pair.visual_state==AX_PAIR_VIS_STRETCH);
	for(i=0u;i<3u;++i) AX_BoardDropTick(&b,1u);
	assert(b.pair.y==4 && b.pair.half_offset==0u);

	/* A supported pair enters the squish phase before becoming board cells. */
	memset(&b,0,sizeof(b));
	b.phase=AX_PHASE_FALLING;
	b.pair.active=1u;
	b.pair.x=0;
	b.pair.y=(s8)(AX_BOARD_H-1u);
	b.pair.rotation=0u;
	b.pair.main_color=AX_RED;
	b.pair.satellite_color=AX_BLUE;
	b.pair.drop_timer=60u;
	b.pair.visual_state=AX_PAIR_VIS_NORMAL;
	b.pair.support_dirty=1u;
	AX_BoardDropTick(&b,0u);
	assert(b.pair.visual_state==AX_PAIR_VIS_LAND);
	assert(b.pair.active==1u);
	for(i=0u;i<8u;++i) AX_BoardDropTick(&b,0u);
	assert(b.pair.active==0u);
	assert(AX_BoardGetCell(&b,0u,AX_BOARD_H-1u)==AX_RED);
	assert(AX_BoardGetCell(&b,0u,AX_BOARD_H-2u)==AX_BLUE);
}


static void test_seeded_clear_tracks_early_stopped_piece(void)
{
	AX_Board b;
	u8 x, y;
	unsigned guard = 0u;
	blank_board(&b);

	/* Three supported reds wait at row 10. The pivot becomes the fourth red and
	 * is supported immediately, while its horizontal blue satellite has a long
	 * fall in column 4. The resolver must remember the already-stopped red until
	 * the blue finishes falling, then find the red clear from the accumulated
	 * resolve seed mask. */
	for (x = 0u; x < 3u; ++x) {
		AX_BoardSetCell(&b, x, 10u, AX_RED);
		for (y = 11u; y < AX_BOARD_H; ++y) AX_BoardSetCell(&b, x, y, AX_GHOST);
	}
	for (y = 11u; y < AX_BOARD_H; ++y) AX_BoardSetCell(&b, 3u, y, AX_GHOST);
	b.phase = AX_PHASE_FALLING;
	b.pair.active = 1u;
	b.pair.x = 3;
	b.pair.y = 10;
	b.pair.rotation = 1u;
	b.pair.main_color = AX_RED;
	b.pair.satellite_color = AX_BLUE;
	b.pair.visual_state = AX_PAIR_VIS_LAND;
	b.pair.visual_timer = 1u;
	AX_BoardDropTick(&b, 0u); /* lock + begin gravity */
	assert(b.phase == AX_PHASE_GRAVITY);
	while (b.phase == AX_PHASE_GRAVITY && guard++ < 200u) {
		/* Drive the resolver through the public match path by embedding b. */
		AX_Match m;
		memset(&m, 0, sizeof(m));
		m.seed = 1u;
		m.mode = AX_MODE_VERSUS;
		m.winner = AX_WINNER_NONE;
		m.board[0] = b;
		m.board[1].phase = AX_PHASE_FALLING;
		m.board[1].pair.active = 0u;
		AX_MatchStep(&m, 0u, 0u);
		b = m.board[0];
	}
	assert(guard < 200u);
	assert(b.phase == AX_PHASE_CLEAR);
	assert(b.clear_colored_count == 4u);
}

static void test_hard_block_multiple_touch_only_degrades_once(void)
{
	AX_Board b;
	blank_board(&b);
	/* One hard block touches two members of the same clearing group. It must
	 * become gray, never get interpreted as newly-gray and removed by the
	 * second touch in the same clear. */
	AX_BoardSetCell(&b, 1u, 14u, AX_RED);
	AX_BoardSetCell(&b, 2u, 14u, AX_RED);
	AX_BoardSetCell(&b, 2u, 13u, AX_RED);
	AX_BoardSetCell(&b, 1u, 13u, AX_RED);
	AX_BoardSetCell(&b, 1u, 12u, AX_HARD);
	AX_BoardResolveNow(&b);
	assert(AX_BoardGetCell(&b, 1u, 14u) == AX_GHOST);
}


static void test_ab_soft_drop_shortcut(void)
{
	AX_Match m;
	AX_MatchInit(&m, 0x1234u, AX_MODE_VERSUS, 3u);
	/* Freeze the ordinary gravity timer so only the shortcut can advance it. */
	m.board[0].pair.drop_timer = 30u;
	{
		u8 old_half = m.board[0].pair.half_offset;
		AX_MatchStep(&m, (u16)(BTN_A | BTN_B), 0u);
		/* A+B is consumed as DOWN rather than producing either rotation. */
		assert(m.board[0].pair.rotation == 0u);
		assert(m.board[0].pair.drop_timer == 2u);
		(void)old_half;
	}
}

static void test_clear_cadence_is_deliberate(void)
{
	AX_Match m;
	u8 i;
	AX_MatchInit(&m, 0x4321u, AX_MODE_VERSUS, 3u);
	memset(m.board[0].cells, 0, sizeof(m.board[0].cells));
	for (i = 0u; i < 4u; ++i) {
		m.board[0].cells[(AX_BOARD_H - 1u) * AX_BOARD_W + i] = AX_RED;
		AX_ClearSetXY(&m.board[0], i, AX_BOARD_H - 1u);
	}
	m.board[0].clear_colored_count = 4u;
	m.board[0].phase = AX_PHASE_CLEAR;
	m.board[0].phase_timer = 36u;
	for (i = 0u; i < 35u; ++i) {
		AX_MatchStep(&m, 0u, 0u);
		assert(m.board[0].phase == AX_PHASE_CLEAR);
	}
	AX_MatchStep(&m, 0u, 0u);
	assert(m.board[0].phase != AX_PHASE_CLEAR);
}


static void test_clear_apply_defers_first_gravity_step(void)
{
	AX_Match m;
	u8 i;
	AX_MatchInit(&m, 0x5a5au, AX_MODE_VERSUS, 3u);
	memset(m.board[0].cells, 0, sizeof(m.board[0].cells));
	/* Four reds clear on the floor; a blue above them must not fall until the
	 * following resolver frame. This is the deliberate scoring-frame split. */
	for (i = 0u; i < 4u; ++i) {
		m.board[0].cells[(AX_BOARD_H - 1u) * AX_BOARD_W + i] = AX_RED;
		AX_ClearSetXY(&m.board[0], i, AX_BOARD_H - 1u);
	}
	m.board[0].cells[(AX_BOARD_H - 2u) * AX_BOARD_W] = AX_BLUE;
	m.board[0].clear_colored_count = 4u;
	m.board[0].phase = AX_PHASE_CLEAR;
	m.board[0].phase_timer = 1u;

	AX_MatchStep(&m, 0u, 0u);
	assert(m.board[0].phase == AX_PHASE_GRAVITY_START);
	assert(AX_BoardGetCell(&m.board[0], 0u, AX_BOARD_H - 2u) == AX_BLUE);
	assert(AX_BoardGetCell(&m.board[0], 0u, AX_BOARD_H - 1u) == AX_EMPTY);

	AX_MatchStep(&m, 0u, 0u);
	assert(m.board[0].phase == AX_PHASE_GRAVITY);
	assert(AX_BoardGetCell(&m.board[0], 0u, AX_BOARD_H - 1u) == AX_BLUE);
}

static void test_move_and_stick_sound_events(void)
{
	AX_Board b;
	memset(&b, 0, sizeof(b));
	b.phase = AX_PHASE_FALLING;
	b.pair.active = 1u;
	b.pair.x = 3;
	b.pair.y = 5;
	b.pair.rotation = 0u;
	b.pair.main_color = AX_RED;
	b.pair.satellite_color = AX_BLUE;
	b.pair.visual_state = AX_PAIR_VIS_NORMAL;
	b.pair.support_dirty = 1u;

	AX_BoardMoveLeft(&b);
	assert(b.pair.x == 2);
	assert(b.sound_events == 0u);
	AX_BoardRotateCW(&b);
	assert(b.sound_events == 0u);

	/* The stick cue is not the first-impact/landing cue. It belongs exactly at
	 * the end of the crunch animation, when the pair is committed to the board. */
	memset(&b, 0, sizeof(b));
	b.phase = AX_PHASE_FALLING;
	b.pair.active = 1u;
	b.pair.x = 3;
	b.pair.y = (s8)(AX_BOARD_H - 1u);
	b.pair.rotation = 0u;
	b.pair.main_color = AX_RED;
	b.pair.satellite_color = AX_BLUE;
	b.pair.visual_state = AX_PAIR_VIS_LAND;
	b.pair.visual_timer = 2u;
	AX_BoardDropTick(&b, 0u);
	assert((b.sound_events & AX_SOUND_STICK) == 0u);
	assert(b.pair.active != 0u);
	AX_BoardDropTick(&b, 0u);
	assert((b.sound_events & AX_SOUND_STICK) != 0u);
	assert(b.pair.active == 0u);
}

static void test_invalid_land_is_bounded(void)
{
	struct GuardedBoard {
		u8 pre[16];
		AX_Board b;
		u8 post[16];
	} g;
	u8 i;
	memset(&g, 0, sizeof(g));
	memset(g.pre, 0x5au, sizeof(g.pre));
	memset(g.post, 0xa5u, sizeof(g.post));
	g.b.phase = AX_PHASE_FALLING;
	g.b.pair.active = 1u;
	g.b.pair.x = -1;
	g.b.pair.y = (s8)(AX_BOARD_H - 1u);
	g.b.pair.rotation = 0u;
	g.b.pair.main_color = AX_RED;
	g.b.pair.satellite_color = AX_BLUE;
	g.b.pair.visual_state = AX_PAIR_VIS_LAND;
	g.b.pair.visual_timer = 1u;
	AX_BoardDropTick(&g.b, 0u);
	assert(g.b.lost != 0u);
	for(i=0u;i<sizeof(g.pre);++i) assert(g.pre[i] == 0x5au);
	for(i=0u;i<sizeof(g.post);++i) assert(g.post[i] == 0xa5u);
}
int main(void)
{
	test_move_and_stick_sound_events();
	test_ab_soft_drop_shortcut();
	test_clear_cadence_is_deliberate();
	test_clear_apply_defers_first_gravity_step();
	test_pair_stream();
	test_pair_stream_arbitrary_indices();
	test_basic_clear_and_ghost();
	test_hard_garbage_degrades_then_clears();
	test_hard_block_multiple_touch_only_degrades_once();
	test_chain_score();
	test_seeded_clear_tracks_early_stopped_piece();
	test_garbage_cancel();
	test_large_garbage_contains_hard_cell();
	test_garbage_enters_as_visible_gravity_wave();
	test_attack_fx_routes();
	test_single_cpu_progress();
	test_ai_plan_regression();
	test_ai_builds_before_attacking();
	test_ai_does_not_fill_its_own_well();
	test_invalid_land_is_bounded();
	test_halfstep_side_collision_uses_full_visual_footprint();
	test_soft_drop_and_landing_animation();
	puts("amoebax host tests: OK");
	return 0;
}
