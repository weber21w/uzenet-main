#include <uzebox.h>
#include "ba_input_device.h"
#include "ba_game.h"
#include "ba_particles.h"
#include "ba_render.h"
#include "ba_video.h"
#include "ba_menu.h"
#include "ba_sound.h"
#if BA_ENABLE_UZENET
#include "ba_uzenet.h"
#endif
#if BA_ENABLE_NETPLAY
#include "ba_netplay.h"
#endif
#if BA_ROOM
#include "ba_network.h"
#endif
#include "blockattack_tiles.h"

#define BA_INPUT_REPEAT_DELAY 20u
#define BA_INPUT_REPEAT_RATE 1u
#define BA_ACTION_BUFFER_FRAMES 4u
#define BA_MANUAL_RAISE_IDLE 0u
#define BA_MANUAL_RAISE_ACTIVE 1u
#define BA_MANUAL_RAISE_INTERRUPTED 2u
#define BA_MANUAL_RAISE_BLOCKED_PRESS 3u
#define BA_RESULT_FILL_FRAMES_PER_ROW 4u
#define BA_RESULT_FILL_TOTAL_FRAMES (BA_VISIBLE_ROWS * BA_RESULT_FILL_FRAMES_PER_ROW)
#ifndef BA_DEFAULT_SPEED_LEVEL
#define BA_DEFAULT_SPEED_LEVEL 1u
#endif
#define BA_DEFAULT_HANDICAP_P1 0u
#define BA_DEFAULT_HANDICAP_P2 0u

#ifndef BA_PERF_DEBUG
#define BA_PERF_DEBUG 0
#endif

#ifndef BA_NETPLAY_ROLE
#define BA_NETPLAY_ROLE BA_UZENET_ROLE_HOST
#endif
#ifndef BA_NETPLAY_INPUT_DELAY
#define BA_NETPLAY_INPUT_DELAY BA_NETPLAY_DEFAULT_INPUT_DELAY
#endif

#define BA_FRONTEND_TITLE 0u
#define BA_FRONTEND_GAME 1u

#define BA_GAME_MODE_SINGLE 0u
#define BA_GAME_MODE_VERSUS 1u
#define BA_GAME_MODE_UZENET 2u

typedef struct {
	u16 prev;
	u8 swap_buffer;
	u8 push_buffer;
	u8 left_hold;
	u8 right_hold;
	u8 up_hold;
	u8 down_hold;
} BA_InputState;

static BA_Versus ba_vs;
static BA_InputState ba_input1;
static BA_InputState ba_input2;
static BA_TitleMenu ba_title_menu;
static BA_PauseMenu ba_pause_menu;
static u32 ba_frame_tick;
static u8 ba_result_frame;
static u8 ba_paused;
static u8 ba_ai_deferred_steps;
static u16 ba_boot_seed;
static u8 ba_match_started;
static u8 ba_frontend_state;
static u8 ba_game_mode;
static u8 ba_title_status;
static u8 ba_net_wait;
static u16 ba_seed_nonce;
static u8 ba_next_gameplay_bg;
#if BA_ROOM
static BA_Async ba_netplay;
#elif BA_ENABLE_NETPLAY
static BA_Netplay ba_netplay;
#endif
#if BA_PERF_DEBUG
static u16 ba_perf_last_vsync;
static u8 ba_perf_overruns;
#endif

static u8 BA_LocalSoundPlayer(void);
static void BA_SoundCheckIncomingGarbage(u16 p1_before, u16 p2_before);

static void BA_WaitFrame(void)
{
#if BA_ROOM
	BA_NetworkWaitVsync(&ba_netplay, 1u);
#else
	WaitVsync(1);
#endif
}

static u16 BA_ReadTitleInput(void)
{
	u16 joy = BA_InputDeviceButtons(0u);
	/* A single-player mouse is also allowed in controller port 2.  Ordinary
	 * port-2 joypads do not unexpectedly take over the title menu. */
	if (BA_InputDeviceIsMouse(1u)) {
		joy |= BA_InputDeviceButtons(1u);
	}
	return joy;
}

static u16 BA_ReadPrimaryInput(void)
{
	u16 joy = BA_InputDeviceButtons(0u);
	/* SINGLE and UzeNet have only one local human, so a mouse in port 2 can
	 * augment the normal port-1 controller.  Local VERSUS remains strictly
	 * port 1 -> P1 and port 2 -> P2. */
	if (ba_game_mode != BA_GAME_MODE_VERSUS && BA_InputDeviceIsMouse(1u)) {
		joy |= BA_InputDeviceButtons(1u);
	}
	return joy;
}

static u16 BA_CaptureInput(BA_InputState *state, u16 joy)
{
	u16 pressed = (u16)(joy & (u16)~state->prev);
	state->prev = joy;
	if (pressed & BTN_A) {
		state->swap_buffer = BA_ACTION_BUFFER_FRAMES;
	}
	return pressed;
}

static void BA_DiscardActionInput(BA_InputState *state)
{
	state->swap_buffer = 0u;
	state->push_buffer = 0u;
}

