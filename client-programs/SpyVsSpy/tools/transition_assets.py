"""Extract original room-effect masks, countdown reloads and motion actions."""
import json


def extract_transition_data(rom):
    ranges={'effect-masks.bin':(0xed48,0xed50),'effect-clear-masks.bin':(0xed50,0xed58),
            'effect-countdowns.bin':(0xed58,0xed69),'effect-actions.bin':(0xed69,0xed6d)}
    files={'transitions/'+name:rom.prg[a-0x8000:b-0x8000] for name,(a,b) in ranges.items()}
    assert files['transitions/effect-masks.bin']==bytes(1<<i for i in range(8))
    assert files['transitions/effect-clear-masks.bin']==bytes(255^(1<<i) for i in range(8))
    assert files['transitions/effect-countdowns.bin']==bytes([15,15,16,16,17,18,19,20,21,23,25,27,29,32,35,35,37])
    assert files['transitions/effect-actions.bin']==bytes([20,22,21,23])
    metadata={'source_ranges':{n:{'start':a,'end_exclusive':b} for n,(a,b) in ranges.items()},
              'effect_room_bits_source':0x07b9,'effect_actor_state_offsets':[0x39,0x3a,0x3b,0x3c],
              'runtime_storage':'Original PRG in the single UZE; no extra runtime files',
              'consumers':['$ED6D..$EF00','$9877..$98F4','$E377..$E56D']}
    files['transitions/metadata.json']=(json.dumps(metadata,indent=2)+'\n').encode()
    return files,{'typed_bytes':37,'effect_masks':8,'countdown_values':17,'directions':4}
