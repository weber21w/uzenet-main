#ifdef __AVR__
#define SS4_FRONTEND_FLASH __attribute__((section(".text.ss4_frontend")))
#else
#define SS4_FRONTEND_FLASH
#endif
/* Frontend tables, read with Ss4TableByte. The menus run while assets load
 * through walk_cache, the metadata reader's scratch, so these stay in flash:
 * in a .text section, as the space below the mixer's aligned tables is full.
 * English MVS Medium routes, with opponents outside the combat roster omitted. */
static const uint8_t ss4_single_route[] SS4_FRONTEND_FLASH={6,10,7,3,5,2,11,12,1,255,7,8,4,9,11,12,0,255,7,5,0,11,12,4,255,7,6,8,0,11,12,10,255,6,10,7,1,11,12,2,255,8,4,1,3,0,11,12,6,255,3,1,2,11,12,5,255,3,1,2,11,12,0,255,4,1,3,6,10,11,12,0,255,10,0,3,11,12,255,6,5,0,2,11,12,3,255,4,9,7,6,11,12,10,255};
/* Each fighter's first ending page and its number of pages. */
static const uint8_t ss4_ending_pages[] SS4_FRONTEND_FLASH=SS4_ENDING_PAGES;
static const uint8_t ss4_ending_counts[] SS4_FRONTEND_FLASH=SS4_ENDING_COUNTS;
/* Fields a page stays: max(180,120+22*words), words in nibbles (15: 30 words). */
static const uint8_t ss4_ending_words[] SS4_FRONTEND_FLASH=SS4_ENDING_NIBBLES;
/* Ground lows: bit n set when the crouching normal of button A+n hits a
 * standing guard (recorded in the arcade against a standing guard: every
 * crouching kick, and the crouching heavy slashes of Jubei, Sogetsu,
 * Shizumaru and Hanzo, and Jubei's light one). Roster order. Combat only,
 * so it is in the SPI metadata bank and read with BYTE(). */
static const uint8_t ss4_low_normals[] FLASH={8,8,8,13,12,8,8,12,8,8,12,8,8};
