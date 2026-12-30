# UzeDuke Pass 51

Pass 51 keeps the fast sector renderer and targets the remaining angle-dependent ordering errors around closed inner-loop geometry such as the iconic E1L1 crate and dumpster/fire structure.

## Inner-loop ordering

The host converter now emits a one-bit-per-wall `build_inner_wall` table. Only opposite-winding hole/island loops in multi-loop Build sectors are marked. E1L1 contains 178 such compact walls; the table costs 233 bytes of flash and no SRAM.

Normal walls retain the Pass 37/38 nearest-endpoint depth key. Marked inner-loop walls instead use average endpoint/view depth. A rectangular obstacle's side edge shares its nearest corner with the true near face, so nearest-endpoint sorting can tie/reverse those walls as the camera rotates. Midpoint ordering gives the intended near face -> sides -> far face ordering without restoring a general sort, BSP, branch-local aperture, extra transforms, or extra SRAM.

The known hardware trouble cases are explicitly validated: sector 182's crate loop and sector 185's dumpster loop are marked as inner geometry.

## Door interaction

Build door USE points retain the normal 96-world-unit facing requirement, but within 48 units a door may be activated regardless of exact view-facing. This is intended for E1L1's very thin native lotag-20 door slabs, particularly the theater service/back door, whose centroid can be awkward relative to the collision capsule.

Door movement remains the same simplified vertical Doom-style ceiling motion. No swing-door behavior was restored.

## Validation

`tools/check_pass51.py --grp DUKE3D.GRP` verifies deterministic E1L1 regeneration, the crate/dumpster inner-loop marks, source integration, and the strict Duke/Doom host compile matrix with bots both disabled and enabled.
