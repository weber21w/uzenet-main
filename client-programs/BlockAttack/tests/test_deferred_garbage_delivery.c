#include <assert.h>

/* Include implementation so the queue-delivery helper can be exercised. */
#include "../ba_game.c"

static void PrepareBlankVersus(BA_Versus *vs)
{
	u8 x;
	u8 y;
	BA_NewVersus(vs, 1UL, 0u, 3u, 0u, 0u, 0u);
	BA_ClearBoard(&vs->p1);
	BA_ClearBoard(&vs->p2);
	for (y = 0u; y < BA_ROWS; y++) {
		for (x = 0u; x < BA_PLAY_COLS; x++) {
			assert(vs->p1.board[x][y] == BA_CELL_EMPTY);
			assert(vs->p2.board[x][y] == BA_CELL_EMPTY);
		}
	}
	vs->p1.next_garbage_number = 10u;
	vs->p2.next_garbage_number = 10u;
}

static void FillStagingRows(BA_Game *g, u8 first, u8 last)
{
	u8 x;
	u8 y;
	for (y = first; y <= last; y++) {
		for (x = 0u; x < BA_PLAY_COLS; x++) {
			g->board[x][y] = BA_MakeGarbage(BA_GARBAGE_NORMAL, (u16)(100u + y));
		}
	}
}

static void ClearRow(BA_Game *g, u8 row)
{
	u8 x;
	for (x = 0u; x < BA_PLAY_COLS; x++) {
		g->board[x][row] = BA_CELL_EMPTY;
	}
}

static u16 CountGarbageId(const BA_Game *g, u16 id)
{
	u8 x;
	u8 y;
	u16 count = 0u;
	for (y = 0u; y < BA_ROWS; y++) {
		for (x = 0u; x < BA_PLAY_COLS; x++) {
			if (BA_GetCellGarbage(g->board[x][y]) != 0u &&
				BA_GetGarbageId(g->board[x][y]) == id) {
				count++;
			}
		}
	}
	return count;
}

static void SettleActiveGarbage(BA_Game *g)
{
	u8 guard = 0u;
	while ((g->event_flags & BA_GAME_INTERNAL_GARBAGE_FALLING) && guard++ < 40u) {
		BA_FallDown(g);
	}
	assert((g->event_flags & BA_GAME_INTERNAL_GARBAGE_FALLING) == 0u);
	g->garbage_shake_frames = 0u;
}

static void TestClassicPipelineLatency(void)
{
	BA_Versus vs;
	u16 frame;
	PrepareBlankVersus(&vs);
	BA_QueueGarbage(&vs.p1, 3u, 1u, 0u);
	assert(BA_GarbageGetDelay(&vs.p1.send_queue[0]) == BA_GARBAGE_DELAY_COUNTER_MAX);
	for (frame = 1u; frame < BA_GARBAGE_PIPELINE_FRAMES; frame++) {
		BA_VersusExchangeGarbage(&vs);
		assert(vs.p1.send_count == 1u);
	}
	BA_VersusExchangeGarbage(&vs);
	assert(vs.p1.send_count == 0u);
	assert(CountGarbageId(&vs.p2, 10u) == 3u);
}

static void TestBlockedAttackRemainsQueued(void)
{
	BA_Versus vs;
	PrepareBlankVersus(&vs);
	FillStagingRows(&vs.p2, BA_VISIBLE_ROWS, (u8)(BA_ROWS - 2u));
	BA_QueueGarbage(&vs.p1, 6u, 1u, 0u);

	BA_VersusExchangeGarbage(&vs);
	assert(vs.p1.send_count == 1u);
	assert(vs.p2.next_garbage_number == 10u);
	assert(CountGarbageId(&vs.p2, 10u) == 0u);
	assert(BA_GarbageGetDelay(&vs.p1.send_queue[0]) == (u8)(BA_GARBAGE_TRANSIT_FRAMES - 1u));

	ClearRow(&vs.p2, 20u);
	while (BA_GarbageGetDelay(&vs.p1.send_queue[0]) != 0u) {
		BA_VersusExchangeGarbage(&vs);
	}
	BA_VersusExchangeGarbage(&vs);
	assert(vs.p1.send_count == 0u);
	assert(vs.p2.next_garbage_number == 11u);
	assert(CountGarbageId(&vs.p2, 10u) == BA_PLAY_COLS);
}

static void TestDeliveredPrefixAndBlockedSuffixKeepOrder(void)
{
	BA_Versus vs;
	PrepareBlankVersus(&vs);
	FillStagingRows(&vs.p2, 13u, (u8)(BA_ROWS - 2u));
	BA_QueueGarbage(&vs.p1, 3u, 1u, 0u);
	BA_QueueGarbage(&vs.p1, 6u, 2u, 0u);

	while (BA_GarbageGetDelay(&vs.p1.send_queue[0]) != 0u) {
		BA_VersusExchangeGarbage(&vs);
	}
	BA_VersusExchangeGarbage(&vs);
	assert(vs.p1.send_count == 1u);
	assert(vs.p1.send_queue[0].width == 6u);
	assert(vs.p1.send_queue[0].height == 2u);
	assert(CountGarbageId(&vs.p2, 10u) == 3u);
	assert(CountGarbageId(&vs.p2, 11u) == 0u);
	SettleActiveGarbage(&vs.p2);

	ClearRow(&vs.p2, 13u);
	ClearRow(&vs.p2, 14u);
	while (BA_GarbageGetDelay(&vs.p1.send_queue[0]) != 0u) {
		BA_VersusExchangeGarbage(&vs);
	}
	BA_VersusExchangeGarbage(&vs);
	assert(vs.p1.send_count == 0u);
	assert(CountGarbageId(&vs.p2, 11u) == (u16)(BA_PLAY_COLS * 2u));
}

static void TestMalformedQueueEntryDoesNotBlockFollowingAttack(void)
{
	BA_Versus vs;
	PrepareBlankVersus(&vs);
	vs.p1.send_queue[0].grey = 0u;
	vs.p1.send_queue[0].width = 0u;
	vs.p1.send_queue[0].height = 1u;
	BA_GarbageSetDelay(&vs.p1.send_queue[0], 0u);
	vs.p1.send_queue[1].grey = 0u;
	vs.p1.send_queue[1].width = 4u;
	vs.p1.send_queue[1].height = 1u;
	BA_GarbageSetDelay(&vs.p1.send_queue[1], 0u);
	vs.p1.send_count = 2u;

	BA_VersusExchangeGarbage(&vs);
	assert(vs.p1.send_count == 0u);
	assert(CountGarbageId(&vs.p2, 10u) == 4u);
}

int main(void)
{
	TestClassicPipelineLatency();
	TestBlockedAttackRemainsQueued();
	TestDeliveredPrefixAndBlockedSuffixKeepOrder();
	TestMalformedQueueEntryDoesNotBlockFollowingAttack();
	return 0;
}
