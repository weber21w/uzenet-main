/* Generated active-line SPI lookahead mixer. See tools/generate_prefetch_mixer.py. */
#include "speech_buffer.h"
#define S240_SPI _SFR_IO_ADDR(SPDR)
.section .text.s240_hsync_wrap_probe,"ax",@progbits
.global s240_hsync_wrap_probe
s240_hsync_wrap_probe:
cbi _SFR_IO_ADDR(PORTA),4
out S240_SPI,r11
cbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN
ldi ZL,2
rjmp .
call .Lwp_1f22
lds ZL,sync_pulse
dec ZL
sts sync_pulse,ZL
ret
.Lwp_1d0a:
ldi r30, 0x80
.Lwp_1d0c:
lds r31, ApuPulse1PhaseLo
.Lwp_1d10:
lds r0, ApuPulse1StepLo
.Lwp_1d14:
add r31, r0
.Lwp_1d16:
sts ApuPulse1PhaseLo, r31
.Lwp_1d1a:
lds r31, ApuPulse1PhaseHi
.Lwp_1d1e:
lds r0, ApuPulse1StepHi
.Lwp_1d22:
out S240_SPI,r2
adc r31, r0
.Lwp_1d24:
sts ApuPulse1PhaseHi, r31
.Lwp_1d28:
lds r0, ApuPulse1DutyLimit
.Lwp_1d2c:
cp r31, r0
.Lwp_1d2e:
eor r0, r0
.Lwp_1d30:
sbc r0, r0
.Lwp_1d32:
lds r31, ApuPulse1Amp
.Lwp_1d36:
and r31, r0
.Lwp_1d38:
add r30, r31
.Lwp_1d3a:
lds r31, ApuPulse2PhaseLo
.Lwp_1d3e:
lds r0, ApuPulse2StepLo
.Lwp_1d42:
add r31, r0
.Lwp_1d44:
in r22,S240_SPI
out S240_SPI,r2
sts ApuPulse2PhaseLo, r31
.Lwp_1d48:
lds r31, ApuPulse2PhaseHi
.Lwp_1d4c:
lds r0, ApuPulse2StepHi
.Lwp_1d50:
adc r31, r0
.Lwp_1d52:
sts ApuPulse2PhaseHi, r31
.Lwp_1d56:
lds r0, ApuPulse2DutyLimit
.Lwp_1d5a:
cp r31, r0
.Lwp_1d5c:
eor r0, r0
.Lwp_1d5e:
sbc r0, r0
.Lwp_1d60:
lds r31, ApuPulse2Amp
.Lwp_1d64:
and r31, r0
.Lwp_1d66:
in r23,S240_SPI
out S240_SPI,r2
add r30, r31
.Lwp_1d68:
lds r31, ApuTriPhaseLo
.Lwp_1d6c:
lds r0, ApuTriStepLo
.Lwp_1d70:
add r31, r0
.Lwp_1d72:
sts ApuTriPhaseLo, r31
.Lwp_1d76:
lds r31, ApuTriPhaseHi
.Lwp_1d7a:
lds r0, ApuTriStepHi
.Lwp_1d7e:
adc r31, r0
.Lwp_1d80:
sts ApuTriPhaseHi, r31
.Lwp_1d84:
sbrc r31, 7
.Lwp_1d86:
com r31
.Lwp_1d88:
in r1,S240_SPI
out S240_SPI,r2
swap r31
.Lwp_1d8a:
andi r31, 0x0F
.Lwp_1d8c:
sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN /* Edge remains at cycle 127. */
subi r31, 0x08
.Lwp_1d8e:
lds r0, ApuTriAmp
.Lwp_1d92:
neg r0
.Lwp_1d94:
sbc r0, r0
.Lwp_1d96:
and r31, r0
.Lwp_1d98:
add r30, r31
.Lwp_1d9a:
.Lwp_1d9c:
lds r31, SpeechEnabled
.Lwp_1da0:
cpi r31, 0x01
.Lwp_1da2:
brne .Lwp_1da6
.Lwp_1da4:
rjmp .Lwp_1e4a
.Lwp_1da6:
lds r31, ApuNoiseDivider8
.Lwp_1daa:
dec r31
.Lwp_1dac:
in r15,S240_SPI
out S240_SPI,r2
breq .Lwp_1de8
.Lwp_1dae:
sts ApuNoiseDivider8, r31
.Lwp_1db2:
lds r0, ApuNoiseLfsr
.Lwp_1db6:
nop 
.Lwp_1db8:
nop 
.Lwp_1dba:
nop 
.Lwp_1dbc:
nop 
.Lwp_1dbe:
nop 
.Lwp_1dc0:
nop 
.Lwp_1dc2:
nop 
.Lwp_1dc4:
nop 
.Lwp_1dc6:
nop 
.Lwp_1dc8:
nop 
.Lwp_1dca:
nop 
.Lwp_1dcc:
nop 
.Lwp_1dce:
in r10,S240_SPI
out S240_SPI,r2
nop 
.Lwp_1dd0:
nop 
.Lwp_1dd2:
nop 
.Lwp_1dd4:
nop 
.Lwp_1dd6:
nop 
.Lwp_1dd8:
nop 
.Lwp_1dda:
nop 
.Lwp_1ddc:
nop 
.Lwp_1dde:
nop 
.Lwp_1de0:
nop 
.Lwp_1de2:
nop 
.Lwp_1de4:
nop 
.Lwp_1de6:
rjmp .Lwp_1e32
.Lwp_1de8:
lds r31, ApuNoiseReload8
.Lwp_1dec:
sts ApuNoiseDivider8, r31
.Lwp_1df0:
lds r0, ApuNoiseLfsr
.Lwp_1df4:
lds r31, ApuNoiseMode
.Lwp_1df8:
and r31, r31
.Lwp_1dfa:
brne .Lwp_1e0e
.Lwp_1dfc:
mov r31, r0
.Lwp_1dfe:
lsr r31
.Lwp_1e00:
eor r31, r0
.Lwp_1e02:
nop 
.Lwp_1e04:
nop 
.Lwp_1e06:
in r10,S240_SPI
out S240_SPI,r2
nop 
.Lwp_1e08:
nop 
.Lwp_1e0a:
bst r31, 0
.Lwp_1e0c:
rjmp .Lwp_1e20
.Lwp_1e0e:
mov r31, r0
.Lwp_1e10:
lsr r31
.Lwp_1e12:
lsr r31
.Lwp_1e14:
lsr r31
.Lwp_1e16:
in r10,S240_SPI
out S240_SPI,r2
lsr r31
.Lwp_1e18:
lsr r31
.Lwp_1e1a:
lsr r31
.Lwp_1e1c:
eor r31, r0
.Lwp_1e1e:
bst r31, 0
.Lwp_1e20:
lds r31, ApuNoiseLfsr+1
.Lwp_1e24:
lsr r31
.Lwp_1e26:
ror r0
.Lwp_1e28:
bld r31, 6
.Lwp_1e2a:
sts ApuNoiseLfsr, r0
.Lwp_1e2e:
sts ApuNoiseLfsr+1, r31
.Lwp_1e32:
lds r31, ApuNoiseAmp
.Lwp_1e36:
sbrs r0, 0
.Lwp_1e38:
add r30, r31
.Lwp_1e3a:
in r21,S240_SPI
out S240_SPI,r2
sbrc r0, 0
.Lwp_1e3c:
nop 
.Lwp_1e3e:
nop 
.Lwp_1e40:
nop 
.Lwp_1e42:
nop 
.Lwp_1e44:
nop 
.Lwp_1e46:
nop 
.Lwp_1e48:
rjmp .Lwp_1f00
.Lwp_1e4a:
push r30
.Lwp_1e4c:
in r15,S240_SPI
out S240_SPI,r2
lds r0, SpeechPacked
.Lwp_1e50:
add r0, r0
.Lwp_1e52:
breq .Lwp_1e7c
.Lwp_1e54:
nop 
.Lwp_1e56:
nop 
.Lwp_1e58:
nop 
.Lwp_1e5a:
nop 
.Lwp_1e5c:
nop 
.Lwp_1e5e:
nop 
.Lwp_1e60:
nop 
.Lwp_1e62:
nop 
.Lwp_1e64:
nop 
.Lwp_1e66:
nop 
.Lwp_1e68:
nop 
.Lwp_1e6a:
nop 
.Lwp_1e6c:
nop 
.Lwp_1e6e:
in r10,S240_SPI
out S240_SPI,r2
nop 
.Lwp_1e70:
nop 
.Lwp_1e72:
nop 
.Lwp_1e74:
nop 
.Lwp_1e76:
nop 
.Lwp_1e78:
nop 
.Lwp_1e7a:
rjmp .Lwp_1ea0
.Lwp_1e7c:
lds r30, SpeechRead
.Lwp_1e80:
cpi r30,SPEECH_BUFFER_BYTES
.Lwp_1e82:
brcc .Lwp_1ec2
.Lwp_1e84:
ldi r31, 0x00
.Lwp_1e86:
subi r30,lo8(-(SpeechBuffer))
.Lwp_1e88:
sbci r31,hi8(-(SpeechBuffer))
.Lwp_1e8a:
ld r0, Z
.Lwp_1e8c:
lds r30, SpeechRead
.Lwp_1e90:
inc r30
.Lwp_1e92:
in r10,S240_SPI
out S240_SPI,r2
sts SpeechRead, r30
.Lwp_1e96:
mov r31, r0
.Lwp_1e98:
and r31, r31
.Lwp_1e9a:
breq .Lwp_1eda
.Lwp_1e9c:
add r0, r0
.Lwp_1e9e:
rjmp .Lwp_1ea0
.Lwp_1ea0:
sts SpeechPacked, r0
.Lwp_1ea4:
ldi r31, 0x02
.Lwp_1ea6:
brcs .Lwp_1eaa
.Lwp_1ea8:
ldi r31, 0xFE
.Lwp_1eaa:
lds r0, SpeechLast
.Lwp_1eae:
add r31, r0
.Lwp_1eb0:
sts SpeechLast, r31
.Lwp_1eb4:
in r21,S240_SPI
out S240_SPI,r2
pop r30
.Lwp_1eb6:
add r30, r31
.Lwp_1eb8:
nop 
.Lwp_1eba:
nop 
.Lwp_1ebc:
nop 
.Lwp_1ebe:
nop 
.Lwp_1ec0:
rjmp .Lwp_1f00
.Lwp_1ec2:
nop 
.Lwp_1ec4:
nop 
.Lwp_1ec6:
nop 
.Lwp_1ec8:
nop 
.Lwp_1eca:
nop 
.Lwp_1ecc:
nop 
.Lwp_1ece:
nop 
.Lwp_1ed0:
in r10,S240_SPI
out S240_SPI,r2
nop 
.Lwp_1ed2:
nop 
.Lwp_1ed4:
nop 
.Lwp_1ed6:
nop 
.Lwp_1ed8:
rjmp .Lwp_1eda
.Lwp_1eda:
eor r31, r31
.Lwp_1edc:
sts SpeechEnabled, r31
.Lwp_1ee0:
sts SpeechLast, r31
.Lwp_1ee4:
pop r30
.Lwp_1ee6:
nop 
.Lwp_1ee8:
nop 
.Lwp_1eea:
nop 
.Lwp_1eec:
nop 
.Lwp_1eee:
nop 
.Lwp_1ef0:
in r21,S240_SPI
out S240_SPI,r2
nop 
.Lwp_1ef2:
nop 
.Lwp_1ef4:
nop 
.Lwp_1ef6:
nop 
.Lwp_1ef8:
nop 
.Lwp_1efa:
nop 
.Lwp_1efc:
nop 
.Lwp_1efe:
rjmp .Lwp_1f00
.Lwp_1f00:
sts ApuLastSample, r30
.Lwp_1f04:
ret 
.Lwp_1f22:
lds r0, ApuLastSample
.Lwp_1f26:
sts 0x00B3, r0
.Lwp_1f2a:
nop 
.Lwp_1f2c:
nop 
.Lwp_1f2e:
nop 
.Lwp_1f30:
nop 
.Lwp_1f32:
nop 
.Lwp_1f34:
out 0x2e, r12
.Lwp_1f36:
lds r0, 0x00C0
.Lwp_1f3a:
sbrs r0, 7
.Lwp_1f3c:
rjmp .Lwp_1f60
.Lwp_1f3e:
lds r0, 0x00C6
.Lwp_1f42:
lds r30, link_rx_head
.Lwp_1f46:
andi r30, 0x1F
.Lwp_1f48:
ldi r31, 0x00
.Lwp_1f4a:
subi r30,lo8(-(link_rx))
.Lwp_1f4c:
sbci r31,hi8(-(link_rx))
.Lwp_1f4e:
st Z, r0
.Lwp_1f50:
lds r30, link_rx_head
.Lwp_1f54:
inc r30
.Lwp_1f56:
nop 
.Lwp_1f58:
out 0x2e, r7
.Lwp_1f5a:
sts link_rx_head, r30
.Lwp_1f5e:
rjmp .Lwp_1fa6
.Lwp_1f60:
nop 
.Lwp_1f62:
nop 
.Lwp_1f64:
nop 
.Lwp_1f66:
nop 
.Lwp_1f68:
nop 
.Lwp_1f6a:
nop 
.Lwp_1f6c:
nop 
.Lwp_1f6e:
nop 
.Lwp_1f70:
nop 
.Lwp_1f72:
nop 
.Lwp_1f74:
nop 
.Lwp_1f76:
nop 
.Lwp_1f78:
nop 
.Lwp_1f7a:
out 0x2e, r7
.Lwp_1f7c:
nop 
.Lwp_1f7e:
nop 
.Lwp_1f80:
rjmp .Lwp_1fa6
.Lwp_1f82:
nop 
.Lwp_1f84:
nop 
.Lwp_1f86:
nop 
.Lwp_1f88:
nop 
.Lwp_1f8a:
nop 
.Lwp_1f8c:
nop 
.Lwp_1f8e:
nop 
.Lwp_1f90:
nop 
.Lwp_1f92:
nop 
.Lwp_1f94:
nop 
.Lwp_1f96:
rjmp .Lwp_1fc6
.Lwp_1f98:
nop 
.Lwp_1f9a:
nop 
.Lwp_1f9c:
nop 
.Lwp_1f9e:
nop 
.Lwp_1fa0:
nop 
.Lwp_1fa2:
nop 
.Lwp_1fa4:
rjmp .Lwp_1fc6
.Lwp_1fa6:
lds r0, 0x00C0
.Lwp_1faa:
sbrs r0, 5
.Lwp_1fac:
rjmp .Lwp_1f82
.Lwp_1fae:
lds r30, link_tx_left
.Lwp_1fb2:
subi r30, 0x01
.Lwp_1fb4:
brcs .Lwp_1f98
.Lwp_1fb6:
sts link_tx_left, r30
.Lwp_1fba:
ldi r31, 0x00
.Lwp_1fbc:
subi r30,lo8(-(link_tx))
.Lwp_1fbe:
sbci r31,hi8(-(link_tx))
.Lwp_1fc0:
ld r0, Z
.Lwp_1fc2:
sts 0x00C6, r0
.Lwp_1fc6:
out 0x2e, r6
.Lwp_1fc8:
nop 
.Lwp_1fca:
nop 
.Lwp_1fcc:
rjmp .Lwp_1d0a
