# Uzebox packaging

Always distribute a single padded `.uze` containing its concatenated asset/data
payload, using packrom's `dependency=` support. Never require separate runtime
data files on the SD card. Intermediate build files are fine; deployment and
final download instructions must require only the `.uze`.

# Flash write boundaries

Repeatable gameplay, including hunting, rest, trading, information screens and
ordinary menu/back actions, must remain resident and must not reflash the MCU.
Do not move these actions into chainloaded programs to solve a ROM-size problem.
Move data/text into the existing appended payload or use genuinely infrequent
chapter/endgame boundaries instead. Startup, terminal story events and invalid-
startup recovery may load a program; ordinary Back/Escape must not reload the
title. Do not add hunting cooldowns as a substitute for resident execution.

# Gameplay accuracy priority

Prioritize 1:1 original gameplay rules, RNG consumption/state, inventory,
losses, scoring and input semantics. Claims of logical parity require evidence;
matching presentation checkpoints does not establish all gameplay rules.

Leave raft presentation timing at the current best effort. Do not spend further
passes tuning fractional-field raft delays or redesigning rendering solely for
closer timing. Revisit timing only for a demonstrated gameplay/input defect or
an explicit new user request. Keep presentation/timing exceptions documented
separately from unverified or incorrect gameplay rules.

# Accepted hunting timing adaptation

The original hunt draws without VSync synchronization. Hunting's partial-raster
drawing and variable instruction-paced cadence may remain an approximation, as
accepted by the user. Keep gameplay rules, logical input semantics, RNG, ammo,
meat and inventory comparisons separate from display-field timing and seed-clock
phase. Do not redesign rendering solely to match subfield hunting timing.
Revisit timing for a demonstrated gameplay/input defect or explicit user request.
