# Eight-bit controller bindings

The current local SFA2 build uses these physical controls on both controllers:

| Context | B | Y |
| --- | --- | --- |
| Offline combat (local test build) | Original fire button | Controller 1: final boss shortcut |
| Online combat | Original fire button | Original fire button |
| Mode menu | Confirm, also Start | Back |
| Connection error | Retry, also Start | Back |
| Connecting | No cancel action | Cancel |

Directions, Start and Select retain their behavior. Start+Select joins/leaves
UzeNet. The offline Y test shortcut starts a fresh solo boss fight; online B/Y
still produce the same action. The instant
decapitation shortcut has been removed, including its controls-screen entry.

The local kernel now clocks eight bits per controller. Each poll relatches
both pads and clears both unused high status bytes. A/X/shoulders are ignored.
The game does not use plug-detection metadata, so the old probe that needed the
end of a sixteen-bit packet is omitted. An absent pad still reads neutral.
Latch and explicit settling delays remain, with no interrupt masking.
The B+Y+Select+Start reset chord remains in the eight-bit input domain.

The generated SFA2 physical-input adapter maps B and Y to fire. This is an
explicit transform in `tools/prepare_sfa.py`; canonical `Barbarian.c` and the
original combat rules are preserved.

The following measurements describe the original eight-bit controller pass,
before removing the test shortcut. The B/Y action change was rebuilt without
rerunning tests at the user's request.

That pass used 61,332 flash bytes, leaving 108; static SRAM used 3,617 bytes. It saved
38 flash bytes and one SRAM byte against the preceding local sixteen-bit
assembly build. SPI reservations remain 130,441 bytes with 631 free.

Linked controller tests cover 8,330 cases against the previous reader, plus
64 consecutive partial-packet polls. They verify both low bytes, cleared high
bytes, eight complete clocks, reset, preserved registers and settling delays.
The aggregate polling cost falls from 5,302,009 to 2,690,414 cycles, about 49%.
Polling is a small part of frame time; this is not a whole-render gain.
All 65,536 physical words pass the generated B-only adapter oracle, including
Y-only input producing no attack. Sanitizer menu checks cover confirm, back,
cancel and retry in online and offline builds.

`build/pad8-summary.json` records the final-ROM native menus, physical Y
shortcut in both directions, audio/mixer, polling and two-console checks.
Physical controller timing has not been tested on hardware. Public build 20
retains the previous shortcut until the updated local ROM is published.
