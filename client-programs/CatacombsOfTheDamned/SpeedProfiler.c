#include "Defines.h"
#include "SpeedProfiler.h"
#include "Screen.h"
#include "Font.h"

#if SPEED_PROFILER
#include <util/atomic.h>

extern volatile uint8_t sync_phase;
extern volatile uint8_t sync_pulse;
extern volatile uint8_t first_render_line;
extern volatile uint8_t render_lines_count;

#define SPEED_PROFILE_VSYNC_HALF_LINES \
	(SYNC_PRE_EQ_PULSES + SYNC_EQ_PULSES + SYNC_POST_EQ_PULSES)
#define SPEED_PROFILE_FRAME_HALF_LINES \
	((SYNC_HSYNC_PULSES * 2U) + SPEED_PROFILE_VSYNC_HALF_LINES)

// A complete Mode 23 scanout occupies the application CPU from the first
// render interrupt through the mode's final hsync pulse.  Compress that window
// out of the profiler clock.  Measurements then represent time available to
// game code instead of charging whichever phase happened to be interrupted by
// the 128-line video renderer.
#define SPEED_PROFILE_SCANOUT_EXTRA_LINES 1U
#define SPEED_PROFILE_AVERAGE_SHIFT 4U

typedef enum SpeedProfilerView{
	SPEED_PROFILER_VIEW_COMPACT = 0,
	SPEED_PROFILER_VIEW_FULL,
	SPEED_PROFILER_VIEW_HIDDEN,
	SPEED_PROFILER_VIEW_COUNT
}SpeedProfilerView;

typedef enum SpeedProfilerMetric{
	SPEED_METRIC_FRAME = 0,
	SPEED_METRIC_GAME,
	SPEED_METRIC_RENDER,
	SPEED_METRIC_DISPLAY,
	SPEED_METRIC_BACKGROUND,
	SPEED_METRIC_CAMERA,
	SPEED_METRIC_WALLS,
	SPEED_METRIC_MULTIPLAYER_DRAW,
	SPEED_METRIC_ENEMY_DRAW,
	SPEED_METRIC_PROJECTILE_DRAW,
	SPEED_METRIC_PARTICLE_DRAW,
	SPEED_METRIC_QUEUED_DRAW,
	SPEED_METRIC_WEAPON_DRAW,
	SPEED_METRIC_HUD,
	SPEED_METRIC_COUNT
}SpeedProfilerMetric;

typedef struct SpeedProfilerData{
	uint16_t sample[SPEED_METRIC_COUNT];
	uint16_t latest[SPEED_METRIC_COUNT];
	uint16_t average[SPEED_METRIC_COUNT];
	uint16_t counterSample[SPEED_COUNTER_COUNT];
	uint16_t counterLatest[SPEED_COUNTER_COUNT];
	uint16_t stageStart;
	bool averageValid;
	uint8_t stageCode;
	bool stageActive;
	bool frameActive;
	uint8_t view;
}SpeedProfilerData;

static SpeedProfilerData SpeedProfiler_data;

static uint8_t SpeedProfiler_MetricFromCode(uint8_t code){
	if(code == SPEED_PROFILE_DISPLAY_TOTAL)
		return SPEED_METRIC_DISPLAY;

	// Renderer stages 0x20..0x29 are deliberately ordered to match the
	// contiguous renderer metric entries. This avoids a large switch table in
	// the profile-only build.
	if(code >= 0x20 && code <= 0x29)
		return (uint8_t)(SPEED_METRIC_BACKGROUND + (code - 0x20));

	return SPEED_METRIC_COUNT;
}

