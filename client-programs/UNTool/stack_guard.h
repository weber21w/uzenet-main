#ifndef UNTOOL_STACK_GUARD_H
#define UNTOOL_STACK_GUARD_H
#include "uzebox.h"
#ifdef __AVR__
#include <avr/pgmspace.h>
#endif
/* Stack monitor shared by UN_TOOL and every bundled tool.
 *
 * At reset (.init3) the free RAM between static data and the top of RAM is
 * filled with a pattern. Each frame the vsync interrupt checks that the stack
 * pointer and the lowest STACK_GUARD_BYTES of that area are still clear. If
 * not, the stack has nearly run into program data: the monitor saves a record
 * to SPI RAM and resets before the overrun corrupts settings or video. The
 * next program to start shows the record (StackGuardStart).
 *
 * Before handing off to another tool, a program records how much stack it
 * actually used; DIAG's Device Summary lists every tool's highest peak.
 *
 * Records: bank 1, 0xD100-0xD17B (between the handoff marker and serial
 * capture state): a pending overrun, then one slot per tool.
 */
#define STACK_GUARD_BANK 1u
#define STACK_GUARD_ADDR 0xD100u
#define STACK_GUARD_BYTES 16u
#define STACK_GUARD_PAINT 0xC5u
enum { STACK_RECORD_NONE, STACK_RECORD_PEAK, STACK_RECORD_OVERRUN };
typedef struct {
    u8 kind,tool;
    u16 size,peak,sp; /* bytes free at start, bytes used, SP at overrun */
} StackRecord;
#ifdef __AVR__
#define STACK_GUARD_TOOLS 9u
/* Show any pending overrun report, then arm the per-frame check. */
void StackGuardStart(void);
/* Bytes between static data and the top of RAM: the stack's whole budget. */
u16 StackGuardSize(void);
/* Most stack this program has used since reset, from the painted area. */
u16 StackGuardPeak(void);
/* Record this program's peak in its slot (on tool handoff). */
void StackGuardSave(void);
/* A tool's slot: its highest recorded peak, or an overrun. 0 if none. */
u8 StackGuardRecord(u8 tool,StackRecord* record);
u8 StackGuardThisTool(void);
PGM_P StackGuardToolName_P(u8 tool);
/* Draw the per-tool table (one heading line, then one line per tool). */
void StackGuardTable(u8 x,u8 y);
#else
static inline void StackGuardStart(void){}
static inline void StackGuardSave(void){}
static inline void StackGuardTable(u8 x,u8 y){(void)x;(void)y;}
#endif
#endif
