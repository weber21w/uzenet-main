#ifndef JOUST_LOCAL_SCORES_H
#define JOUST_LOCAL_SCORES_H
#include "joust7800_types.h"
#define JOUST_SCORE_ENTRIES 5u
#define JOUST_SCORE_ENTRY_BYTES 6u
/* Big-endian packed BCD in tens, then three native font codes (A..Z, digits, space). */
typedef struct { u8 score[3],initials[3]; } JoustLocalScore;
typedef char score_table_fits_one_block[(sizeof(JoustLocalScore)*5==30)?1:-1];
u8 *JoustLocalScores_Workspace(void);
u8 *JoustLocalScores_Load(void);
void JoustLocalScores_Save(void);
u8 JoustLocalScores_Insert(const u8 *score,u8 seat);
u8 JoustLocalScores_Record(u8 seats);
void JoustScoreNextInitials(void);
void JoustScoreEntryInput(u8 pressed);
#endif