uint16_t SpeedProfiler_Now(void){
	uint16_t frame;
	uint16_t rawOffset;
	uint16_t cpuOffset;
	uint16_t scanStart;
	uint16_t scanEnd;
	uint16_t scanSpan;
	uint16_t cpuFrameHalfLines;
	uint8_t phase;
	uint8_t pulse;
	uint8_t firstLine;
	uint8_t renderLines;

	// All timing fields are maintained by the video interrupt.  Read one
	// coherent snapshot so the pulse position belongs to the same frame.
	ATOMIC_BLOCK(ATOMIC_RESTORESTATE){
		frame = GetVsyncCounter();
		phase = sync_phase;
		pulse = sync_pulse;
		firstLine = first_render_line;
		renderLines = render_lines_count;
	}

	if(phase != 0){
		if(pulse > SYNC_HSYNC_PULSES)
			pulse = SYNC_HSYNC_PULSES;
		rawOffset = SPEED_PROFILE_VSYNC_HALF_LINES +
			((uint16_t)(SYNC_HSYNC_PULSES - pulse) << 1);
	}else{
		if(pulse > SPEED_PROFILE_VSYNC_HALF_LINES)
			pulse = SPEED_PROFILE_VSYNC_HALF_LINES;
		rawOffset = SPEED_PROFILE_VSYNC_HALF_LINES - pulse;
	}

	if(renderLines == 0){
		scanStart = SPEED_PROFILE_FRAME_HALF_LINES;
		scanEnd = scanStart;
		scanSpan = 0;
	}else{
		// The kernel decrements sync_pulse before testing FIRST_RENDER_LINE,
		// hence the extra line in the start position.  Mode 23 emits one final
		// hsync after its visible rows, represented by the extra span line.
		scanStart = SPEED_PROFILE_VSYNC_HALF_LINES +
			(((uint16_t)firstLine + 1U) << 1);
		scanSpan = ((uint16_t)renderLines +
			SPEED_PROFILE_SCANOUT_EXTRA_LINES) << 1;
		scanEnd = scanStart + scanSpan;
		if(scanEnd > SPEED_PROFILE_FRAME_HALF_LINES)
			scanEnd = SPEED_PROFILE_FRAME_HALF_LINES;
		scanSpan = scanEnd - scanStart;
	}

	if(rawOffset <= scanStart)
		cpuOffset = rawOffset;
	else if(rawOffset < scanEnd)
		cpuOffset = scanStart;
	else
		cpuOffset = rawOffset - scanSpan;

	cpuFrameHalfLines = SPEED_PROFILE_FRAME_HALF_LINES - scanSpan;
	return (uint16_t)(frame * cpuFrameHalfLines + cpuOffset);
}

void SpeedProfiler_Reset(void){
	memset(&SpeedProfiler_data, 0, sizeof(SpeedProfiler_data));
}

void SpeedProfiler_BeginFrame(void){
	memset(SpeedProfiler_data.sample, 0, sizeof(SpeedProfiler_data.sample));
	memset(SpeedProfiler_data.counterSample, 0,
		sizeof(SpeedProfiler_data.counterSample));
	SpeedProfiler_data.stageActive = false;
	SpeedProfiler_data.frameActive = true;
}

void SpeedProfiler_CancelFrame(void){
	SpeedProfiler_data.stageActive = false;
	SpeedProfiler_data.frameActive = false;
}

void SpeedProfiler_EndFrame(void){
	uint8_t i;

	if(!SpeedProfiler_data.frameActive)
		return;

	// Frame, game, and renderer totals are derived from the exact stage
	// samples committed by this frame. This guarantees W <= R <= F for every
	// sample and avoids comparing independently interrupted wall-clock spans.
	SpeedProfiler_data.sample[SPEED_METRIC_FRAME] =
		SpeedProfiler_data.sample[SPEED_METRIC_GAME] +
		SpeedProfiler_data.sample[SPEED_METRIC_RENDER];
	memcpy(SpeedProfiler_data.latest, SpeedProfiler_data.sample,
		sizeof(SpeedProfiler_data.latest));
	memcpy(SpeedProfiler_data.counterLatest, SpeedProfiler_data.counterSample,
		sizeof(SpeedProfiler_data.counterLatest));

	for(i = 0; i < SPEED_METRIC_COUNT; i++){
		uint16_t sample = SpeedProfiler_data.sample[i];

		if(!SpeedProfiler_data.averageValid){
			SpeedProfiler_data.average[i] = sample;
		}else{
			int32_t delta;

			// A 1/16 rolling average settles quickly enough for interactive
			// comparison without division or a per-metric history ring.
			delta = (int32_t)sample - SpeedProfiler_data.average[i];
			if(delta >= 0)
				delta += (1L << (SPEED_PROFILE_AVERAGE_SHIFT - 1U));
			else
				delta -= (1L << (SPEED_PROFILE_AVERAGE_SHIFT - 1U));
			SpeedProfiler_data.average[i] = (uint16_t)
				((int32_t)SpeedProfiler_data.average[i] +
				(delta >> SPEED_PROFILE_AVERAGE_SHIFT));
		}
	}

	SpeedProfiler_data.averageValid = true;
	SpeedProfiler_data.stageActive = false;
	SpeedProfiler_data.frameActive = false;
}

