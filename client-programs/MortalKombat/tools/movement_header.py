def header(sequences):
    flat=[];offsets=[]
    for actions in sequences:
        group=[]
        for seq in actions:group.append(len(flat));flat.extend(seq)
        offsets.append(group)
    return ('typedef struct {u16 pose;u8 ticks,height;} MkMovementStep;\n'
        +'static const MkMovementStep mk_movement_steps[] PROGMEM={'+','.join('{%d,%d,%d}'%tuple(r) for r in flat)+'};\n'
        +'static const u16 mk_movement_offsets[7][4] PROGMEM={'+','.join('{'+','.join(map(str,a))+'}' for a in offsets)+'};\n'
        +'DRAW_LINK const u8 mk_movement_lengths[7][4] PROGMEM={'+','.join('{'+','.join(str(len(s)) for s in a)+'}' for a in sequences)+'};\n')
