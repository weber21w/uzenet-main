#ifndef UN_READY_H
#define UN_READY_H
/* Opt-in availability over Room tunnel 3, using UB_VERSION. */
#define UP_SET 0x22u /* op, version, request, ready 0/1, preference mask */
#define UP_POLL 0x23u /* op, version, request */
#define UP_VOTE 0x24u /* op, version, request, proposal LE32, accept 0/1 */
#define UP_REPLY 0xa2u
#define UP_GAMES 6u
#define UP_ALL 63u
#define UP_LIMIT 32u
#define UP_HEADER 23u
#define UP_RECORD 6u /* uid LE16, state, preferences, waiting seconds LE16 */
#define UP_TTL_US (45ULL*1000000ULL)
#define UP_OFFER_US (30ULL*1000000ULL)
#define UP_LAUNCH_US (90ULL*1000000ULL)
enum { UP_IDLE, UP_READY, UP_OFFER, UP_ACCEPTED, UP_LAUNCH };
/* Reply: A2, version, request, UB status, own state, preferences, proposal
 * LE32, game index (255 if none), party size, accepted bits, seconds left,
 * four member UIDs LE16, record count, records. Zero preferences = Any game.
 * Stable game order: Joust, SFA2, Barbarian, MegaDoom, Gauntlet, KittyBros.
 * KittyBros requires four confirmations; the others require two.
 * Waiting ages describe explicit availability, not general account presence.
 * Confirmation is not a seat reservation; normal game settings still apply. */
#endif
