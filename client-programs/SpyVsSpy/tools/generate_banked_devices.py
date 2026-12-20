"""Instantiate unchanged native device dispatch with SPI-backed OAM DMA only."""
from hashlib import sha256
import json
from rom import ROOT,write_if_changed


def generate():
    path=ROOT/'src/source_devices.S';original=path.read_text();text=original
    before='#if SPY_BANKED_STATE\n#error "NMI device adapter requires the full resident source RAM backend"\n#endif'
    after='#if !SPY_BANKED_STATE\n#error "Banked NMI devices require the SPI source backend"\n#endif'
    assert text.count(before)==1
    text=text.replace(before,after)
    assert text.count('#include "resident_state.h"')==1
    text=text.replace('#include "resident_state.h"','#include "banked_devices.h"')
    assert text.count('SPY_RESIDENT_STATE_BASE')==4
    text=text.replace('SPY_RESIDENT_STATE_BASE','SPY_BANKED_DMA_SOURCE_BASE')
    assert text.count('call SpiRamWriteFrom')==2
    text=text.replace('call SpiRamWriteFrom','call spy_banked_dma_transfer')
    text='/* Generated dispatch: only logical DMA source descriptors and transfer hooks change. */\n'+text
    directory=ROOT/'data/native/banked-devices';target=directory/'dispatch.S'
    write_if_changed(target,text)
    write_if_changed(directory/'dispatch.json',json.dumps(dict(source=str(path.relative_to(ROOT)),
        source_sha256=sha256(original.encode()).hexdigest(),generated_sha256=sha256(text.encode()).hexdigest(),
        logical_dma_source_base=0,dma_transfer_calls=2,
        generation_scope='Native AVR dispatch only; no host runtime state, decisions or read results'),indent=2)+'\n')
    return target


if __name__=='__main__':print(generate())
