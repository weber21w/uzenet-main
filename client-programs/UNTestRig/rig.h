#ifndef UN_TEST_RIG_H
#define UN_TEST_RIG_H
#include <stdint.h>
#ifndef RIG_BULK_BLOCK_MAX
#define RIG_BULK_BLOCK_MAX 1024
#endif
#if RIG_BULK_BLOCK_MAX != 128 && RIG_BULK_BLOCK_MAX != 192 && RIG_BULK_BLOCK_MAX != 1024 && RIG_BULK_BLOCK_MAX != 4096
#error Unsupported passive-read experiment size
#endif
#if defined(RIG_BENCH_CACHED_READS) && (!defined(RIG_BENCH_INLINE) || (RIG_BULK_BLOCK_MAX != 128 && !defined(RIG_BENCH_READ_WINDOW)))
#error Cached reads require the inline bench
#endif
#ifdef RIG_BENCH_READ_WINDOW
#if !defined(RIG_BENCH_CACHED_READS) || RIG_BULK_BLOCK_MAX != 192
#error Read-window control requires the cached 192-byte inline bench
#endif
extern uint8_t rig_bulk_window;
#define RIG_BULK_LIMIT rig_bulk_window
#else
#define RIG_BULK_LIMIT RIG_BULK_BLOCK_MAX
#endif
#ifndef RIG_GAME_FRAMES
#define RIG_GAME_FRAMES 600
#endif
#if RIG_GAME_FRAMES != 600 && RIG_GAME_FRAMES != 18000
#error Unsupported game measurement length
#endif
#if RIG_GAME_FRAMES != 600 && (!defined(RIG_ISP_BENCH) || !defined(RIG_BENCH_GAME) || !defined(RIG_BENCH_DIAG_STAGES))
#error Long game measurement requires the isolated service-profile bench
#endif
#define RIG_GAME_TIMEOUT_MS (RIG_GAME_FRAMES == 600 ? 120000UL : 420000UL)
#define RIG_STRINGIFY_(x) #x
#define RIG_STRINGIFY(x) RIG_STRINGIFY_(x)
#if defined(RIG_BENCH_STREAM_COALESCE) && !defined(RIG_BENCH_INPUT_STREAM)
#error "Coalesced stream requires the isolated input stream profile"
#endif
#if defined(RIG_BENCH_INPUT_STREAM) && (!defined(RIG_BENCH_STACK_PROFILE) || defined(RIG_BENCH_MESSAGES) || !UN_MINIMAL_STREAM_EXTENSIONS)
#error "Input stream requires an isolated stream-enabled stack profile without messages"
#endif
#if defined(RIG_BENCH_MESSAGE_OVERLAP) && (!defined(RIG_BENCH_MESSAGE_PACING) || !defined(RIG_BENCH_MESSAGES) || !defined(RIG_BENCH_STACK_PROFILE))
#error "Message overlap requires the isolated paced message/stack profile"
#endif
#if defined(RIG_BENCH_DIAG_STAGES) && (!defined(RIG_ISP_BENCH) || !defined(RIG_BENCH_GAME))
#error Service-stage diagnostics require the isolated game bench
#endif
#if defined(RIG_BENCH_FAST) && !defined(RIG_ISP_BENCH)
#error Faster baud is an isolated ISP experiment
#endif
#ifdef RIG_ISP_BENCH
#ifdef RIG_BENCH_FAST
#ifdef RIG_BENCH_CRC
#ifdef RIG_BENCH_VIDEO
#ifdef RIG_BENCH_INLINE
#ifdef RIG_BENCH_CACHED_READS
#ifdef RIG_BENCH_ENDPOINT
#ifdef RIG_BENCH_FLOW
#ifdef RIG_BENCH_GAME
#if defined(RIG_BENCH_MESSAGES) && !defined(RIG_BENCH_STACK_PROFILE)
#error "Message profile requires the isolated worker stack profile"
#endif
#ifdef RIG_BENCH_STACK_PROFILE
#if !defined(RIG_BENCH_DIAG_STAGES) || defined(RIG_BENCH_MAC_PROFILE)
#error "Stack profile requires staged diagnostics without paired MAC benchmark"
#endif
#ifdef RIG_BENCH_INPUT_STREAM
#ifdef RIG_BENCH_STREAM_COALESCE
#define RIG_BUILD (RIG_GAME_FRAMES == 600 ? 2835UL : 2836UL)
#else
#define RIG_BUILD (RIG_GAME_FRAMES == 600 ? 2833UL : 2834UL)
#endif
#elif defined(RIG_BENCH_MESSAGES)
#ifdef RIG_BENCH_MESSAGE_PACING
#ifdef RIG_BENCH_MESSAGE_OVERLAP
#define RIG_BUILD (RIG_GAME_FRAMES == 600 ? 2831UL : 2832UL)
#else
#define RIG_BUILD (RIG_GAME_FRAMES == 600 ? 2829UL : 2830UL)
#endif
#else
#define RIG_BUILD (RIG_GAME_FRAMES == 600 ? 2827UL : 2828UL)
#endif
#else
#define RIG_BUILD (RIG_GAME_FRAMES == 600 ? 2825UL : 2826UL)
#endif
#elif defined(RIG_BENCH_MAC_PROFILE)
#if !defined(RIG_BENCH_DIAG_STAGES) || RIG_GAME_FRAMES != 600
#error "MAC profile requires the600-frame staged diagnostic bench"
#endif
#define RIG_BUILD 2824UL
#elif defined(RIG_BENCH_DIAG_STAGES)
#define RIG_BUILD (RIG_GAME_FRAMES == 600 ? 2822UL : 2823UL)
#else
#define RIG_BUILD 2821UL
#endif
#else
#define RIG_BUILD 2817UL
#endif
#else
#define RIG_BUILD 2816UL
#endif
#elif defined(RIG_BENCH_READ_WINDOW)
#define RIG_BUILD 2815UL
#else
#define RIG_BUILD 2814UL
#endif
#else
#define RIG_BUILD (RIG_BULK_BLOCK_MAX == 128 ? 2810UL : 2809UL)
#endif
#else
#define RIG_BUILD 2807UL
#endif
#elif defined(RIG_BENCH_TIMING_GUARD)
#define RIG_BUILD 2806UL
#elif defined(RIG_BENCH_TIMING)
#define RIG_BUILD 2805UL
#else
#define RIG_BUILD 2804UL
#endif
#else
#define RIG_BUILD 2803UL
#endif
#else
#define RIG_BUILD (RIG_BULK_BLOCK_MAX == 4096 ? 2812UL : 2811UL)
#endif
#define RIG_BULK_STATUS "\"bulk_block_max\":" RIG_STRINGIFY(RIG_BULK_BLOCK_MAX) ","
#define RIG_WRITES_ENABLED 0
#else
#define RIG_BUILD 30UL
#define RIG_BULK_STATUS ""
#define RIG_WRITES_ENABLED 1
#endif
#ifdef RIG_BENCH_VIDEO
#if !defined(RIG_ISP_BENCH) || !defined(RIG_BENCH_TIMING_GUARD)
#error Video load control requires the guarded ISP bench
#endif
extern uint8_t rig_video_lines,rig_video_hold;
uint8_t RigVideo(uint8_t lines);
#endif
#ifdef RIG_BENCH_INLINE
#if !defined(RIG_BENCH_VIDEO)
#error Inline mixer bench requires video controls
#endif
extern uint8_t rig_pwm_min,rig_pwm_max;
#endif
#define RIG_FILE "UN_TEST.UZE"
#define RIG_ACTIVE 61952UL
#define RIG_STAGE RIG_ACTIVE
#define RIG_JOURNAL (RIG_STAGE+RIG_ACTIVE)
#define RIG_FIRMWARE (RIG_JOURNAL+512UL)
#define RIG_FW_CAPACITY 4194304UL
#define RIG_FW_META (RIG_FIRMWARE+RIG_FW_CAPACITY)
#define RIG_TOTAL (RIG_FW_META+512UL)
#define RIG_PORT 8080
enum { RIG_IDLE, RIG_TEST_AT, RIG_TEST_SPI, RIG_TEST_SD, RIG_INSTALL, RIG_FLASH, RIG_TEST_DIAGNOSTICS, RIG_TEST_UART, RIG_SET_FAULTS, RIG_TEST_UART_MATCHED, RIG_TEST_UART_230400, RIG_TEST_UART_BUFFERED, RIG_TEST_UART_BUFFERED_MATCHED, RIG_TEST_UART_BUFFERED_230400, RIG_TEST_BULK, RIG_TEST_BULK_MATCHED, RIG_TEST_BULK_FAST, RIG_TEST_ENDPOINT, RIG_TEST_FLOW, RIG_TEST_GAME, RIG_TEST_GAME_PUSH };
#ifdef RIG_BENCH_ENDPOINT
#if !defined(RIG_BENCH_INLINE)
#error Endpoint client test requires the inline bench
#endif
#define RIG_ENDPOINT_JOB(j) ((j)==RIG_TEST_ENDPOINT)
#else
#define RIG_ENDPOINT_JOB(j) 0
#endif
#ifdef RIG_BENCH_FLOW
#if !defined(RIG_BENCH_ENDPOINT)
#error PA7 ISR flow test requires endpoint bench
#endif
extern volatile uint8_t uart_rx_pause_level;
extern uint8_t rig_flow_peak;
extern uint16_t rig_flow_stops;
#define RIG_FLOW_JOB(j) ((j)==RIG_TEST_FLOW)
#else
#define RIG_FLOW_JOB(j) 0
#endif
#ifdef RIG_BENCH_GAME
#if !defined(RIG_BENCH_FLOW)
#error Game test requires ISR flow profile
#endif
typedef struct {uint16_t frames,pushes,waits,retries;uint8_t stage,status,local,credit;} RigGameStats;
extern RigGameStats rig_game;
extern uint8_t rig_game_defer,rig_game_delay;
uint8_t RigRoomOpen(void);
uint8_t RigRoomClose(void);
#define RIG_GAME_JOB(j) ((j)==RIG_TEST_GAME||(j)==RIG_TEST_GAME_PUSH)
#else
#define RIG_GAME_JOB(j) 0
#endif
#define RIG_UART_POLLED_JOB(j) ((j)==RIG_TEST_UART||(j)==RIG_TEST_UART_MATCHED||(j)==RIG_TEST_UART_230400)
#ifdef RIG_BENCH_FAST
#define RIG_UART_LAST_JOB RIG_TEST_BULK_FAST
#else
#define RIG_UART_LAST_JOB RIG_TEST_BULK_MATCHED
#endif
#define RIG_UART_BULK_JOB(j) ((j)>=RIG_TEST_BULK&&(j)<=RIG_UART_LAST_JOB)
#define RIG_UART_BUFFERED_JOB(j) (((j)>=RIG_TEST_UART_BUFFERED&&(j)<=RIG_UART_LAST_JOB)||RIG_ENDPOINT_JOB(j)||RIG_FLOW_JOB(j)||RIG_GAME_JOB(j))
#define RIG_UART_JOB(j) (RIG_UART_POLLED_JOB(j)||RIG_UART_BUFFERED_JOB(j))
typedef struct {
 uint32_t run, bytes, crc, errors, ticks, min_ticks, max_ticks, sample_ticks;
 uint16_t samples, divisor;
 uint16_t uart_errors,uart_tail;
 uint8_t uart_bound;
 uint8_t job, passed, running, flash_phase;
} RigResult;
extern RigResult rig_result;
extern uint8_t rig_fault_settings[9];

