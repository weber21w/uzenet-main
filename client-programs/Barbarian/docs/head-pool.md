# Build 11: head pools and offline test shortcut

The throne scene also uses the user's seated Marianna from
`resources/misc/80p-gfx.zip` (`80-bg-throne.png`). A reference copy and narrow
color/row matte preserve the figure without copying old stairs or brickwork.
It is scaled into the existing scene before the 240-to-160 camera transform.
Only the outer pillar slivers are cleaned to remove the bright snake coils;
unrelated scene pixels, the camera, sprite scale and gameplay are unchanged.
The balcony uses the complete custom `bg-arena.png`, cropping its palette
swatches and scaling the composition to 160x128 with nearest-neighbor samples.
The boss-fight variant removes the background Drax, keeping Marianna and the
same architecture. The fixed background palette still applies; no new
sprites, SPI region or frame-time work is added.

Controller 1's BTN_SL (left shoulder) instantly enters enemy B's original
decapitation state. Facing selects state 80 or 81. The head flight, body
collapse, sound and gnome continue through the original logic. Dead enemies
are excluded, so holding SL cannot restart the animation. Release it before
the next battle. UzeNet consumes its own simulation path and always returns
one while connected; the shortcut is only in the offline tick path.

At the head's first resting contact (`ySPRt == 171` after the original display
coordinate adjustment), a four-row rounded pool is stamped into the clean
background. It is at most ten pixels wide, smaller than the body's pool.
The first visible resting position is retained when the gnome kicks the head
away. The floor backup and body deposits rebuild it after a trail rewind;
rewinding before contact removes it. A new battle or background clears it.
Offscreen heads do not deposit a pool at an unrelated wrapped coordinate.

The neck trail already follows the displayed body orientation: +9 pixels
from the unmirrored cell anchor, +17 from the mirrored anchor before the
wide-sprite correction. Both the permanent trail and airborne drips follow
the filtered displayed body position. The independent painter check covers
both fighters, all four corpse states, both facings and clipped positions.

The four repeated source head-flight ladders now share `BarbarianHeadFlight`.
Its table preserves each ordered deadline, sound gate and coordinate,
including the unusual left-facing B deadline of >5 instead of >8. Frozen
source comparison checks 1,721,784 cases with full state and ordered sound
equality. The complete source-corrected logic comparison also passes
2,642,784 cases. The source statements and canonical game-state layout are
unchanged. The generator rejects unexpected head-ladder shapes.

Application flash is 58,600/61,440 bytes, static SRAM 3,606/4,096 bytes.
The added pool mask uses 15 SPI bytes: blood assets total 7,029 bytes,
the sprite/runtime bank 33,819 bytes, and SPI reservations 126,028/131,072.
Existing head drips, bounce splashes, sword stains, body pools, music and
ADPCM effects remain enabled. Exact build reports are staged with release 11.
