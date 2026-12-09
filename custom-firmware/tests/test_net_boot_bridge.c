/* Run the complete existing relay/AT/game adapter regression with BL6 enabled.
 * This checks coexistence in the same compiled bridge, in addition to the
 * boot-session-specific test_boot_bridge suite. */
#define CONFIG_UN_BOOT_STREAM 1
#include "test_net_bridge.c"
