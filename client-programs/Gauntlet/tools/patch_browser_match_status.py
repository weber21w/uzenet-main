"""Patch the existing browser UART observer with accurate Gauntlet match status.

Input is the reviewed live script, not a replacement network transport. Other
games retain their existing status behavior. Fails if its expected source moved.
"""
import argparse
from pathlib import Path


def patch(source):
    def replace(old, new, count=1):
        nonlocal source
        assert source.count(old) == count, ('browser source changed', old)
        source = source.replace(old, new)

    replace("  let lastError = '', waitingSince = 0, waitingOp = 0;",
            "  let lastError = '', waitingSince = 0, waitingOp = 0;\n"
            "  let gauntlet = false, matchActive = false, waitingTag = -1, inputWaitingSince = 0;")
    replace("              waitingOp = frame[2];\n              if (waitingOp === 1) lastError = '';",
            """              waitingOp = frame[2]; waitingTag = frame[1];
              if (waitingOp === 1) {
                lastError = ''; matchActive = false; inputWaitingSince = 0;
                gauntlet = String.fromCharCode(...frame.slice(3,11)) === 'GAUNTLET';
              }
              if (gauntlet && !matchActive && !lastError && (waitingOp === 1 || waitingOp === 28 || (waitingOp === 26 && frame.length === 4)))
                status.textContent = 'UzeNet: connecting to the game service...';""")
    replace("            } else if (receive && frame[0] === 0xb1) {",
            "            } else if (receive && frame[0] === 0xb1 && (!gauntlet || frame[1] === waitingTag)) {")
    replace("              } else if (!lastError && frame[2] & 0x80) {",
            """              } else if (!lastError && gauntlet) {
                const result = frame[2] & ~0x40; // OOB availability is independent.
                if (waitingOp === 3) {
                  if (result === 0 && !inputWaitingSince) inputWaitingSince = Date.now();
                  else if (result === 0x80) {
                    inputWaitingSince = 0;
                    if (matchActive)
                      status.textContent = 'UzeNet: two-player match connected. Keep both game tabs visible.';
                  }
                }
                if (result === 8 && waitingOp === 3) {
                  matchActive = false; inputWaitingSince = 0;
                  status.textContent = 'UzeNet: player found. Synchronizing the game...';
                } else if (result === 0x80) {
                  if (waitingOp === 2 && frame.length === 11) {
                    status.textContent = frame[4] === 3 ?
                      'UzeNet: player found. Synchronizing the game...' :
                      'UzeNet: waiting for another player. Both players need the same ROM build.';
                  } else if (waitingOp === 22) {
                    matchActive = true;
                    status.textContent = 'UzeNet: two-player match connected. Keep both game tabs visible.';
                  } else if (waitingOp === 1 && frame.length === 11) {
                    // Deferred START can return the MATCH payload directly.
                    status.textContent = frame[4] === 3 ?
                      'UzeNet: player found. Synchronizing the game...' :
                      'UzeNet: waiting for another player. Both players need the same ROM build.';
                  }
                }
              } else if (!lastError && frame[2] & 0x80) {""")
    replace('    watchTx = observer(false); watchRx = observer(true);',
            '    matchActive = false; waitingTag = -1; inputWaitingSince = 0;\n    watchTx = observer(false); watchRx = observer(true);', 2)
    replace('    if (connected && !lastError && waitingSince && Date.now()-waitingSince > 10000)',
            """    if (connected && !lastError && gauntlet && matchActive && inputWaitingSince && Date.now()-inputWaitingSince > 10000)
      status.textContent = 'UzeNet: waiting for player input. Keep both game tabs visible and check the other connection.';
    else if (connected && !lastError && waitingSince && Date.now()-waitingSince > 10000)""")
    replace("    stud = event?.detail?.roomRomId === 'FN5STUD1';",
            "    gauntlet = event?.detail?.roomRomId === 'GAUNTLET';\n    stud = event?.detail?.roomRomId === 'FN5STUD1';")
    replace(" radio = false; stud = false; farkle = false; holdem = false; connectFour = false; reversi = false; fujinet = false;",
            " gauntlet = false; radio = false; stud = false; farkle = false; holdem = false; connectFour = false; reversi = false; fujinet = false;")
    replace("      stud = identity.includes('UZROMID1FN5STUD1');",
            "      gauntlet = identity.includes('UZROMID1GAUNTLET') || identity.slice(14,46).split('\\0')[0] === 'Gauntlet';\n      stud = identity.includes('UZROMID1FN5STUD1');")
    return source


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('source', type=Path)
    p.add_argument('output', type=Path)
    a = p.parse_args()
    a.output.write_text(patch(a.source.read_text()))


if __name__ == '__main__':
    main()
