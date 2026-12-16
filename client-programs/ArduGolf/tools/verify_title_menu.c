#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "../data/ArduGolfTitleMenu.h"

static void verify_case(bool has_continue,
                        const ag_title_action *expected,
                        uint8_t expected_count)
{
    assert(ag_title_item_count_for(has_continue) == expected_count);

    uint8_t seen = 0u;
    for(uint8_t i = 0u; i < expected_count; ++i)
    {
        const ag_title_action action =
            ag_title_action_at_for(has_continue, i);
        assert(action == expected[i]);
        assert(action < AG_TITLE_ACTION_COUNT);
        const uint8_t mask = (uint8_t)(1u << (uint8_t)action);
        assert((seen & mask) == 0u);
        seen |= mask;
    }

    assert(ag_title_action_at_for(has_continue, expected_count) == AG_TITLE_HELP);
}

int main(void)
{
    static const ag_title_action no_continue[] =
    {
        AG_TITLE_PLAY,
        AG_TITLE_PRACTICE,
        AG_TITLE_SCORES,
        AG_TITLE_ONLINE,
        AG_TITLE_HELP,
    };
    static const ag_title_action with_continue[] =
    {
        AG_TITLE_PLAY,
        AG_TITLE_CONTINUE,
        AG_TITLE_PRACTICE,
        AG_TITLE_SCORES,
        AG_TITLE_ONLINE,
        AG_TITLE_HELP,
    };

    verify_case(false, no_continue,
                (uint8_t)(sizeof(no_continue) / sizeof(no_continue[0])));
    verify_case(true, with_continue,
                (uint8_t)(sizeof(with_continue) / sizeof(with_continue[0])));

    puts("PASS title menu mappings with and without Continue");
    return 0;
}
