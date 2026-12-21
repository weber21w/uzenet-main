/* Shared page-five foreground layout. Scratch below 0x5f1 is rebuilt as HUD
 * pixels after composition. The 16-byte context at 0x5f1 survives the world
 * HUD; modal/asset loaders can borrow the full page and require reinit.
 */
#define FC_WORD_SOURCE       0x500
#define FC_WORD_PALETTE      0x580 /* Legacy alias; word colors use flash. */
#define FC_WORD_PACKETS      0x590
#define FC_WORD_ROW_SPAN     0x599 /* Destination16 + begin_bytes|(count_bytes<<4);
                                      completed overlays leave their mask16 here. */
#define FC_WORD_COLORS       0x59c
#if FC_WORD_ROW_SPAN < FC_WORD_PACKETS+9 || FC_WORD_ROW_SPAN+3 > FC_WORD_COLORS
#error Row transfer span overlaps packet or encoder scratch
#endif
#define FC_WORD_KEYS         0x5a0
#define FC_WORD_ENTRY        0x5aa
#define FC_WORD_ACTOR_COMMANDS 0x5b0 /* Eight normalized four-byte commands. */
#define FC_WORD_ACTOR_INFO   0x5d0
#define FC_WORD_ACTOR_RECORD 0x5d8 /* Native record, or eight patch masks. */
#define FC_WORD_ACTOR_BITS   0x5e0 /* Slot bitmap, or current cached patch mask. */
/* Restoration reuses source/alpha scratch between pictures. */
#define FC_WORD_RESTORE_LINE 0x560
#define FC_WORD_RESTORE_IDS  0x570
#define FC_WORD_RESTORE_OFFSETS 0x574
#define FC_WORD_RESTORE_BITS 0x580
#define FC_WORD_CONTEXT      0x5f1
/* Picture comparison completes before restoration borrows these bytes. */
#define FC_WORD_COMPARE_KINDS 0x570
#if FC_WORD_COMPARE_KINDS+16 > FC_WORD_RESTORE_BITS
#error Actor comparison bits overlap the accumulated patch region
#endif
/* Patch planning retains its first draw group beside the 100-byte region.
 * Move it to the actor scratch before any atlas/floor fetch overwrites it. */
#define FC_WORD_PATCH_COMMAND_CACHE (FC_WORD_SOURCE+100)
#define FC_WORD_PATCH_MASK_CACHE    (FC_WORD_PATCH_COMMAND_CACHE+32)
#if FC_WORD_PATCH_MASK_CACHE+8 > FC_WORD_PACKETS
#error First patch group cache overlaps row packets
#endif