static u8 BA_ShouldRepeat(u16 joy, u16 mask, u8 *held)
{
	if (!(joy & mask)) {
		*held = 0u;
		return 0u;
	}
	if (*held == 0u) {
		*held = 1u;
		return 1u;
	}
	if (*held < 255u) {
		(*held)++;
	}
	/* Classic TA controller repeat: one immediate move, 20 held frames of DAS,
	 * then one cursor cell every native 60 Hz frame.  This is cheaper than the
	 * old flash lookup table and removes the noticeably sluggish 5-frame repeat. */
	return (u8)(*held > BA_INPUT_REPEAT_DELAY);
}

static void BA_ApplyCursorInput(BA_Game *g, BA_InputState *state, u16 joy)
{
	if (BA_ShouldRepeat(joy, BTN_LEFT, &state->left_hold)) {
		BA_GameMoveCursor(g, 'W');
	}
	if (BA_ShouldRepeat(joy, BTN_RIGHT, &state->right_hold)) {
		BA_GameMoveCursor(g, 'E');
	}
	if (BA_ShouldRepeat(joy, BTN_UP, &state->up_hold)) {
		BA_GameMoveCursor(g, 'N');
	}
	if (BA_ShouldRepeat(joy, BTN_DOWN, &state->down_hold)) {
		BA_GameMoveCursor(g, 'S');
	}

}

static u8 BA_ApplyPlayerInput(BA_Game *g, BA_InputState *state, u16 joy)
{
	u8 did_heavy_push = 0u;
	BA_ApplyCursorInput(g, state, joy);

	/*
	 * Keep short action presses alive for a few display frames.  A swap or
	 * manual push that lands on a transiently illegal panel state is retried
	 * briefly instead of being discarded forever on that exact frame.
	 */
	if (state->swap_buffer != 0u) {
		if (BA_GameTrySwitchAtCursor(g)) {
			state->swap_buffer = 0u;
			BA_SoundSwap();
		}
		else {
			state->swap_buffer--;
		}
	}
	/* Classic manual raise never falls back to an instant whole-row push. A
	 * raise that had already moved before a normal rise lock may finish its
	 * current row after release; pressing B while already locked is cancelled
	 * until B is released, and falling/landing garbage cancels a resumed raise. */
	if ((joy & BTN_B) != 0u) {
		u8 line_pushed = 0u;
		if (state->push_buffer != BA_MANUAL_RAISE_BLOCKED_PRESS) {
			if (BA_GameTryManualRaise(g, &line_pushed)) {
				state->push_buffer = BA_MANUAL_RAISE_ACTIVE;
				if (line_pushed) {
					did_heavy_push = 1u;
					BA_SoundRaise();
				}
			}
			else if (state->push_buffer == BA_MANUAL_RAISE_ACTIVE) {
				state->push_buffer = BA_GameGarbageRiseLocked(g) ?
					BA_MANUAL_RAISE_IDLE : BA_MANUAL_RAISE_INTERRUPTED;
			}
			else if (state->push_buffer == BA_MANUAL_RAISE_INTERRUPTED) {
				if (BA_GameGarbageRiseLocked(g)) state->push_buffer = BA_MANUAL_RAISE_IDLE;
			}
			else {
				state->push_buffer = BA_MANUAL_RAISE_BLOCKED_PRESS;
			}
		}
	}
	else if (state->push_buffer == BA_MANUAL_RAISE_INTERRUPTED) {
		u8 line_pushed = 0u;
		if (BA_GameGarbageRiseLocked(g)) {
			state->push_buffer = BA_MANUAL_RAISE_IDLE;
		}
		else if (BA_GameTryManualRaise(g, &line_pushed)) {
			if (line_pushed) {
				state->push_buffer = BA_MANUAL_RAISE_IDLE;
				did_heavy_push = 1u;
				BA_SoundRaise();
			}
		}
	}
	else {
		state->push_buffer = BA_MANUAL_RAISE_IDLE;
	}
	return did_heavy_push;
}

static void BA_AdvanceFrameClock(void)
{
	/* One successful simulation step per displayed 60 Hz frame. */
	ba_frame_tick++;
}

static void BA_ResetInputState(BA_InputState *state)
{
	state->prev = 0u;
	state->swap_buffer = 0u;
	state->push_buffer = 0u;
	state->left_hold = 0u;
	state->right_hold = 0u;
	state->up_hold = 0u;
	state->down_hold = 0u;
}

static u32 BA_FreshSeed(void)
{
	u32 seed;
	ba_seed_nonce++;
	seed = ((u32)ba_boot_seed << 16) | (u32)(ba_boot_seed ^ 0xa55au ^ ba_seed_nonce);
	return seed;
}

static u8 BA_CurrentStartOverlay(void)
{
	if (ba_frontend_state != BA_FRONTEND_GAME) {
		return BA_START_OVERLAY_NONE;
	}
	if (ba_vs.finished) {
		if (ba_result_frame < BA_RESULT_FILL_TOTAL_FRAMES) {
			return BA_START_OVERLAY_NONE;
		}
		/* Offline results draw their rematch controls inside P1's well; netplay keeps PRESS START. */
		return (ba_game_mode == BA_GAME_MODE_UZENET) ?
			BA_START_OVERLAY_PRESS_START : BA_START_OVERLAY_NONE;
	}
	if (ba_paused) {
		return BA_START_OVERLAY_NONE;
	}
	if (!ba_match_started) {
		return BA_START_OVERLAY_NONE;
	}
	if (ba_frame_tick < 60UL) {
		return BA_START_OVERLAY_3;
	}
	if (ba_frame_tick < 120UL) {
		return BA_START_OVERLAY_2;
	}
	if (ba_frame_tick < BA_START_DELAY_FRAMES) {
		return BA_START_OVERLAY_1;
	}
	if (ba_frame_tick < (BA_START_DELAY_FRAMES + 30UL)) {
		return BA_START_OVERLAY_GO;
	}
	return BA_START_OVERLAY_NONE;
}

