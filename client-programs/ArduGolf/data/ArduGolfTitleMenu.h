#ifndef ARDUGOLF_TITLE_MENU_H
#define ARDUGOLF_TITLE_MENU_H

#include <stdbool.h>
#include <stdint.h>

typedef enum
{
    AG_TITLE_PLAY,
    AG_TITLE_CONTINUE,
    AG_TITLE_PRACTICE,
    AG_TITLE_SCORES,
    AG_TITLE_ONLINE,
    AG_TITLE_HELP,
    AG_TITLE_ACTION_COUNT,
} ag_title_action;

static inline uint8_t ag_title_item_count_for(bool has_continue)
{
    return has_continue ? 6u : 5u;
}

static inline ag_title_action ag_title_action_at_for(
    bool has_continue, uint8_t index)
{
    if(has_continue)
        return (index < AG_TITLE_ACTION_COUNT) ?
            (ag_title_action)index : AG_TITLE_HELP;

    switch(index)
    {
        case 0u: return AG_TITLE_PLAY;
        case 1u: return AG_TITLE_PRACTICE;
        case 2u: return AG_TITLE_SCORES;
        case 3u: return AG_TITLE_ONLINE;
        default: return AG_TITLE_HELP;
    }
}

#endif
