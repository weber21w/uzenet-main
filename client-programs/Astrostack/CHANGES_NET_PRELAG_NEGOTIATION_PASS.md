# Net prelag negotiation pass

- Bumped experimental netplay protocol to version 9.
- Removed the old requirement that both players manually select the same prelag value.
- Split netplay prelag into:
  - local menu preference
  - remote peer preference
  - locked gameplay prelag
- HELLO compatibility now checks protocol version, valid peer prelag, and input ring size.
- Host now chooses a deterministic locked prelag before START.
- Locked prelag is the highest of:
  - local selected prelag
  - peer selected prelag
  - recommended prelag from measured RTT
- START packets now include the locked gameplay prelag.
- Non-host applies the host-selected locked prelag before beginning the round.
- Remote input delay, mirror hash delay, late-input detection, recovery threshold, and quality gate now use the locked prelag once gameplay starts.
- NET TEST now shows local prelag, remote prelag, and the currently negotiated/locked prelag.
- Host-side syntax check passes for normal offline build and NETPLAY_EXPERIMENTAL=1 + UART=1 build.