static void BA_StartMatch(u32 seed, u8 p2_ai, u8 ai_level, u8 speed_level, u8 handicap_p1, u8 handicap_p2)
{
	u8 match_bg = ba_next_gameplay_bg;
	BA_VideoSetGameplayBackground(match_bg);
	BA_SoundSetMusicTheme(match_bg);
	ba_next_gameplay_bg = (u8)((ba_next_gameplay_bg + 1u) & (BA_BG_THEME_COUNT - 1u));
	ba_frame_tick = 0UL;
	ba_result_frame = 0u;
	ba_paused = 0u;
	ba_ai_deferred_steps = 0u;
	BA_SoundResetMatch();
	BA_ResetInputState(&ba_input1);
	BA_ResetInputState(&ba_input2);
	BA_InputDeviceResetMotion();
	BA_ParticlesInvalidatePreviousDraws();
	BA_ParticlesReset();
	BA_ParticlesSeed((u16)(seed ^ (seed >> 16) ^ ba_boot_seed ^ 0x6d2bu));
	BA_NewVersus(&ba_vs, seed, p2_ai, ai_level, speed_level, handicap_p1, handicap_p2);
	BA_GamePrimeStartDelay(&ba_vs.p1);
	BA_GamePrimeStartDelay(&ba_vs.p2);
	BA_VideoBeginGameplay();
	/* Cover both well rectangles immediately, before the first gameplay raster. */
	BA_VideoRebuildFields(&ba_vs);
	ba_match_started = 1u;
	ba_frontend_state = BA_FRONTEND_GAME;
	ba_title_status = BA_TITLE_STATUS_NONE;
}

static void BA_EnterTitle(void)
{
#if BA_ROOM
	BA_VideoSetNetwork(0);
	BA_NetworkClose();
#endif
	BA_SoundResetMatch();
	ba_frontend_state = BA_FRONTEND_TITLE;
	ba_match_started = 0u;
	ba_paused = 0u;
	ba_net_wait = 0u;
	ba_title_status = BA_TITLE_STATUS_NONE;
	BA_ResetInputState(&ba_input1);
	BA_ResetInputState(&ba_input2);
	BA_InputDeviceResetMotion();
	/* Seed the title edge detector from the buttons that are still physically
	 * held during the transition.  Otherwise the A/START/B press used to leave
	 * pause/result can be seen as a fresh title-menu press on the next frame. */
	ba_title_menu.prev = BA_ReadTitleInput();
	BA_ParticlesInvalidatePreviousDraws();
	BA_ParticlesReset();
#if BA_MODE3_CURSOR_SPRITES
	BA_RenderUpdateCursorSprites(0);
#endif
	BA_VideoEnterTitle();
	BA_VideoDrawTitleMenu(ba_title_menu.selected, ba_title_menu.ai_level, ba_title_status);
}

static void BA_StartOfflineSelection(u8 mode)
{
	ba_game_mode = mode;
	if (BA_ENABLE_AI && mode == BA_GAME_MODE_SINGLE) {
		BA_StartMatch(BA_FreshSeed(), 1u, ba_title_menu.ai_level,
				BA_DEFAULT_SPEED_LEVEL, BA_DEFAULT_HANDICAP_P1, BA_DEFAULT_HANDICAP_P2);
	}
	else {
		BA_StartMatch(BA_FreshSeed(), 0u, BA_AI_LEVEL_DEFAULT,
				BA_DEFAULT_SPEED_LEVEL, BA_DEFAULT_HANDICAP_P1, BA_DEFAULT_HANDICAP_P2);
	}
}


static void BA_ResumeOfflineFromPause(u16 joy1)
{
	/*
	 * Resynchronize held buttons at the pause boundary.  A button pressed to
	 * choose CONT must not become a swap on the first resumed gameplay frame;
	 * likewise P2 may have changed inputs while local versus was frozen.
	 */
	BA_ResetInputState(&ba_input1);
	ba_input1.prev = joy1;
	if (ba_game_mode == BA_GAME_MODE_VERSUS) {
		u16 joy2 = BA_InputDeviceButtons(1u);
		BA_ResetInputState(&ba_input2);
		ba_input2.prev = joy2;
	}
	else {
		BA_ResetInputState(&ba_input2);
	}
	ba_paused = 0u;

	/* The board never changed while paused.  Remove only the center pause UI;
	 * repainting the entire stage and invalidating all 156 field cells here was
	 * unnecessary and could create a visible resume-frame workload spike. */
	BA_VideoClearPauseMenu();
}

