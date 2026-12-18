#pragma once
#include <stdint.h>
#include "input/uos_input.h"

#define UOS_VM_REGS              8u
#define UOS_VM_CODE_PAGE       128u
#define UOS_VM_CODE_GUARD        8u
#define UOS_VM_CODE_CACHE_BYTES (UOS_VM_CODE_PAGE+UOS_VM_CODE_GUARD)
#define UOS_VM_FAST_LOCAL_BYTES 24u
#define UOS_VM_DRAW_BYTES       64u
#define UOS_VM_CALL_DEPTH        4u
#define UOS_VM_LOOP_DEPTH        3u
#define UOS_VM_MSG_DEPTH         4u
#define UOS_VM_TASK_SRAM_MAX   160u

#define UOS_VM_APP_BANK          0u
#define UOS_VM_CALC_ADDR    0x5000u
#define UOS_VM_CALC_STORE_BYTES 256u
#define UOS_VM_MINES_ADDR   0x5200u
#define UOS_VM_MINES_STORE_BYTES 512u
#define UOS_VM_2048_ADDR    0x5400u
#define UOS_VM_2048_STORE_BYTES 256u

enum {
    UOS_VM_READY=0,
    UOS_VM_WAIT_CODE=1,
    UOS_VM_WAIT_MSG=2,
    UOS_VM_HALTED=3
};

typedef struct __attribute__((packed)) {
    uint16_t body_pc;
    uint8_t reg;
    uint8_t limit;
    uint8_t step;
} UosVmLoop;

typedef struct __attribute__((packed)) {
    uint8_t type;
    uint16_t data;
} UosVmMessage;

typedef struct __attribute__((packed)) UosVmTask {
    uint16_t v[UOS_VM_REGS];
    uint16_t pc;
    uint16_t program_size;
    uint16_t program_addr;
    uint8_t program_bank;
    uint8_t state;
    uint8_t id;
    uint8_t draw_len;
    uint8_t call_depth;
    uint8_t loop_depth;
    uint16_t call_stack[UOS_VM_CALL_DEPTH];
    UosVmLoop loop_stack[UOS_VM_LOOP_DEPTH];
    uint8_t locals[UOS_VM_FAST_LOCAL_BYTES];
    uint8_t draw[UOS_VM_DRAW_BYTES];
    UosVmMessage messages[UOS_VM_MSG_DEPTH];
    uint8_t msg_head;
    uint8_t msg_tail;
    uint8_t msg_count;
} UosVmTask;

typedef char UosVmTaskMustFit[(sizeof(UosVmTask)<=UOS_VM_TASK_SRAM_MAX)?1:-1];

typedef struct {
    uint16_t last_slice_ops;
    uint16_t max_slice_ops;
    uint16_t cache_refills;
    uint16_t cache_waits;
    uint16_t native_calls;
    uint16_t draw_submits;
    uint16_t messages_posted;
    uint16_t message_waits;
} UosVmStats;

void UosVmInstallApps(void);
uint16_t UosVmCalculatorCodeSize(void);
uint16_t UosVmMinesCodeSize(void);
uint16_t UosVm2048CodeSize(void);
void UosVmInit(void);
void UosVmInitTask(UosVmTask *t,uint8_t id,uint8_t bank,uint16_t addr,uint16_t size);
void UosVmSetInput(const UosPointerInput *input);
uint8_t UosVmPostMessage(UosVmTask *t,uint8_t type,uint16_t data);
uint8_t UosVmRunnable(const UosVmTask *t);
uint16_t UosVmRunSlice(UosVmTask *t);
const UosVmStats *UosVmGetStats(void);
uint16_t UosVmTaskBytes(void);
