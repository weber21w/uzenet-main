"""Independent whole-level background oracle for circular SPI draw buffers."""
def background(a,symbols,level):
    columns=a.memory('SRAM',symbols['window_columns'],24)
    column=a.memory('SRAM',symbols['jungle_stream_column'],1)[0]
    slot_pending=a.memory('SRAM',symbols['jungle_stream_slot'],1)[0]
    row_commit=a.memory('SRAM',symbols['jungle_stream_row'],1)[0]
    result=bytearray(28672)
    for y in range(112):
        for x in range(256):
            slot=(x if x<192 else x-192)>>3;world=columns[slot]
            if slot==slot_pending and y<row_commit:world=column
            result[y*256+x]=level[y*832+world*8+(x&7)] if world<104 else 0x11
    return result