#if BA_ENABLE_NETPLAY
static void BA_BeginNetWait(void)
{
#if BA_ROOM
	BA_AsyncInit(&ba_netplay, 0u);
	BA_NetworkBegin();
#else
	u32 seed = BA_FreshSeed();
	BA_NetplayInit(&ba_netplay, BA_NETPLAY_ROLE);
	if (BA_NETPLAY_ROLE == BA_UZENET_ROLE_HOST) {
		BA_NetplayConfigureHost(&ba_netplay, seed, BA_DEFAULT_SPEED_LEVEL,
				BA_DEFAULT_HANDICAP_P1, BA_DEFAULT_HANDICAP_P2,
				BA_NETPLAY_INPUT_DELAY);
	}
#endif
	ba_game_mode = BA_GAME_MODE_UZENET;
	ba_net_wait = 1u;
	ba_title_status = BA_TITLE_STATUS_WAIT;
}
#endif

static void BA_HandleTitle(void)
{
	u16 joy = BA_ReadTitleInput();

#if BA_ENABLE_NETPLAY
	if (ba_net_wait) {
#if BA_ROOM
		BA_NetworkPoll(&ba_netplay);
		if ((joy & (BTN_B | BTN_SELECT)) && !(ba_title_menu.prev & (BTN_B | BTN_SELECT))) {
			BA_EnterTitle();
		} else if (BA_NetworkPhase() == BA_NET_ERROR) {
			BA_EnterTitle();
			ba_title_status = BA_TITLE_STATUS_NET_ERROR;
		} else if (BA_NetworkPhase() == BA_NET_ROOM) {
			/* Both peers use the Room seed and identical compiled rules. */
			ba_next_gameplay_bg = (u8)(BA_NetworkSeed() & (BA_BG_THEME_COUNT - 1u));
			BA_StartMatch(BA_NetworkSeed(), 0u, BA_AI_LEVEL_DEFAULT,
				BA_DEFAULT_SPEED_LEVEL, BA_DEFAULT_HANDICAP_P1, BA_DEFAULT_HANDICAP_P2);
			BA_VideoSetNetwork(&ba_netplay);
			BA_NetworkLoaded();
		}
#else
		u32 seed;
		u8 speed_level;
		u16 handicap_p1;
		u16 handicap_p2;
		u8 input_delay;

		if ((joy & BTN_B) != 0u && (ba_title_menu.prev & BTN_B) == 0u) {
			BA_SoundMenuBack();
			ba_net_wait = 0u;
			ba_title_status = BA_TITLE_STATUS_NONE;
			BA_NetplayInit(&ba_netplay, 0u);
		}
		else {
			BA_NetplayPoll(&ba_netplay);
			if (BA_NetplayTakeMatchStart(&ba_netplay, &seed, &speed_level,
					&handicap_p1, &handicap_p2, &input_delay)) {
				BA_StartMatch(seed, 0u, BA_AI_LEVEL_DEFAULT, speed_level,
						(u8)(handicap_p1 > 255u ? 255u : handicap_p1),
						(u8)(handicap_p2 > 255u ? 255u : handicap_p2));
				ba_game_mode = BA_GAME_MODE_UZENET;
				ba_netplay.input_delay = input_delay;
				BA_NetplayBeginMatch(&ba_netplay);
			}
		}
#endif
		ba_title_menu.prev = joy;
	}
	else
#endif
	{
		BA_MenuAction action;
		u8 old_selected = ba_title_menu.selected;
		u8 old_ai_level = ba_title_menu.ai_level;
		if (joy & (BTN_UP | BTN_DOWN | BTN_LEFT | BTN_RIGHT)) {
			ba_title_status = BA_TITLE_STATUS_NONE;
		}
		action = BA_TitleMenuUpdate(&ba_title_menu, joy);
		if (ba_title_menu.selected != old_selected || ba_title_menu.ai_level != old_ai_level) {
			BA_SoundMenuMove();
		}
		if (action != BA_MENU_ACTION_NONE) {
			BA_SoundMenuConfirm();
		}
		if (action == BA_MENU_ACTION_SINGLE) {
			BA_StartOfflineSelection(BA_GAME_MODE_SINGLE);
		}
		else if (action == BA_MENU_ACTION_VERSUS) {
			BA_StartOfflineSelection(BA_GAME_MODE_VERSUS);
		}
		else if (action == BA_MENU_ACTION_UZENET) {
#if BA_ENABLE_NETPLAY
			BA_BeginNetWait();
#else
			ba_title_status = BA_TITLE_STATUS_NET_OFF;
#endif
		}
	}

	if (ba_frontend_state == BA_FRONTEND_TITLE) {
#if BA_MODE3_CURSOR_SPRITES
		BA_RenderUpdateCursorSprites(0);
#endif
		BA_VideoDrawTitleMenu(ba_title_menu.selected, ba_title_menu.ai_level, ba_title_status);
		BA_WaitFrame();
		BA_InputDevicePoll();
#if BA_ENABLE_NETPLAY && !BA_ROOM
		if (ba_net_wait) {
			BA_NetplayDisplayTick(&ba_netplay);
		}
#endif
	}
}

