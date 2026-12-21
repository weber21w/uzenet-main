"""Preserve kernel dependencies displaced by disposable renderer overlays."""
import struct


def preserve_logo(image,original,symbols,stub):
    """Relocate INTRO_LOGO=0's RET; keep the kernel CALL/RET timing intact."""
    at=symbols['DisplayLogo']
    assert original[512+at:514+at]==b'\x08\x95','Fixture expects disabled logo'
    lo=512+symbols['__vector_13'];hi=512+symbols['hsync_pulse']
    instruction=struct.pack('<HH',0x940e,at//2)
    assert original[lo:hi].count(instruction)==1
    call=original.index(instruction,lo,hi)
    image[call+2:call+4]=struct.pack('<H',stub//2)
    return dict(kernel_call=call-512,original_stub=at,relocated_stub=stub,cycles_changed=0)
