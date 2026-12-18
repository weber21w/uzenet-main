#pragma once
/* Three contiguous 128-byte slots, owned by one ISR or with interrupts off.
 * Source packets are opaque v2 repeat/raw data, with even14..100 count prefixes.
 * Queue state is caller-owned. Slot bytes are never copied on publication. */
#define SPY_ROW_QUEUE_BASE 0
#define SPY_ROW_QUEUE_LENGTHS 2
#define SPY_ROW_QUEUE_HEAD 5
#define SPY_ROW_QUEUE_TAIL 6
#define SPY_ROW_QUEUE_READY 7
#define SPY_ROW_QUEUE_DISPLAY 8
#define SPY_ROW_QUEUE_BUSY 9
#define SPY_ROW_QUEUE_POINTER 10
#define SPY_ROW_QUEUE_REMAINING 12
#define SPY_ROW_QUEUE_BYTES 13
#define SPY_ROW_QUEUE_SLOTS 3
#define SPY_ROW_QUEUE_STORAGE 384
#define SPY_ROW_QUEUE_NONE 255
#define SPY_ROW_QUEUE_OK 0
#define SPY_ROW_QUEUE_EMPTY 1
#define SPY_ROW_QUEUE_FULL 2
#define SPY_ROW_QUEUE_ACTIVE 3
#define SPY_ROW_QUEUE_PENDING 4
#define SPY_ROW_QUEUE_FAULT 5
#define SPY_ROW_QUEUE_IDLE 6
