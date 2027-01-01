# Native CPU rapid punches

The development project `build/forming-lab/demos/native-ai-rapid` binds
MKDRONE's `d_rapid_lo`, `d_rapid_hi` and `drone_rfp` to the existing combat,
collision, reaction and picture paths. It adds four bytes of process state.
It reuses all punch images and directories; the asset payload is unchanged
from the renderer-history checkpoint. The default/public Build5 is separate.

Each startup displays three pictures for three fields each. The strike check
runs on field 9, against the final startup picture. A successful or blocked
contact sleeps two fields before starting the other hand. A miss immediately
retracts. The seventh contact also retracts immediately. Odd-numbered hands
have two retraction pictures at three fields each; even-numbered hands have
one. An uninterrupted seven-contact sequence checks on fields
9, 20, 31, 42, 53, 64, 75 and returns on field 81. A first miss returns on field 15;
a second-hand miss returns on field 23.

CPU low punches use STRKTBL3 on both hands. The human LP loop's alternate
hand uses STRKTBL2; sharing that human selection rule would be incorrect.
The CPU process calls `init_special`, disables ordinary buttons, prevents
blocking, grounds integer Y while retaining its fraction, faces its opponent,
and preserves M_NOFLIP. It does not run the human punch-repeat window or
human startup voice code. Incoming reactions replace the CPU process.

`source_cpu_rapid.py` walks the supplied eight MK3 animation heaps from the
actual cursors, including jumps between hands. It checks the part boundaries,
picture counts and absence of additional script commands. The supplied MK3
executable corroborates the wrapper arguments and shared process calls;
it is not a substitute for missing UMK3 data or an original-hardware oracle.

`test_source_cpu_rapid.py` compiles the extracted original `drone_rfp` and
`mframew` bodies. Host glue executes END/JUMP/picture commands from the raw
heaps and expands each process sleep into field pictures. It compares 2,048
contact-mask traces against the portable state machine and existing human
punch image rows. It also checks every reused bank image against its raw
heap picture ID. The host glue does not reproduce the full original scheduler,
strike routine, audio or renderer.

The linked-game fixtures separately test per-field pictures, actual misses,
hits, blocked contacts, retraction, source-derived attack boxes on both hands,
incoming reactions, and ordinary-attack redirects. Repeated stationary targets
are explicitly injected to isolate the leaf timing. These cases do not prove
natural seven-hit combos or complete CPU matches. Human punch regression
checks retain the existing cursor, input-window and interruption behavior.

The leaf's return currently preserves its final picture and records explicit
unsupported entry 19, `UMK3_AI_REACTION_EXIT`. The full `drone_entry` dispatcher,
defense/beware paths, other missing CPU leaves and shared RNG ordering still
need implementation. This diagnostic program also exceeds the 61440-byte
application limit; it is not a distributable ROM or a gameplay-parity release.
Release packaging remains one padded `.uze` with concatenated data through
packrom `dependency=`.

The follow-on native-ai-entry checkpoint binds ordered entry dispatch for
proved action classes and the six-field short-posture recovery. Its scope,
source evidence and remaining entry work are in [CPU_ENTRY.md](CPU_ENTRY.md).

```sh
UMK3_CPU_RNG_SANITIZE=1 python3 -m unittest discover -s tools -p test_source_cpu_rapid.py -v
```
