static u8 WalkoverReference(u8 kind){
    /* NES $876c: stun floors do not obstruct the leading collision edge;
     * activation belongs to the starting-center pickup pass. Doors cease
     * obstructing movement while carrying a key;
     * $834a opens the group only when the player's center enters it. */
    /* MSB-first passability bits include equipment $40..$46: their $bbdc
     * flags are $2a, with neither the solid bit nor the locked-door bit.
     * Keeping the shift byte-sized also fits the application flash limit. */
    /* $36..$3b and $3e..$3f also have $20 flags: they do not obstruct
     * movement, even when the interaction map marks their footprint. */
    /* Kind 26 has $0e attributes: projectiles hit it, players pass through. */
    static const u8 pass[10] PROGMEM={64,56,192,32,0,2,255,243,254,48};
    if(kind>=80)return 0;
    if(kind==13||kind==14)return player_keys;
    u8 bits=pgm_read_byte(pass+(kind>>3));bits<<=kind&7;
    return bits&128;
}
