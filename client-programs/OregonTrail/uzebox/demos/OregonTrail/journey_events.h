#pragma once
#include "party_state.h"

enum {
    OT_EVENT_SNOW, OT_EVENT_SNAKEBITE, OT_EVENT_ILLNESS, OT_EVENT_DEATH,
    OT_EVENT_FOOD, OT_EVENT_THUNDER, OT_EVENT_BLIZZARD, OT_EVENT_FOG,
    OT_EVENT_HAIL, OT_EVENT_REPAIR, OT_EVENT_REPAIRED, OT_EVENT_REPLACED,
    OT_EVENT_NO_SPARE, OT_EVENT_INJURY, OT_EVENT_OX_INJURED, OT_EVENT_OX_DIED,
    OT_EVENT_LOSE_TRAIL, OT_EVENT_WRONG_TRAIL, OT_EVENT_ROUGH,
    OT_EVENT_IMPASSABLE, OT_EVENT_FRUIT, OT_EVENT_FIRE, OT_EVENT_LOST,
    OT_EVENT_OX_WANDER, OT_EVENT_ABANDONED, OT_EVENT_THIEF,
    OT_EVENT_BAD_WATER, OT_EVENT_LITTLE_WATER, OT_EVENT_GRASS, OT_EVENT_NO_OXEN,
    OT_EVENT_GRAVE
};

/* Only REPAIR asks a question: return nonzero to attempt repair. Other calls
 * acknowledge a notice. subject is a member or inventory index; value is a
 * delay or illness index. losses contains the seven inventory deltas. */
typedef uint8_t (*OregonEventNotice)(uint8_t kind,uint8_t subject,uint8_t value,
                                   const uint16_t *losses);
/* TOMB.LIB 50000/50005, after the original death notice is acknowledged. */
void OregonJourneyRemoveMember(OregonPartyState *party,uint8_t member);
void OregonJourneyBeginLeg(OregonPartyState *party);
/* Scan all fifteen RE entries in original order, including zero probabilities.
 * Delayed days run immediately without recursively selecting events. Return HR
 * for the outer travel day's physiology update. */
uint8_t OregonJourneyEvents(OregonPartyState *party,OregonEventNotice notice);

void OregonJourneyIllness(OregonPartyState *party,OregonEventNotice notice);
void OregonJourneySetNotice(OregonEventNotice notice);
void OregonJourneyMedical(OregonPartyState *party);

void OregonJourneyFinishDrowning(OregonPartyState *party);

#define OREGON_NOTICE_RETURN 128u
/* B is stored as inventory index+1:1 oxen,4 wheel,5 axle,6 tongue. */
uint8_t OregonJourneyCanTravel(OregonPartyState *party);
void OregonJourneyResolveBlock(OregonPartyState *party);

/* Exact stored RE(0..14) values, frozen before each outer event scan. */
void OregonJourneyProbabilities(OregonPartyState *party,uint8_t out[15][5]);
/* Original INT(RND(1)*(whole+half/2)+1), including its intermediate round. */
uint16_t OregonJourneyRandomAmount(OregonPartyState *party,uint16_t whole,uint8_t half);
