#ifndef UFO_RACE_SERIES_H
#define UFO_RACE_SERIES_H
#define UF_DRIVERS 4
#define UF_GP_FLAG 64
#define UF_CONFIRM 32
#define UF_EXIT 64
#define UF_EVENT_TAG 128
#define UF_PHASE_LOAD 0
#define UF_PHASE_READY 1
#define UF_PHASE_COUNTDOWN 2
#define UF_PHASE_RACE 3
#define UF_PHASE_RESULTS 4

typedef struct {
    u16 clock, deadline, total[4], best[4];
    u8 active, humans, selection, difficulty, laps, round, phase, countdown;
    u8 track, waypoint[4], lap[4], place[4], points[4], done, ready, pending;
    u8 cursor, proposal, config_ready, result_timer;
} UfoRaceSeries;
static UfoRaceSeries g_series;
static void UfSeriesBegin(u8 humans,u8 host_setup);
static void UfSeriesUpdate(void);
static void UfSeriesDraw(void);
static u8 UfSeriesTile(s16 x,s16 y);
static void UfSeriesResetPlayer(UfoRacePlayer* p,u8 id);
#endif
