static void RemoveReference(u8 slot,Monster *m){
    if(m->kind==27)DragonRemove(slot);
    ObjectFree(slot,m->x);
    Occupy(m->x,m->y,0);
    if(m->kind>=0x1c){
        /* Destroyed generators must not be resurrected by later restoration. */
        u8 floor[2]={0,0};
        for(u8 y=0;y<2;++y){
            u16 cell=(u16)(m->y+y)*64+m->x;
            Write(LEVEL_BASE_MAP+cell,floor,2);Write(LEVEL_BASE_ATTR+cell,floor,2);
        }
    }
    LevelRestore(m->x,m->y);
    m->kind=0;Put(slot,m);--monster_active;
}
