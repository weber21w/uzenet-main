/* Source UseSword -> func_157C changes facing on the same field as A,
 * even though the swing blocks Link's movement. Diagonals retain facing. */
static u8 BottleSwordDirection(u16 keys,u8 old){
    switch((u8)keys&240){
        case BTN_RIGHT:return 3;case BTN_LEFT:return 2;
        case BTN_UP:return 1;case BTN_DOWN:return 0;
        default:return old;
    }
}
