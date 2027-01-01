# Reused contact data

The native-contact-cache project moves the 12-byte strike record from the
compositor row tail into bounds bytes 494..505. Active actor spans occupy
0..443; the two framebuffer projectile histories occupy 444..493. A static
assertion checks that the strike fits without overlapping those histories.
The SD loader borrows the whole sector between fights; no contact pointer
survives that transition. Rendering and interrupts do not use the strike tail.

Normal collision checks now preserve the caller's 20-byte timing rule in
row bytes 60..79. On contact, the same visit reuses that rule and strike rather
than reading them again. Extended contacts read their strike through the
scratch pointer instead of copying ten bytes onto the stack. Hit reaction is
captured before callbacks that can change the owner process. Both asset data
and persistent SRAM size remain unchanged; this trial saves 96 program bytes.

`check_contact_cache_avr.py` executes complete linked `ExtendedContacts`
visits against the verified stance-clock baseline. It includes normal and
rapid punches, air strikes, source-initialized rushes, every combo node,
paired captures, independent projectile contacts and bomb-child contacts.
It compares named mutable state, audio-call arguments, read addresses/order
and ABI. Only derived cache and documented transient scratch are excluded.
Exactly two normal contact rereads disappear. A deliberately corrupted
cached timing rule must change the checked gameplay result. SPI reads are
mocked and AudioHit is recorded, so real sound, IRQ, rendering and loading
behavior have separate emulator gates.

The old bicycle fixture reports a real voice cutoff on both the unchanged
stance-clock baseline and this trial. That is an open audio-routing bug,
not a successful validation result. Production readiness must not be inferred
from contact equivalence or the other passing regression gates. The program
also remains over the application flash limit.

The optional compiler-only relink borrowed immutable exported inputs. Those
links were removed after the byte comparison to prevent a later export from
writing through them. `build/relink-data-inputs.json` records how to restore
ordinary copies if needed. The canonical candidate and prior immutable proof
retain the actual data. No fresh asset export is claimed for this C-only change.

Final distribution must still be one fitting padded `.uze`, with its complete
asset payload concatenated through packrom `dependency=`. Split diagnostic
inputs are internal test material.
