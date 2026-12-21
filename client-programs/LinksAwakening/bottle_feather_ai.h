/* Original top-down Feather: velocity32/16, gravity2/16. A ground-to-ground
 * arc lasts33 updates. Input is remaining duration after the current update.
 * Native image6 uses this source arc; the other images keep their own flight. */
static u8 BottleFeatherHeight(u8 remaining){
    return (u16)(33-remaining)*remaining>>4;
}
