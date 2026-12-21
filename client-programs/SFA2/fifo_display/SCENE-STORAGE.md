Story graphics retain every original packed-pixel byte and page. Each scene
has a permanent SPI directory record containing its compressed graphics disk
offset, music disk offset and music byte count. Identical music shares one
disk payload; the active scene still receives its ordinary contiguous music
segments in SPI RAM. Unused gaps in the former 1 MiB disk banks are omitted.

The byte RLE stream uses literal tokens 0..127 (one to 128 bytes) and repeat
tokens 128..255 (three to 130 copies of the following byte). CopySceneRLE
decodes exactly pages*25600 bytes into the original page locations. Endings
retain their original four music segments. Scene music temporarily uses the
inactive character-select music, title-call storage and unused tail of the VS
bank. The VS track and both preloaded fighter banks remain intact. Returning
to selection restores its original music along with the idle sprites. Short
pre-match dialogue keeps the existing idle-bank placement and VS handoff.

Input uses the inactive geometry plane bounds[1024,1536), with reads
aligned to physical SD sector boundaries. Output uses walk_cache[106,170).
FATFS at [0,42) and selected fighter records at [200,236) remain intact. The decoder adds no
static SRAM, uses PUSH/POP for its stack frame and never masks interrupts.
All SD and SPI operations use the existing interruptible drivers. CopyProgress
is shared with the original raw loader so loading-bar accounting stays equal.

Disk compaction changes no renderer, mixer, audio codec, page duration or
input behavior. Near-identical images remain present. Independent validation
compares every decoded page and every music byte with the preceding release.

Raw bank loads use the same inactive geometry plane as a 512-byte sector
buffer. Reads stop at the next physical SD sector boundary; SPI RAM writes
remain capped at 128 bytes. This eliminates repeated full-sector reads for
small partial requests without changing the card clock or SPI timing. The
normal post-load invalidations rebuild geometry before gameplay rendering.

The resident boot plan places menu dependencies before combat-only tables.
Character select loads only this prefix, retaining every idle animation and
menu sound. Fighter voice samples and the remaining combat bytes load in the existing single
load before VS; the VS-to-match transition still performs no SD reads.
Movie preload packets use the same ordering. boot_loaded counts installed
bytes across the reordered plan and never decreases when a movie or previous
match has already installed more than the menu prefix. Size-only loading-bar
passes do not advance it. The expanded boot directory remains below the spark
bank; the scene map now follows the low permanent scene directory.
Initial startup always installs the GUI samples and their common descriptor
table before the movie, including when it is skipped before its first packet.
Identical row-bound arrays share storage. Frame indices still address the
same exact per-row bounds; no pose pixels or collision data are discarded.

Blocking loads borrow bounds[512,1024) for a single SD sector cache. Its five
state bytes are separate from FATFS. Partial FAT/directory reads share cached
sectors; full-sector reads use the caller's transfer buffer. Failed fills never
publish a cache entry, remounting invalidates it, and an overlapping destination
invalidates it before writing. The cache never assumes a contiguous FAT chain.

Load releases the cache before entering IntroPlay and on every return path.
LoadSelectedAssets releases it on success and failure before rendering resumes.
IntroPlay also releases ownership on entry: its streaming state occupies
bounds[512,526). The scene decoder's input at bounds[1024,1536) and its output
window in walk_cache do not overlap the cache. No extra 512-byte SRAM buffer is
allocated. The ISR does not access the cache.

Sector payload receives use the same fixed 18-cycle byte spacing as SPI RAM,
with data sampled after at least 17 cycles. The final byte reads SPSR before
SPDR to clear SPIF before returning to polled command/token/CRC exchanges.
Interrupts remain enabled; interrupt service only lengthens transfer gaps.
