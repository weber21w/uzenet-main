/* Source bank2:7804 floor-button charge. Caller has checked indoor, grounded
 * gameplay. Returns bit0 for the new press and bit1 for the raised-button
 * visual displacement; an existing press clears the transient charge. */
static u8 BottleButtonStep(u8 *charge,u8 *pressed,u8 button){
    if(button && !*pressed){
        ++*charge;
        if(*charge==24){*pressed=96;return 3;}
        return 2;
    }
    *charge=0;return 0;
}
