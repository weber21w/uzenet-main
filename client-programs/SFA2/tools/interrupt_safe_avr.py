"""Replace AVR GCC 7.3's linked stack commits with interruptible PUSH/POP."""
import re


def rewrite_stack_commits(tool, elf, out):
    listing = tool('avr-objdump', '-d', elf)
    symbols = {name: int(address, 16) for address, name in re.findall(
        r'^([0-9a-f]+) <([^>]+)>:$', listing, re.M)}
    # IN r0,SREG; CLI; OUT SPH,r29; OUT SREG,r0; OUT SPL,r28.
    commit = bytes.fromhex('0fb6 f894 debf 0fbe cdbf')
    section = out / 'interrupt-safe-text.bin'
    tool('avr-objcopy', '--dump-section', '.text='+str(section), elf)
    code = bytearray(section.read_bytes())
    shared = {}
    for name, tail, helper in (
        ('__prologue_saves__', bytes.fromhex('0994'), 'SfaStackGrow'),
        ('__epilogue_restores__', bytes.fromhex('ed01 0895'), 'SfaStackShrink'),
    ):
        start = symbols[name]
        pc = code.index(commit, start, start+64)
        assert code[pc+10:pc+10+len(tail)] == tail
        address = symbols[helper] // 2
        shared[pc] = bytes.fromhex('0c94') + address.to_bytes(2, 'little') + bytes(6)
    rewritten = set()
    for line in re.finditer(r'^\s*([0-9a-f]+):\s+f8 94\s+cli\b', listing, re.M):
        pc = int(line[1], 16)-2
        assert code[pc:pc+10] == commit, line[0]
        replacement = shared.get(pc)
        if replacement is None:
            adjustment = int.from_bytes(code[pc-2:pc], 'little')
            # GCC emits SBIW/ADIW Y,nonzero for inline fixed-size frames.
            assert adjustment & 0xff30 in (0x9720, 0x9620) and adjustment & 0xcf
            # IN r0,SPL; SUB delta; PUSH r1 or POP r0; DEC; BRNE.
            # POP uses r0 for discarded data, so shrink keeps its count in YL.
            if adjustment & 0xff30 == 0x9720:
                replacement = bytes.fromhex('0db6 0c1a 1f92 0a94 e9f7')
            else:
                replacement = bytes.fromhex('0db6 c019 0f90 ca95 e9f7')
        code[pc:pc+10] = replacement
        rewritten.add(pc)
    assert shared.keys() <= rewritten
    section.write_bytes(code)
    tool('avr-objcopy', '--update-section', '.text='+str(section), elf)
    assert not re.search(r'\s(?:cli|bclr\s+7)\s*(?:;[^\n]*)?$', tool('avr-objdump', '-d', elf), re.M)
