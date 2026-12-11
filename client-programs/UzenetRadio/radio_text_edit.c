#include "radio_text_edit.h"
#include <string.h>

uint8_t ur_text_insert(char *text, uint8_t capacity, uint8_t *length,
                       uint8_t *cursor, char value)
{
    if(!text || !length || !cursor || capacity < 2u ||
       *length >= (uint8_t)(capacity - 1u) || *cursor > *length)
        return 0u;
    memmove(text + *cursor + 1u, text + *cursor,
            (size_t)(*length - *cursor + 1u));
    text[*cursor] = value;
    ++*cursor;
    ++*length;
    return 1u;
}

uint8_t ur_text_command(char *text, uint8_t capacity, uint8_t *length,
                        uint8_t *cursor, ur_edit_command_t command)
{
    (void)capacity;
    if(!text || !length || !cursor || *cursor > *length) return 0u;
    switch(command){
    case UR_EDIT_LEFT:
        if(*cursor){ --*cursor; return 1u; }
        break;
    case UR_EDIT_RIGHT:
        if(*cursor < *length){ ++*cursor; return 1u; }
        break;
    case UR_EDIT_HOME:
        if(*cursor){ *cursor = 0u; return 1u; }
        break;
    case UR_EDIT_END:
        if(*cursor != *length){ *cursor = *length; return 1u; }
        break;
    case UR_EDIT_BACKSPACE:
        if(*cursor){
            memmove(text + *cursor - 1u, text + *cursor,
                    (size_t)(*length - *cursor + 1u));
            --*cursor;
            --*length;
            return 1u;
        }
        break;
    case UR_EDIT_DELETE:
        if(*cursor < *length){
            memmove(text + *cursor, text + *cursor + 1u,
                    (size_t)(*length - *cursor));
            --*length;
            return 1u;
        }
        break;
    default:
        break;
    }
    return 0u;
}