#if BA_ROOM
static BA_Game *BA_NetworkGame(u8 p) { return p ? &ba_vs.p2 : &ba_vs.p1; }
static u16 BA_PackControls(u16 joy) {
    return ((joy & BTN_LEFT)?1u:0u) | ((joy & BTN_RIGHT)?2u:0u) |
        ((joy & BTN_UP)?4u:0u) | ((joy & BTN_DOWN)?8u:0u) |
        ((joy & BTN_A)?16u:0u) | ((joy & BTN_B)?32u:0u);
}
static u16 BA_ApplyOwnerRecord(u8 p, u16 record, u8 local) {
    BA_Game *g=BA_NetworkGame(p);
    u8 bit=1u<<p;
    if(record & BA_ASYNC_FINAL) {
        if(!!(record & BA_ASYNC_LOST)!=!!g->game_over ||
            (!(record & BA_ASYNC_LOST) && !BA_NetworkGame(p^1u)->game_over)) ba_netplay.failed=1;
        ba_netplay.done|=bit;
        if(record & BA_ASYNC_LOST) ba_netplay.lost|=bit;
        return record;
    }
    if(ba_netplay.done & bit) { ba_netplay.failed=1;return record; }
    BA_InputState *input=p ? &ba_input2 : &ba_input1;
    u16 joy=((record&1u)?BTN_LEFT:0u)|((record&2u)?BTN_RIGHT:0u)|
        ((record&4u)?BTN_UP:0u)|((record&8u)?BTN_DOWN:0u)|
        ((record&16u)?BTN_A:0u)|((record&32u)?BTN_B:0u);
    u32 tick=ba_netplay.ticks[p]++;
    /* Cosmetic events belong to this owner update, even during catch-up. */
    g->pop_count=0; g->event_flags&=(u8)~BA_GAME_EVENT_POP;
    (void)BA_CaptureInput(input,joy);
    if(tick<BA_START_DELAY_FRAMES) {
        BA_ApplyCursorInput(g,input,joy); BA_DiscardActionInput(input);
    } else (void)BA_ApplyPlayerInput(g,input,joy);
    BA_GameUpdateTo(g,tick);
    if(!g->game_over) {
        BA_AsyncOffer(&ba_netplay,p,g);
        if(local) {
            if(BA_AsyncAccept(&ba_netplay,p,g)) record|=BA_ASYNC_GARBAGE;
        } else if((record & BA_ASYNC_GARBAGE) && !BA_AsyncAccept(&ba_netplay,p,g)) ba_netplay.failed=1;
    } else if(record & BA_ASYNC_GARBAGE) ba_netplay.failed=1;
    return record;
}
static u8 BA_UpdateNetplayFrame(void) {
    u16 joy=BA_ReadPrimaryInput();
    BA_NetworkPoll(&ba_netplay);
    if((joy & (BTN_START|BTN_SELECT))==(BTN_START|BTN_SELECT)) { BA_EnterTitle();return 0; }
    if(BA_NetworkPhase()==BA_NET_ERROR || ba_netplay.failed) {
        BA_EnterTitle();ba_title_status=BA_TITLE_STATUS_NET_ERROR;return 0;
    }
    if(BA_NetworkPhase()!=BA_NET_PLAY) return 0;
    u8 p=ba_netplay.role-1u, other=p^1u, advanced=0;
    BA_Game *g=BA_NetworkGame(p);
    BA_InputState *input=p ? &ba_input2 : &ba_input1;
    if(ba_vs.finished) {
        if((joy & (BTN_START|BTN_B)) & ~input->prev && ba_result_frame>=BA_RESULT_FILL_TOTAL_FRAMES) BA_EnterTitle();
        input->prev=joy;return 0;
    }
    u16 before1=ba_vs.p1.next_garbage_number, before2=ba_vs.p2.next_garbage_number;
    {
        u16 record=BA_PackControls(joy);
        if(g->game_over || ba_netplay.lost) record=BA_ASYNC_FINAL | (g->game_over ? BA_ASYNC_LOST : 0u);
        record=BA_ApplyOwnerRecord(p,record,1);
        BA_AsyncCapture(&ba_netplay,record,g);
        advanced=!(record & BA_ASYNC_FINAL);
    }
    u16 record;
    for(u8 budget=2;budget && BA_AsyncRemote(&ba_netplay,&record);budget--) {
        BA_ApplyOwnerRecord(other,record,0);
        if(!BA_AsyncCheck(&ba_netplay,BA_NetworkGame(other))) break;
    }
    if(ba_netplay.done==3u) BA_VersusCheckWin(&ba_vs);
    BA_SoundCheckIncomingGarbage(before1,before2);
    BA_NetworkPoll(&ba_netplay);
    return advanced;
}
#elif BA_ENABLE_NETPLAY
static u8 BA_UpdateNetplayFrame(void)
{
	u16 local_joy = BA_ReadPrimaryInput();
	u16 p1_joy;
	u16 p2_joy;

#if BA_ROOM
	BA_NetworkPoll(&ba_netplay);
	if ((local_joy & (BTN_START | BTN_SELECT)) == (BTN_START | BTN_SELECT)) {
		BA_EnterTitle();
		return 0u;
	}
	if (BA_NetworkPhase() == BA_NET_ERROR ||
			ba_netplay.state >= BA_NETPLAY_STATE_TIMED_OUT) {
		BA_EnterTitle();
		ba_title_status = BA_TITLE_STATUS_NET_ERROR;
		return 0u;
	}
	if (BA_NetworkPhase() != BA_NET_PLAY) return 0u;
#else
	BA_NetplayPoll(&ba_netplay);
#endif
	if (ba_vs.finished) {
		BA_InputState *local_state = (ba_netplay.role == BA_UZENET_ROLE_GUEST) ?
			&ba_input2 : &ba_input1;
		u16 pressed = (u16)(local_joy & (u16)~local_state->prev);
		local_state->prev = local_joy;
		if ((pressed & (BTN_START | BTN_B)) != 0u &&
				ba_result_frame >= BA_RESULT_FILL_TOTAL_FRAMES) {
			if (pressed & BTN_B) BA_SoundMenuBack();
			else BA_SoundMenuConfirm();
			BA_NetplayInit(&ba_netplay, 0u);
			BA_EnterTitle();
		}
		return 0u;
	}
	if (BA_NetplayGetState(&ba_netplay) != BA_NETPLAY_STATE_RUNNING &&
			BA_NetplayGetState(&ba_netplay) != BA_NETPLAY_STATE_STALLED) {
		return 0u;
	}
	(void)BA_NetplayCaptureLocalInput(&ba_netplay, local_joy);
#if BA_ROOM
	BA_NetworkPoll(&ba_netplay);
#else
	BA_NetplayPoll(&ba_netplay);
#endif
	if (!BA_NetplayTakeFrame(&ba_netplay, &p1_joy, &p2_joy)) {
		return 0u;
	}

	{
		u16 p1_garbage_before = ba_vs.p1.next_garbage_number;
		u16 p2_garbage_before = ba_vs.p2.next_garbage_number;

	(void)BA_CaptureInput(&ba_input1, p1_joy);
	(void)BA_CaptureInput(&ba_input2, p2_joy);
	if (ba_frame_tick < BA_START_DELAY_FRAMES) {
		BA_ApplyCursorInput(&ba_vs.p1, &ba_input1, p1_joy);
		BA_ApplyCursorInput(&ba_vs.p2, &ba_input2, p2_joy);
		BA_DiscardActionInput(&ba_input1);
		BA_DiscardActionInput(&ba_input2);
	}
	else {
		(void)BA_ApplyPlayerInput(&ba_vs.p1, &ba_input1, p1_joy);
		(void)BA_ApplyPlayerInput(&ba_vs.p2, &ba_input2, p2_joy);
	}
	BA_VersusUpdate(&ba_vs, ba_frame_tick);
	BA_SoundCheckIncomingGarbage(p1_garbage_before, p2_garbage_before);
	}
	if ((ba_netplay.simulation_frame % BA_NETPLAY_HASH_INTERVAL) == 0u || ba_vs.finished) {
		BA_NetplayRecordStateHash(&ba_netplay,
				(u16)(ba_netplay.simulation_frame - 1u),
				BA_NetplayHashVersus(&ba_vs));
	}
	return 1u;
}
#endif