void SpeedProfiler_Record(uint8_t code, uint16_t halfLines){
	uint8_t metric;

	if(!SpeedProfiler_data.frameActive)
		return;

	if(code >= 0x10 && code <= 0x16)
		SpeedProfiler_data.sample[SPEED_METRIC_GAME] += halfLines;
	else if(code >= 0x20 && code <= 0x29)
		SpeedProfiler_data.sample[SPEED_METRIC_RENDER] += halfLines;

	metric = SpeedProfiler_MetricFromCode(code);
	if(metric != SPEED_METRIC_COUNT &&
		metric != SPEED_METRIC_GAME && metric != SPEED_METRIC_RENDER &&
		metric != SPEED_METRIC_FRAME)
		SpeedProfiler_data.sample[metric] = halfLines;
}

void SpeedProfiler_HandleInput(u16 pressedButtons){
#ifdef BTN_X
	if(pressedButtons & BTN_X){
		SpeedProfiler_data.view++;
		if(SpeedProfiler_data.view >= SPEED_PROFILER_VIEW_COUNT)
			SpeedProfiler_data.view = SPEED_PROFILER_VIEW_COMPACT;
	}
#else
	(void)pressedButtons;
#endif
}

void SpeedProfiler_Count(SpeedProfilerCounter counter, uint16_t amount){
	if(!SpeedProfiler_data.frameActive || counter >= SPEED_COUNTER_COUNT)
		return;

	// All counters are reset every frame and their maximum possible values are
	// far below 65535, so saturation only added profile-build flash cost.
	SpeedProfiler_data.counterSample[counter] += amount;
}

void SpeedProfiler_BeginStage(uint8_t code){
	if(!SpeedProfiler_data.frameActive)
		return;

	SpeedProfiler_data.stageCode = code;
	SpeedProfiler_data.stageStart = SpeedProfiler_Now();
	SpeedProfiler_data.stageActive = true;
}

void SpeedProfiler_NextStage(uint8_t code){
	uint16_t now;

	if(!SpeedProfiler_data.frameActive)
		return;

	now = SpeedProfiler_Now();
	if(SpeedProfiler_data.stageActive)
		SpeedProfiler_Record(SpeedProfiler_data.stageCode,
			(uint16_t)(now - SpeedProfiler_data.stageStart));
	SpeedProfiler_data.stageCode = code;
	SpeedProfiler_data.stageStart = now;
	SpeedProfiler_data.stageActive = true;
}

void SpeedProfiler_EndStage(void){
	if(SpeedProfiler_data.frameActive && SpeedProfiler_data.stageActive){
		uint16_t now = SpeedProfiler_Now();
		SpeedProfiler_Record(SpeedProfiler_data.stageCode,
			(uint16_t)(now - SpeedProfiler_data.stageStart));
		SpeedProfiler_data.stageActive = false;
	}
}

static void SpeedProfiler_PrintValue(char label, uint8_t line, uint8_t x,
		uint16_t value){
	Font_PrintChar(label, line, x, COLOUR_WHITE);
	Font_PrintHex16(value, line, x + 4, COLOUR_WHITE);
}

static void SpeedProfiler_PrintPair(char first, char second, uint8_t line,
		uint8_t x, uint16_t value){
	Font_PrintChar(first, line, x, COLOUR_WHITE);
	Font_PrintChar(second, line, x + 4, COLOUR_WHITE);
	Font_PrintHex16(value, line, x + 8, COLOUR_WHITE);
}

static void SpeedProfiler_PrintTotals(char rowLabel, uint8_t line,
		const uint16_t *values){
	Font_PrintChar(rowLabel, line, 0, COLOUR_WHITE);
	SpeedProfiler_PrintValue('F', line, 8, values[SPEED_METRIC_FRAME]);
	SpeedProfiler_PrintValue('G', line, 32, values[SPEED_METRIC_GAME]);
	SpeedProfiler_PrintValue('R', line, 56, values[SPEED_METRIC_RENDER]);
	SpeedProfiler_PrintValue('D', line, 80, values[SPEED_METRIC_DISPLAY]);
}

