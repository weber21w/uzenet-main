# Net auto-prelag pass

- Bumped experimental netplay protocol to version 10.
- Removed the player-facing PRELAG menu item.
- Uzenet menu now exposes only START PLAY, NET TEST, and BACK.
- Netplay now starts from automatic ping/pong RTT probing instead of a manual prelag selection.
- HELLO packets now advertise the current automatic/recommended prelag value.
- Peers no longer need to manually match prelag settings.
- Host locks an initial gameplay prelag from measured/recommended values before START.
- During gameplay, RTT pings continue so the effective prelag can adjust automatically.
- Runtime prelag increases when late input, peer-late reports, outstanding pings, or bad quality indicate the link is falling behind.
- Runtime prelag can slowly decrease after stable play when the measured recommendation stays lower.
- Prelag changes clear mirror-hash history to avoid false desync warnings during delay changes.
- NET TEST now shows recommended, remote-advertised, and currently active prelag values.
- Makefile experimental netplay line no longer exposes NETPLAY_DEFAULT_PRELAG_FRAMES as a player/test setting.
