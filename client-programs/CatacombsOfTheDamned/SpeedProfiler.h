#ifndef SPEED_PROFILER_H
#define SPEED_PROFILER_H

#include "Defines.h"

#ifndef SPEED_PROFILER
#define SPEED_PROFILER 0
#endif

#define SPEED_PROFILE_GAME_TOTAL    0xf0
#define SPEED_PROFILE_RENDER_TOTAL  0xf1
#define SPEED_PROFILE_DISPLAY_TOTAL 0xf2
#define SPEED_PROFILE_FRAME_TOTAL   0xf3

typedef enum SpeedProfilerCounter{
	SPEED_COUNTER_CELLS_TESTED = 0,
	SPEED_COUNTER_CELLS_CULLED,
	SPEED_COUNTER_SOLID_CELLS,
	SPEED_COUNTER_WALLS_SUBMITTED,
	SPEED_COUNTER_WALLS_VISIBLE,
	SPEED_COUNTER_COLUMNS_DRAWN,
	SPEED_COUNTER_COUNT
}SpeedProfilerCounter;

#if SPEED_PROFILER
uint16_t SpeedProfiler_Now(void);
void SpeedProfiler_Reset(void);
void SpeedProfiler_BeginFrame(void);
void SpeedProfiler_EndFrame(void);
void SpeedProfiler_CancelFrame(void);
void SpeedProfiler_Record(uint8_t code, uint16_t halfLines);
void SpeedProfiler_Count(SpeedProfilerCounter counter, uint16_t amount);
void SpeedProfiler_HandleInput(u16 pressedButtons);
void SpeedProfiler_BeginStage(uint8_t code);
void SpeedProfiler_NextStage(uint8_t code);
void SpeedProfiler_EndStage(void);
void SpeedProfiler_Draw(void);

#define SPEED_PROFILE_TIMER(name) uint16_t name
#define SPEED_PROFILE_TIMER_SET(name) do{ (name) = SpeedProfiler_Now(); }while(0)
#define SPEED_PROFILE_RECORD(code, name) \
	SpeedProfiler_Record((code), (uint16_t)(SpeedProfiler_Now() - (name)))
#define SPEED_PROFILE_STAGE_BEGIN(code) SpeedProfiler_BeginStage((code))
#define SPEED_PROFILE_STAGE_NEXT(code) SpeedProfiler_NextStage((code))
#define SPEED_PROFILE_STAGE_END() SpeedProfiler_EndStage()
#define SPEED_PROFILE_COUNT(counter, amount) \
	SpeedProfiler_Count((counter), (amount))
#else
#define SpeedProfiler_Reset() do{}while(0)
#define SpeedProfiler_BeginFrame() do{}while(0)
#define SpeedProfiler_EndFrame() do{}while(0)
#define SpeedProfiler_CancelFrame() do{}while(0)
#define SpeedProfiler_HandleInput(pressedButtons) do{ (void)(pressedButtons); }while(0)
#define SpeedProfiler_Draw() do{}while(0)
#define SPEED_PROFILE_TIMER(name)
#define SPEED_PROFILE_TIMER_SET(name) do{}while(0)
#define SPEED_PROFILE_RECORD(code, name) do{}while(0)
#define SPEED_PROFILE_STAGE_BEGIN(code) do{}while(0)
#define SPEED_PROFILE_STAGE_NEXT(code) do{}while(0)
#define SPEED_PROFILE_STAGE_END() do{}while(0)
#define SPEED_PROFILE_COUNT(counter, amount) do{}while(0)
#endif

#endif