void SpeedProfiler_Draw(void){
	// Display the previous completed sample set. The current frame is committed
	// after Display(), so the overlay itself never contaminates its own values.
	if(SpeedProfiler_data.view == SPEED_PROFILER_VIEW_HIDDEN)
		return;

	if(SpeedProfiler_data.view == SPEED_PROFILER_VIEW_COMPACT){
		// One row is enough for continuous play: average frame, walls, queued
		// drawables, and Display(). BTN_X cycles compact/full/hidden.
		memset(Screen_GetBuffer(), 0, DISPLAY_WIDTH);
		SpeedProfiler_PrintValue('F', 0, 0,
			SpeedProfiler_data.average[SPEED_METRIC_FRAME]);
		SpeedProfiler_PrintValue('W', 0, 32,
			SpeedProfiler_data.average[SPEED_METRIC_WALLS]);
		SpeedProfiler_PrintValue('Q', 0, 64,
			SpeedProfiler_data.average[SPEED_METRIC_QUEUED_DRAW]);
		SpeedProfiler_PrintValue('D', 0, 96,
			SpeedProfiler_data.average[SPEED_METRIC_DISPLAY]);
		return;
	}

	memset(Screen_GetBuffer(), 0, DISPLAY_WIDTH * 6U);

	SpeedProfiler_PrintTotals('L', 0, SpeedProfiler_data.latest);
	SpeedProfiler_PrintTotals('A', 1, SpeedProfiler_data.average);

	SpeedProfiler_PrintValue('W', 2, 0,
		SpeedProfiler_data.latest[SPEED_METRIC_WALLS]);
	Font_PrintChar('T', 2, 24, COLOUR_WHITE);
	Font_PrintHex8((uint8_t)SpeedProfiler_data.counterLatest[
		SPEED_COUNTER_CELLS_TESTED], 2, 28, COLOUR_WHITE);
	Font_PrintChar('X', 2, 40, COLOUR_WHITE);
	Font_PrintHex8((uint8_t)SpeedProfiler_data.counterLatest[
		SPEED_COUNTER_CELLS_CULLED], 2, 44, COLOUR_WHITE);
	Font_PrintChar('S', 2, 56, COLOUR_WHITE);
	Font_PrintHex8((uint8_t)SpeedProfiler_data.counterLatest[
		SPEED_COUNTER_SOLID_CELLS], 2, 60, COLOUR_WHITE);
	Font_PrintChar('B', 2, 72, COLOUR_WHITE);
	Font_PrintHex8((uint8_t)SpeedProfiler_data.counterLatest[
		SPEED_COUNTER_WALLS_SUBMITTED], 2, 76, COLOUR_WHITE);
	Font_PrintChar('V', 2, 88, COLOUR_WHITE);
	Font_PrintHex8((uint8_t)SpeedProfiler_data.counterLatest[
		SPEED_COUNTER_WALLS_VISIBLE], 2, 92, COLOUR_WHITE);
	Font_PrintChar('C', 2, 104, COLOUR_WHITE);
	Font_PrintHex16(SpeedProfiler_data.counterLatest[
		SPEED_COUNTER_COLUMNS_DRAWN], 2, 108, COLOUR_WHITE);

	SpeedProfiler_PrintPair('B', 'G', 3, 0,
		SpeedProfiler_data.latest[SPEED_METRIC_BACKGROUND]);
	SpeedProfiler_PrintPair('C', 'A', 3, 40,
		SpeedProfiler_data.latest[SPEED_METRIC_CAMERA]);
	SpeedProfiler_PrintPair('M', 'P', 3, 80,
		SpeedProfiler_data.latest[SPEED_METRIC_MULTIPLAYER_DRAW]);

	SpeedProfiler_PrintPair('E', 'D', 4, 0,
		SpeedProfiler_data.latest[SPEED_METRIC_ENEMY_DRAW]);
	SpeedProfiler_PrintPair('P', 'D', 4, 40,
		SpeedProfiler_data.latest[SPEED_METRIC_PROJECTILE_DRAW]);
	SpeedProfiler_PrintPair('P', 'T', 4, 80,
		SpeedProfiler_data.latest[SPEED_METRIC_PARTICLE_DRAW]);

	SpeedProfiler_PrintPair('Q', 'D', 5, 0,
		SpeedProfiler_data.latest[SPEED_METRIC_QUEUED_DRAW]);
	SpeedProfiler_PrintPair('W', 'P', 5, 40,
		SpeedProfiler_data.latest[SPEED_METRIC_WEAPON_DRAW]);
	SpeedProfiler_PrintPair('H', 'D', 5, 80,
		SpeedProfiler_data.latest[SPEED_METRIC_HUD]);

}
#endif
