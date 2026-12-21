/* Frozen build 9 transition dispatch, for differential regression only. */
static void start_room2(void) {
    start_route_room(ROOM_HEART_TUNNEL,
                     ROOM2_PLAYER_START_X, ROOM2_PLAYER_START_Y);
}

static void start_room3(void) {
    start_route_room(ROOM_ZIGZAG,
                     ROOM3_PLAYER_START_X, ROOM3_PLAYER_START_Y);
}

static void start_room4(void) {
    start_route_room(ROOM_BALL_TUTORIAL,
                     ROOM4_PLAYER_START_X, ROOM4_PLAYER_START_Y);
}

static void start_room5(void) {
    start_route_room(ROOM_ENEMY_TUTORIAL,
                     ROOM5_PLAYER_START_X, ROOM5_PLAYER_START_Y);
}

static void start_room6(void) {
    start_route_room(ROOM_THROW_TUTORIAL,
                     ROOM6_PLAYER_START_X, ROOM6_PLAYER_START_Y);
}

static void start_room7(void) {
    room7_destroyed_doors = 0;
    start_route_room(ROOM_FIRST_DOORS,
                     ROOM7_PLAYER_START_X, ROOM7_PLAYER_START_Y);
}

static void start_room8(void) {
    player_health = PLAYER_MAX_HEALTH;
    start_route_room(ROOM_FIRST_HEART,
                     ROOM8_PLAYER_START_X, ROOM8_PLAYER_START_Y);
}

static void start_room9(void) {
    start_route_room(ROOM_CABBAGE_TUTORIAL, 0, 2);
}
static void start_room10(void) {
    if (ROOM10_ENABLED) start_route_room(ROOM_CABBAGE_PUZZLE,0,3);
}
static void start_room11(void) {
    if (ROOM11_ENABLED) start_route_room(ROOM_HEART_GROVE,6,8);
}

static void start_room14(void) {
    if (ROOM14_ENABLED) start_route_room(ROOM_BONUS_ENTRANCE,4,8);
}

static void start_room13(void) {
    if (ROOM13_ENABLED) start_route_room(ROOM_SURRENDER_GROVE,1,8);
}

static void start_room12(void) {
    if (ROOM12_ENABLED) start_route_room(ROOM_RECOVERY_GROVE,9,5);
}

static void begin_move(uint16_t pad) {
    int8_t dx = 0;
    int8_t dy = 0;
    uint8_t next_x;
    uint8_t next_y;
    uint8_t ball_index;

    if (pad & BTN_LEFT) dx = -1;
    else if (pad & BTN_RIGHT) dx = 1;
    else if (pad & BTN_UP) dy = -1;
    else if (pad & BTN_DOWN) dy = 1;
    else return;

    /* B grabs in the last attempted direction, including vertical grabs. */
    facing_y = dy;
    if (dx) facing = dx;

    if (!underground && current_room == ROOM_CABBAGE_TUTORIAL &&
            player_cell_x == 0 && player_cell_y == 2 && dx < 0) {
        player_health = PLAYER_MAX_HEALTH;
        start_route_room(ROOM_FIRST_HEART, 9, 2);
        return;
    }
    if (ROOM10_ENABLED && !underground && current_room == ROOM_CABBAGE_PUZZLE &&
            player_cell_x==0 && player_cell_y==3 && dx<0) {
        start_route_room(ROOM_CABBAGE_TUTORIAL,9,3);
        return;
    }
    if (ROOM11_ENABLED && !underground && current_room==ROOM_HEART_GROVE &&
            player_cell_x==6 && player_cell_y==8 && dy>0) {
        start_route_room(ROOM_CABBAGE_PUZZLE,6,0);return;
    }
    if (ROOM12_ENABLED && !underground && current_room==ROOM_RECOVERY_GROVE && player_cell_x==9 && player_cell_y==5 && dx>0) {
        start_route_room(ROOM_HEART_GROVE,0,5);return;
    }

    if (ROOM13_ENABLED && !underground && current_room==ROOM_SURRENDER_GROVE && player_cell_x==1 && player_cell_y==8 && dy>0) {
        start_route_room(ROOM_RECOVERY_GROVE,1,0);return;
    }
    if (ROOM14_ENABLED && !underground && current_room==ROOM_BONUS_ENTRANCE && player_cell_x==4 && player_cell_y==8 && dy>0) {
        start_route_room(ROOM_SURRENDER_GROVE,4,0);return;
    }
    if(ROOM15_ENABLED && !underground) {
        if(current_room==ROOM_SURRENDER_GROVE && player_cell_x==9 && player_cell_y==6 && dx>0) {
            start_route_room(ROOM_BOSS_APPROACH,0,6);return;
        }
        if(current_room==ROOM_BOSS_APPROACH && player_cell_x==0 && player_cell_y==6 && dx<0) {
            start_route_room(ROOM_SURRENDER_GROVE,9,6);return;
        }
    }
    if (!underground && room_exit_cell(player_cell_x, player_cell_y)) {
        if (ROOM14_ENABLED && current_room==ROOM_SURRENDER_GROVE && dy<0) {start_room14();return;}
        if (ROOM13_ENABLED && current_room==ROOM_RECOVERY_GROVE && dy<0) {start_room13();return;}
        if (ROOM12_ENABLED && current_room==ROOM_HEART_GROVE && dx<0) {start_room12();return;}
        if (ROOM11_ENABLED && dy<0 && current_room==ROOM_CABBAGE_PUZZLE) {
            start_room11();return;
        }
        if (ROOM10_ENABLED && dx>0 && current_room==ROOM_CABBAGE_TUTORIAL) {
            start_room10();return;
        }
        if (dx > 0 && current_room == ROOM_FIRST_HEART) {
            start_room9();
            return;
        }
        if (dy < 0 && current_room == ROOM_FIRST) {
            start_room2();
            return;
        }
        if (dy < 0 && current_room == ROOM_HEART_TUNNEL) {
            start_room3();
            return;
        }
        if (dy < 0 && current_room == ROOM_ZIGZAG) {
            start_room4();
            return;
        }
        if (dx > 0 && current_room == ROOM_BALL_TUTORIAL) {
            start_room5();
            return;
        }
        if (dy > 0 && current_room == ROOM_ENEMY_TUTORIAL) {
            start_room6();
            return;
        }
        if (dy > 0 && current_room == ROOM_THROW_TUTORIAL) {
            start_room7();
            return;
        }
        if (dy > 0 && current_room == ROOM_FIRST_DOORS) {
            start_room8();
            return;
        }
    }

}