static u8 BA_LocalSoundPlayer(void)
{
	if (ba_game_mode == BA_GAME_MODE_SINGLE) {
		return 1u;
	}
#if BA_ENABLE_NETPLAY
	if (ba_game_mode == BA_GAME_MODE_UZENET) {
		return (ba_netplay.role == BA_UZENET_ROLE_GUEST) ? 2u : 1u;
	}
#endif
	/* Local versus has two local players, so use the neutral winner stinger. */
	return 0u;
}

static void BA_SoundCheckIncomingGarbage(u16 p1_before, u16 p2_before)
{
	u8 local_player = BA_LocalSoundPlayer();
	u8 received = 0u;
	/* next_garbage_number changes exactly when a garbage object is accepted by
	 * that field. This catches same-frame queue/create/deliver events without a
	 * board scan and remains outside the deterministic game state. */
	if ((local_player == 0u || local_player == 1u) &&
		ba_vs.p1.next_garbage_number != p1_before) {
		received = 1u;
	}
	if ((local_player == 0u || local_player == 2u) &&
		ba_vs.p2.next_garbage_number != p2_before) {
		received = 1u;
	}
	if (received) {
		BA_SoundGarbageIncoming();
	}
}

static u8 BA_UpdateOfflineFrame(void)
{
	u16 joy1 = BA_ReadPrimaryInput();
	u16 pressed1;
	u8 p1_heavy_input = 0u;

	if (ba_paused) {
		u8 old_selected = ba_pause_menu.selected;
		u16 old_prev = ba_pause_menu.prev;
		u16 pressed = (u16)(joy1 & (u16)~old_prev);
		BA_PauseAction action = BA_PauseMenuUpdate(&ba_pause_menu, joy1);
		if (ba_pause_menu.selected != old_selected) {
			BA_SoundMenuMove();
		}
		if (action == BA_PAUSE_ACTION_TITLE) {
			if (pressed & BTN_B) BA_SoundMenuBack();
			else BA_SoundMenuConfirm();
			BA_EnterTitle();
		}
		else if (action == BA_PAUSE_ACTION_CONTINUE) {
			BA_SoundMenuConfirm();
			BA_ResumeOfflineFromPause(joy1);
		}
		return 0u;
	}

	pressed1 = BA_CaptureInput(&ba_input1, joy1);

	if (ba_vs.finished) {
		/* Let the loss sweep complete before accepting any result action. */
		if (ba_result_frame >= BA_RESULT_FILL_TOTAL_FRAMES) {
			if ((pressed1 & BTN_B) != 0u) {
				BA_SoundMenuBack();
				BA_EnterTitle();
			}
			else if ((pressed1 & (BTN_A | BTN_START)) != 0u) {
				BA_SoundMenuConfirm();
				/* Fresh seed, same offline mode/difficulty: immediate rematch. */
				BA_StartOfflineSelection(ba_game_mode);
			}
		}
		return 0u;
	}

	/* START opens an offline-only pause menu after the countdown. */
	if (ba_frame_tick >= BA_START_DELAY_FRAMES && (pressed1 & BTN_START) != 0u) {
		BA_DiscardActionInput(&ba_input1);
		BA_DiscardActionInput(&ba_input2);
		BA_PauseMenuInit(&ba_pause_menu, joy1);
		ba_paused = 1u;
		return 0u;
	}

	if (ba_frame_tick >= BA_START_DELAY_FRAMES) {
		p1_heavy_input = BA_ApplyPlayerInput(&ba_vs.p1, &ba_input1, joy1);
		if (ba_game_mode == BA_GAME_MODE_VERSUS) {
			u16 joy2 = BA_InputDeviceButtons(1u);
			(void)BA_CaptureInput(&ba_input2, joy2);
			(void)BA_ApplyPlayerInput(&ba_vs.p2, &ba_input2, joy2);
		}
	}
	else {
		/* Cursor movement is allowed during 3-2-1, actions are not. */
		BA_ApplyCursorInput(&ba_vs.p1, &ba_input1, joy1);
		BA_DiscardActionInput(&ba_input1);
		if (ba_game_mode == BA_GAME_MODE_VERSUS) {
			u16 joy2 = BA_InputDeviceButtons(1u);
			(void)BA_CaptureInput(&ba_input2, joy2);
			BA_ApplyCursorInput(&ba_vs.p2, &ba_input2, joy2);
			BA_DiscardActionInput(&ba_input2);
		}
	}

	{
		u16 p1_garbage_before = ba_vs.p1.next_garbage_number;
		u16 p2_garbage_before = ba_vs.p2.next_garbage_number;
		if (BA_ENABLE_AI && ba_game_mode == BA_GAME_MODE_SINGLE) {
			BA_VersusUpdateSmoothOffline(&ba_vs, ba_frame_tick, p1_heavy_input,
				&ba_ai_deferred_steps);
		}
		else {
			BA_VersusUpdate(&ba_vs, ba_frame_tick);
		}
		BA_SoundCheckIncomingGarbage(p1_garbage_before, p2_garbage_before);
	}
	return 1u;
}

