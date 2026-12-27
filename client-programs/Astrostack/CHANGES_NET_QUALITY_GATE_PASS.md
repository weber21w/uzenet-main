# Net quality gate pass

- Bumped experimental netplay protocol to version 7.
- Added shared link-quality probing before net rounds start.
- Netplay now sends diagnostic ping/pong probes while both players are waiting at the ready screen.
- A net round now starts only after both players are ready and the link has enough successful RTT samples.
- High average RTT, repeated missed pings, or too many bad packets block the synchronized START.
- Bursty worst-case RTT shows a warning quality state, but does not block play by itself.
- Added `PROBE]` and `LAGBAD` waiting messages so the user can see why netplay has not started.
- Added compact HUD states:
	- `QP` = probing link quality
	- `QX` = link quality too poor to start
- Improved NET TEST screen with quality state plus average/best RTT.
- Host-side syntax check passes for normal offline build and `-DNETPLAY_EXPERIMENTAL=1 -DUART=1`.
