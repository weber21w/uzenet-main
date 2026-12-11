#ifndef UZENET_RADIO_TEXT_EDIT_H
#define UZENET_RADIO_TEXT_EDIT_H

#include <stdint.h>

typedef enum {
    UR_EDIT_NONE = 0,
    UR_EDIT_LEFT,
    UR_EDIT_RIGHT,
    UR_EDIT_HOME,
    UR_EDIT_END,
    UR_EDIT_BACKSPACE,
    UR_EDIT_DELETE
} ur_edit_command_t;

uint8_t ur_text_insert(char *text, uint8_t capacity, uint8_t *length,
                       uint8_t *cursor, char value);
uint8_t ur_text_command(char *text, uint8_t capacity, uint8_t *length,
                        uint8_t *cursor, ur_edit_command_t command);

#endif