int main(void)
{
	SetTileTable((const char *)blockattack_tiles);
#if BA_MODE3_CURSOR_SPRITES
	SetSpritesTileBank(0u, (const char *)blockattack_tiles);
	SetUserRamTilesCount(0u);
#endif
	ClearVram();
	BA_RenderInit();
	BA_VideoInit();
	BA_InputDeviceInit();
	BA_SoundInit();
	BA_TitleMenuInit(&ba_title_menu);
	BA_PauseMenuInit(&ba_pause_menu, 0u);
	ba_boot_seed = GetTrueRandomSeed();
	if (ba_boot_seed == 0u) {
		ba_boot_seed = 0x4ba1u;
	}
	ba_seed_nonce = 0u;
	ba_next_gameplay_bg = (u8)(ba_boot_seed & (BA_BG_THEME_COUNT - 1u));
#if BA_PERF_DEBUG
	ba_perf_last_vsync = GetVsyncCounter();
	ba_perf_overruns = 0u;
#endif
#if BA_ENABLE_UZENET && !BA_ROOM
	BA_UzeNetInit();
#endif
	BA_EnterTitle();
	/* UzeVBP reads immediately after a completed VSync.  Prime the cached
	 * input before the first frontend iteration, then keep that cadence once
	 * per displayed frame below. */
	BA_WaitFrame();
	BA_InputDevicePoll();

	while (1) {
		u8 advance_clock = 0u;

		if (ba_frontend_state == BA_FRONTEND_TITLE) {
			BA_HandleTitle();
			continue;
		}

#if BA_ENABLE_UZENET && !BA_ROOM
		if (ba_game_mode != BA_GAME_MODE_UZENET) {
			/* Transport-only builds can still service UART during local play. */
			BA_UzeNetPoll();
		}
#endif

#if BA_ENABLE_NETPLAY
		if (ba_game_mode == BA_GAME_MODE_UZENET) {
			advance_clock = BA_UpdateNetplayFrame();
			if (ba_frontend_state == BA_FRONTEND_TITLE) {
				continue;
			}
		}
		else
#endif
		{
			advance_clock = BA_UpdateOfflineFrame();
			if (ba_frontend_state == BA_FRONTEND_TITLE) {
				continue;
			}
		}

		{
			u8 start_overlay = BA_CurrentStartOverlay();
			BA_SoundProcessFrame(&ba_vs, start_overlay, ba_paused, BA_LocalSoundPlayer());

#if BA_EXPERIMENTAL_SPLIT_SCROLL
		BA_VideoUseNormalVram(0u);
		if (ba_vs.finished) {
			/* Result rows are aligned metatiles, independent of the rise phase. */
			BA_VideoSetScroll(BA_FIELD_P1, 0u);
			BA_VideoSetScroll(BA_FIELD_P2, 0u);
		}
		else {
			BA_VideoSetScrollFromPixels(BA_FIELD_P1, ba_vs.p1.pixels);
			BA_VideoSetScrollFromPixels(BA_FIELD_P2, ba_vs.p2.pixels);
			BA_VideoApplyGarbageShake(BA_FIELD_P1, ba_vs.p1.garbage_shake_frames, ba_vs.p1.ticks);
			BA_VideoApplyGarbageShake(BA_FIELD_P2, ba_vs.p2.garbage_shake_frames, ba_vs.p2.ticks);
		}
#else
		BA_VideoUseNormalVram(1u);
		BA_VideoSetScroll(BA_FIELD_P1, 0u);
		BA_VideoSetScroll(BA_FIELD_P2, 0u);
#endif
		/*
		 * Publish the field-source snapshot immediately after the scroll phase is
		 * known.  The raster now keeps its own destructive row counters, so this
		 * prepared state remains reusable if later frame work runs long.
		 */
		BA_VideoPrepareFrame();
		if (ba_vs.finished) {
			if (ba_result_frame == 0u) {
				/* No particle restore may punch holes back through the result sweep. */
				BA_ParticlesInvalidatePreviousDraws();
				BA_ParticlesReset();
				/* Single-player CPU difficulty follows the player by one step per
				 * completed round.  ba_result_frame==0 guarantees this happens once. */
				if (ba_game_mode == BA_GAME_MODE_SINGLE) {
					ba_title_menu.ai_level = BA_AiLevelAfterSingleResult(
						ba_title_menu.ai_level, ba_vs.winner);
				}
			}
		}
		else if (!ba_paused) {
			/* Pop events are sparse.  Avoid the cross-module renderer call and its
			 * two per-player loops on the overwhelmingly common zero-pop frame. */
			if (ba_vs.p1.pop_count != 0u || ba_vs.p2.pop_count != 0u) {
				BA_RenderSpawnPendingParticles(&ba_vs);
			}
			BA_ParticlesUpdate();
		}
		if (!ba_paused) {
			BA_VideoUpdatePanelAnimation(&ba_vs);
			BA_VideoRebuildFields(&ba_vs);
		}
		if (ba_vs.finished && ba_result_frame < BA_RESULT_FILL_TOTAL_FRAMES &&
				(ba_result_frame & (BA_RESULT_FILL_FRAMES_PER_ROW - 1u)) == 0u) {
			BA_VideoDrawResultFillRow(&ba_vs,
				(u8)(ba_result_frame >> 2u));
		}
		if (!ba_paused) {
			BA_VideoDrawTopStatus(&ba_vs);
			BA_VideoDrawCenterStatus(&ba_vs);
		}
		BA_VideoDrawStartOverlay(&ba_vs, start_overlay);
		BA_VideoDrawResultBanner(&ba_vs,
			(u8)(ba_result_frame >= BA_RESULT_FILL_TOTAL_FRAMES));
		BA_VideoDrawResultPrompt((u8)(ba_vs.finished &&
			ba_result_frame >= BA_RESULT_FILL_TOTAL_FRAMES &&
			ba_game_mode != BA_GAME_MODE_UZENET),
			(ba_game_mode == BA_GAME_MODE_SINGLE) ? ba_title_menu.ai_level : 0u);
		if (!ba_vs.finished && !ba_paused) {
			BA_ParticlesDrawAtomic(&ba_vs);
		}
		/* Draw pause UI last so frozen particles cannot cover the menu text. */
		BA_VideoDrawPauseMenu(ba_paused, ba_pause_menu.selected);
#if BA_ROOM
		if (ba_game_mode == BA_GAME_MODE_UZENET) {
			BA_VideoDrawNetStatus(ba_netplay.role,
				(u8)(BA_NetworkPhase() != BA_NET_PLAY || ba_netplay.done != 0u));
		}
#endif
#if BA_MODE3_CURSOR_SPRITES
		if (!ba_paused) {
			BA_RenderUpdateCursorSprites(&ba_vs);
		}
#endif
#if BA_PERF_DEBUG
		{
			u16 work_vsync = GetVsyncCounter();
			u16 work_frames = (u16)(work_vsync - ba_perf_last_vsync);
			if (work_frames != 0u && ba_perf_overruns != 0xffu) {
				ba_perf_overruns++;
			}
			*debug_port1 = (u8)((work_frames > 255u) ? 255u : work_frames);
			*debug_port2 = ba_perf_overruns;
		}
#endif
		}
		BA_WaitFrame();
		BA_InputDevicePoll();
#if BA_PERF_DEBUG
		ba_perf_last_vsync = GetVsyncCounter();
#endif
		if (ba_vs.finished && ba_result_frame < BA_RESULT_FILL_TOTAL_FRAMES) {
			ba_result_frame++;
		}
		if (advance_clock) {
			BA_AdvanceFrameClock();
		}
#if BA_ENABLE_NETPLAY && !BA_ROOM
		if (ba_game_mode == BA_GAME_MODE_UZENET
#if BA_ROOM
			&& BA_NetworkPhase() == BA_NET_PLAY && !ba_vs.finished
#endif
		) {
			BA_NetplayDisplayTick(&ba_netplay);
		}
#endif
	}
	return 0;
}
