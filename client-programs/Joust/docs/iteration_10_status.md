# Iteration 10 status

Focus: HUD/message timers and score popup lifecycle.

Implemented:

- Moved HUD/message handling out of the generic platform stub.
- Added exact HUD score digit conversion into `HudDisplayStringBuffer`.
- Added player life icon rendering into the HUD buffer.
- Added four-line message scheduling using `MessageLineNumber` and `MessageDisplayTime`.
- Added all 19 original 16-byte game message strings.
- Added message timer processing and buffer clearing behavior.
- Added wave-number digit injection for the "WAVE" message.
- Replaced simplified score popup creation with the original coordinate/zone/x-clamp logic.
- Added score popup active-timer aging and optional display-list object emission when DL pointers are initialized.

Still stubbed/incomplete:

- Display list pointer initialization and the full render-list-to-MARIA-DL path are still skeletal.
- Menu/title/HSC text rendering remains outside this gameplay-focused port.
- Sound is still only scheduled by index.
