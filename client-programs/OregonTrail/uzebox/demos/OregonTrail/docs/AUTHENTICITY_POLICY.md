# Oregon Trail port authenticity rule

For the game port, the original Apple II disks are the source of truth.

A game-facing asset, screen layout, text string, animation, rule, timing choice,
or behavior should be implemented only when it can be tied to at least one of:

- bytes extracted from the original `.dsk` images;
- decoded `.PCK`, `.IMA`, `.BIN`, `.SEQ`, or other original data;
- the original BASIC source recovered from the disks;
- disassembled machine-language routines loaded by the original program;
- behavior measured from the original while being used to confirm the above.

If a format or routine is not understood yet, it stays **unresolved**.  A
placeholder may be used only for an explicitly isolated engineering diagnostic
and must not be presented as original game content.

Derived Uzebox storage formats are allowed when they round-trip to the original
data or preserve the decoded pixels/semantics exactly.  Their generation tool
must document the disk source and transformation.

Current examples:

- `L0.PCK`-`L17.PCK`: disk-derived, decoded from the original DUN/PCK grammar.
- MECC proportional font: disk-derived from hidden runtime `$6BEB`.
- MECC boot/title: disk-derived from boot `$0A38`, loader `$0B97`, hidden title
  module `$7400`, and packed stream `$7623`.
- `ORSPRITE.IMA`: unresolved; the rejected noisy interpretation is not treated
  as game art.

## Mandatory exception tracking

`docs/AUTHENTICITY_BACKLOG.md` is the project-wide list of anything that is not
currently proven exact. Every future pass note must include an `Authenticity
exceptions` section and add/update backlog entries whenever a feature uses an
approximation, capture reconstruction, guessed timing/layout, Uzebox-specific
substitution, unresolved asset/routine, incomplete original mechanic, or
non-original random/math behavior.
