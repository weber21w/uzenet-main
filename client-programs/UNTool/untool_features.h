#ifndef UNTOOL_FEATURES_H
#define UNTOOL_FEATURES_H
/* Optional LAN terminal is retained for explicit development builds.
 * ESP firmware independently requires CONFIG_UN_LAN_TERMINAL. */
#ifndef UNTOOL_LAN_TERMINAL
#define UNTOOL_LAN_TERMINAL 0
#endif
#if UNTOOL_LAN_TERMINAL != 0 && UNTOOL_LAN_TERMINAL != 1
#error UNTOOL_LAN_TERMINAL must be 0 or 1
#endif
#endif
