Website-only Uzesweeper recovery status
======================================

uzenet-status-20261216.js is the browser overlay served by uzenet.us/try/.
It is NOT an SD-card runtime dependency. Deploy only uzesweeper.uze to SD.

Base: live uzenet-rejoin-20261215.js, SHA-256
 a03cdfb9574087e75cef92e2f4c6b6ceee14cf7dd58b04b34eb6567060397186
All existing game/Radio/Lichess/rejoin behavior is retained. The changes are:
- Identify Uzesweeper by its real START Room ID UZSWPR01.
- Count distinct successful settings exchanges before treating established-game
  EXCHANGE NOT_READY as temporary. Duplicate replies do not advance readiness.
- Show a restoring-connection message for that exact recoverable response;
  a subsequent successful RUN restores the connected banner.
- Ignore stale retry errors, and keep startup/other-game/terminal errors latched.
- Use plain ASCII punctuation in the active connected banner.

node tests/test_browser_status.js exercises the shipped observer with valid UART
framing/CRC, retry/duplicate/stale messages, startup, other games and terminal
failures. tests/test_public_browser.js additionally checks two real guest clients
and the actual visible recovery status against the public Room service.

This standalone snapshot matches uzenet-site/try/uzenet-status-20261216.js in
the server repository so the client source includes its repeatable status test.
