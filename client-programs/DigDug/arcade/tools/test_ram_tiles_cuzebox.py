#!/usr/bin/env python3
"""Exercise all drawable RAM cells in the linked direct compositor, with SRAM guards."""
import hashlib,json
from pathlib import Path
from cuzebox_session import launch
root=Path(__file__).resolve().parents[2];elf=root/'arcade/game-128k/DIGDUG-arcade-128k.elf';cases=[]
with launch(root/'../../../cuzebox-ex/cuzebox',elf.with_suffix('.uze'),elf) as s:
    capacity=(s.symbols['sprites_tile_banks']-s.symbols['ram_tiles_restore'])//3;tile_bytes=capacity*32
    s.mark_stack();s.boot_to_title();s.write('arcade_requested_round',[1]);s.frames(20)
    for offset in (0,2):
        s.run_to('ArcadeFrame')
        g=[0]*54;g[0]=113;g[1]=128;g[5]=128;g[6]=0x32;g[7]=1;g[19]=1
        s.write('arcade_game_state',g);s.write('arcade_intro',[0]);s.write('arcade_life',[0,0,2,0]);s.write('arcade_fruit',[0]*5);s.write('arcade_popup',[0]*5);s.write('arcade_rock_popup',[0]*3);s.write('arcade_rocks',[96,255,0]*6)
        enemies=[]
        for n in range(8):enemies += [8,0,4 if n&1 else 0,29+(n%4)*48+offset,84+(n//4)*40+offset,0,0,0,0,0,0]
        s.write('arcade_enemies',enemies);s.step_out();s.run_to('ProcessSprites')
        before=s.command('READ_REGS');phase=s.memory('sync_phase');pulse=s.memory('sync_pulse')
        s.command(f'WRITE_MEM IO 95 {before["sreg"]&127}');s.write('sync_phase',[0]);s.write('vram',[142]*1008);s.write('ram_tiles',[165]*tile_bytes)
        original_cache=s.memory('frequency_cache',9);s.write('frequency_cache',[17+n*19 for n in range(9)])
        saved={name:s.memory(name,length) for name,length in [('arcade_game_state',54),('frequency_cache',9),('palette',226),('arcade_hud_pointers',8),('arcade_enemies',88),('spritesOn',1)]}
        s.step_out();used=s.memory('free_tile_index')[0];assert used==capacity,used
        for name,data in saved.items():assert s.memory(name,len(data))==data,('overwritten',name)
        restore=s.memory('ram_tiles_restore',capacity*3)
        expected_vram=[142]*1008
        for n in range(capacity):
            cell=restore[n*3]+256*restore[n*3+1]-(s.symbols['vram']&65535)
            assert 56<=cell<952 and restore[n*3+2]==142,('Invalid restore record',n,cell,restore[n*3+2])
            expected_vram[cell]=n
        assert s.memory('vram',1008)==expected_vram
        pixels=s.memory('ram_tiles',tile_bytes)
        for last in (capacity-2,capacity-1):
            assert pixels[last*32:(last+1)*32]!=[165]*32,('Tile was not drawn',last)
        for name,length in [('arcade_game_state',54),('frequency_cache',9)]:
            assert s.symbols[name]+length<=s.symbols['ram_tiles'] or s.symbols[name]>=s.symbols['ram_tiles']+tile_bytes
        cases.append(dict(offset=offset,allocated_cells=used,state_cache_palette_guards=True,vram_ram_indices_live=True))
        s.write('vram',[142]*1008);s.write('free_tile_index',[0]);s.write('frequency_cache',original_cache)
        s.write('sync_phase',phase);s.write('sync_pulse',pulse);s.command(f'WRITE_MEM IO 95 {before["sreg"]}')
    result=dict(elf_sha256=hashlib.sha256(elf.read_bytes()).hexdigest(),cases=cases,scope='IRQs/deadline disabled only for capacity stress; real-time deadlines checked separately',**s.stack_usage())
    (elf.parent/'cuex-ram-tiles.json').write_text(json.dumps(result,indent=2)+'\n')
print('RAM tiles: PASS (all drawable cells, aligned/fragmented inflated actors; native state, pitch cache and palette protected)')