extern uint8_t rig_reboot;
extern char rig_ip[16];
extern char rig_id[18];
extern uint8_t rig_link_step;
extern uint32_t rig_control_baud;
extern uint16_t rig_net_poll_failures,rig_net_read_failures;
extern uint8_t rig_net_uart_faults;
void RigInit(void);
void RigRequestBegin(void);
uint8_t RigFeed(const uint8_t *data,uint8_t count);
void RigDisconnect(void);
void RigTick(void);
uint8_t RigBusy(void);
uint8_t RigSchedule(uint8_t job);
uint8_t RigRecover(void);
uint8_t RigInstall(void);
uint8_t RigFirmwarePending(void);
uint8_t RigFirmwareInfo(uint32_t *size,uint32_t *offset,uint32_t *crc);
uint8_t RigFirmwareDone(void);
uint8_t RigSetWifi(const uint8_t *data,uint8_t length);
uint8_t *RigWorkspace(void);
uint16_t RigStatus(char *out,uint16_t capacity);
uint16_t RigDiagnosticsJson(char *out,uint16_t capacity);
void RigDiagnosticLine(const char *line);
uint32_t RigCrc(uint32_t crc,const uint8_t *data,uint16_t count);
/* Hardware adapter: offsets always refer to the existing fixed-size file. */
uint16_t RigFrames(void);
uint8_t RigRead(uint32_t offset,uint8_t *data);
uint8_t RigWrite(uint32_t offset,const uint8_t *data);
void RigReply(uint16_t status,const char *body);
void RigReplyBytes(uint16_t status,const uint8_t *body,uint16_t length);
uint8_t RigAtCapture(void);
uint8_t RigResumeServer(void);
uint16_t RigSpiJson(char *out,uint16_t capacity);
void RigProgress(const char *text,uint16_t current,uint16_t total);
void RigProgress_P(const char *text,uint16_t current,uint16_t total);
#endif
