# Net no-version pass

- Removed explicit netplay protocol versioning from the experimental network layer.
- Removed `NETPLAY_PROTOCOL_VERSION` and the `protocol_ok` session field.
- Simplified HELLO packets to carry only:
  - automatic/recommended prelag
  - local nonce
- Simplified PING/PONG packets by removing the protocol byte.
- Session id is now derived from peer nonces and round id only.
- Removed `BADNET`/`BD` protocol-mismatch UI states.
- `NET TEST` now shows session status instead of protocol compatibility.
- Startup/readiness checks now require link + session id, not version agreement.
- Kept session-id tagging for gameplay packets so stale packets are still rejected.
- Host-side syntax check passes for normal offline build.
- Host-side syntax check passes for `-DNETPLAY_EXPERIMENTAL=1 -DUART=1`.
