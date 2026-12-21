# Iteration 79 status

Graphics work remains intentionally paused. This pass continues non-graphics semantic cleanup around the event-scheduler routine used by wave transitions, lava/bridge/platform sequences, player-death explosion timers, and end-of-wave delays.

## Implemented

- Added public/testable ES scheduler helpers:
  - `GetESSchedulerStartSlot()`
  - `GetCancelledESRoutineIndex()`
  - `ESRoutineIndexIsDelayed()`
  - `EncodeESNextRoutineDelayIndex()`
  - `EncodeESThisRoutineDelayIndex()`
  - `DecodeESDelayedRoutineIndex()`
  - `StepESRoutineTimer()`
  - `ESDelayTimerExpired()`

- Updated the internal ES scheduler helpers to consume the named semantics:
  - cancellation now writes the named cancelled routine index
  - next-routine scheduling writes the original ones-complement delayed index
  - same-routine rescheduling writes the original `(index - 1) ^ $FF` delayed index
  - timer processing now uses the named step/expired/decode helpers
  - the scheduler loop starts from the named highest slot `$11`

## Preserved semantics

- ES slot scan order remains `$11` down to `$00`.
- Every scheduler tick still increments `IncrementingRandSeed` once.
- Routine index `$00` is idle/cancelled.
- High-bit routine indexes are delayed entries, not active jump-table calls.
- `ScheduleNextESRoutine` preserves the original `index ^ $FF` encoding.
- `ScheduleThisRoutineAgainAfterDelay` preserves the original `(index - 1) ^ $FF` encoding.
- A delayed routine with timer `1` decrements to `0`, then activates as `(delayed ^ $FF) + 1`.
- A delayed routine with timer above `1` remains delayed.
- Unknown active routine indexes still cancel the slot.

## Regression coverage

- Verifies the helper encode/decode rules for next-routine and same-routine delays.
- Verifies timer step/wrap/expiration semantics.
- Verifies active routine `$10` schedules the next delayed routine with delay `$46`.
- Verifies delayed routine countdown and activation over two scheduler ticks.
- Verifies unknown active routine cancellation.
- Verifies the scheduler increments the random seed.

## Validation

- `make test` passed.
- `make uzebox-port-check` passed.
- `make uzebox-port-check UZEBOX_USE_MODE24_RLE=1` passed.
- `make uzebox-port-check` passed again after the RLE check.
- No-frame-stream compile guard passed with `-DJOUST_VM3LIKE_ENABLE_FRAME_SPAN_STREAM=0`.
- `default/Makefile` AVR dry-run checked with `make -n`.
