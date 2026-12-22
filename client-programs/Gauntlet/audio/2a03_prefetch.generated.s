/* Generated active-line SPI lookahead mixer. See tools/generate_prefetch_mixer.py. */
#include "speech_buffer.h"
#define S240_SPI _SFR_IO_ADDR(SPDR)
.section .text.s240_hsync_prefetch,"ax",@progbits
.global s240_hsync_prefetch
s240_hsync_prefetch:
cbi _SFR_IO_ADDR(PORTA),4
out S240_SPI,r11
cbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN
ldi ZL,2
rjmp .
call .Lpf_1f22
lds ZL,sync_pulse
dec ZL
sts sync_pulse,ZL
ret
.Lpf_1d0a:
ldi r30, 0x80
.Lpf_1d0c:
lds r31, ApuPulse1PhaseLo
.Lpf_1d10:
lds r0, ApuPulse1StepLo
.Lpf_1d14:
add r31, r0
.Lpf_1d16:
sts ApuPulse1PhaseLo, r31
.Lpf_1d1a:
lds r31, ApuPulse1PhaseHi
.Lpf_1d1e:
lds r0, ApuPulse1StepHi
.Lpf_1d22:
adc r31, r0
out S240_SPI,r2
.Lpf_1d24:
sts ApuPulse1PhaseHi, r31
.Lpf_1d28:
lds r0, ApuPulse1DutyLimit
.Lpf_1d2c:
cp r31, r0
.Lpf_1d2e:
eor r0, r0
.Lpf_1d30:
sbc r0, r0
.Lpf_1d32:
lds r31, ApuPulse1Amp
.Lpf_1d36:
and r31, r0
.Lpf_1d38:
add r30, r31
.Lpf_1d3a:
lds r31, ApuPulse2PhaseLo
.Lpf_1d3e:
lds r0, ApuPulse2StepLo
.Lpf_1d42:
add r31, r0
.Lpf_1d44:
in r1,S240_SPI
out S240_SPI,r2
sts ApuPulse2PhaseLo, r31
.Lpf_1d48:
lds r31, ApuPulse2PhaseHi
.Lpf_1d4c:
lds r0, ApuPulse2StepHi
.Lpf_1d50:
adc r31, r0
.Lpf_1d52:
sts ApuPulse2PhaseHi, r31
.Lpf_1d56:
lds r0, ApuPulse2DutyLimit
.Lpf_1d5a:
cp r31, r0
.Lpf_1d5c:
eor r0, r0
.Lpf_1d5e:
sbc r0, r0
.Lpf_1d60:
lds r31, ApuPulse2Amp
.Lpf_1d64:
and r31, r0
.Lpf_1d66:
in r15,S240_SPI
out S240_SPI,r2
add r30, r31
.Lpf_1d68:
lds r31, ApuTriPhaseLo
.Lpf_1d6c:
lds r0, ApuTriStepLo
.Lpf_1d70:
add r31, r0
.Lpf_1d72:
sts ApuTriPhaseLo, r31
.Lpf_1d76:
lds r31, ApuTriPhaseHi
.Lpf_1d7a:
lds r0, ApuTriStepHi
.Lpf_1d7e:
adc r31, r0
.Lpf_1d80:
sts ApuTriPhaseHi, r31
.Lpf_1d84:
sbrc r31, 7
.Lpf_1d86:
com r31
.Lpf_1d88:
in r10,S240_SPI
out S240_SPI,r2
swap r31
.Lpf_1d8a:
andi r31, 0x0F
.Lpf_1d8c:
sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN /* Edge remains at cycle 127. */
subi r31, 0x08
.Lpf_1d8e:
lds r0, ApuTriAmp
.Lpf_1d92:
neg r0
.Lpf_1d94:
sbc r0, r0
.Lpf_1d96:
and r31, r0
.Lpf_1d98:
add r30, r31
.Lpf_1d9a:
.Lpf_1d9c:
lds r31, SpeechEnabled
.Lpf_1da0:
cpi r31, 0x01
.Lpf_1da2:
brne .Lpf_1da6
.Lpf_1da4:
rjmp .Lpf_1e4a
.Lpf_1da6:
lds r31, ApuNoiseDivider8
.Lpf_1daa:
dec r31
.Lpf_1dac:
in r21,S240_SPI
out S240_SPI,r2
breq .Lpf_1de8
.Lpf_1dae:
sts ApuNoiseDivider8, r31
.Lpf_1db2:
lds r0, ApuNoiseLfsr
.Lpf_1db6:
nop 
.Lpf_1db8:
nop 
.Lpf_1dba:
nop 
.Lpf_1dbc:
nop 
.Lpf_1dbe:
nop 
.Lpf_1dc0:
nop 
.Lpf_1dc2:
nop 
.Lpf_1dc4:
nop 
.Lpf_1dc6:
nop 
.Lpf_1dc8:
nop 
.Lpf_1dca:
nop 
.Lpf_1dcc:
nop 
.Lpf_1dce:
in r22,S240_SPI
out S240_SPI,r2
nop 
.Lpf_1dd0:
nop 
.Lpf_1dd2:
nop 
.Lpf_1dd4:
nop 
.Lpf_1dd6:
nop 
.Lpf_1dd8:
nop 
.Lpf_1dda:
nop 
.Lpf_1ddc:
nop 
.Lpf_1dde:
nop 
.Lpf_1de0:
nop 
.Lpf_1de2:
nop 
.Lpf_1de4:
nop 
.Lpf_1de6:
rjmp .Lpf_1e32
.Lpf_1de8:
lds r31, ApuNoiseReload8
.Lpf_1dec:
sts ApuNoiseDivider8, r31
.Lpf_1df0:
lds r0, ApuNoiseLfsr
.Lpf_1df4:
lds r31, ApuNoiseMode
.Lpf_1df8:
and r31, r31
.Lpf_1dfa:
brne .Lpf_1e0e
.Lpf_1dfc:
mov r31, r0
.Lpf_1dfe:
lsr r31
.Lpf_1e00:
eor r31, r0
.Lpf_1e02:
nop 
.Lpf_1e04:
nop 
.Lpf_1e06:
in r22,S240_SPI
out S240_SPI,r2
nop 
.Lpf_1e08:
nop 
.Lpf_1e0a:
bst r31, 0
.Lpf_1e0c:
rjmp .Lpf_1e20
.Lpf_1e0e:
mov r31, r0
.Lpf_1e10:
lsr r31
.Lpf_1e12:
lsr r31
.Lpf_1e14:
lsr r31
.Lpf_1e16:
in r22,S240_SPI
out S240_SPI,r2
lsr r31
.Lpf_1e18:
lsr r31
.Lpf_1e1a:
lsr r31
.Lpf_1e1c:
eor r31, r0
.Lpf_1e1e:
bst r31, 0
.Lpf_1e20:
lds r31, ApuNoiseLfsr+1
.Lpf_1e24:
lsr r31
.Lpf_1e26:
ror r0
.Lpf_1e28:
bld r31, 6
.Lpf_1e2a:
sts ApuNoiseLfsr, r0
.Lpf_1e2e:
sts ApuNoiseLfsr+1, r31
.Lpf_1e32:
lds r31, ApuNoiseAmp
.Lpf_1e36:
sbrs r0, 0
.Lpf_1e38:
add r30, r31
.Lpf_1e3a:
in r23,S240_SPI
out S240_SPI,r2
sbrc r0, 0
.Lpf_1e3c:
nop 
.Lpf_1e3e:
nop 
.Lpf_1e40:
nop 
.Lpf_1e42:
nop 
.Lpf_1e44:
nop 
.Lpf_1e46:
nop 
.Lpf_1e48:
rjmp .Lpf_1f00
.Lpf_1e4a:
push r30
.Lpf_1e4c:
in r21,S240_SPI
out S240_SPI,r2
lds r0, SpeechPacked
.Lpf_1e50:
add r0, r0
.Lpf_1e52:
breq .Lpf_1e7c
.Lpf_1e54:
nop 
.Lpf_1e56:
nop 
.Lpf_1e58:
nop 
.Lpf_1e5a:
nop 
.Lpf_1e5c:
nop 
.Lpf_1e5e:
nop 
.Lpf_1e60:
nop 
.Lpf_1e62:
nop 
.Lpf_1e64:
nop 
.Lpf_1e66:
nop 
.Lpf_1e68:
nop 
.Lpf_1e6a:
nop 
.Lpf_1e6c:
nop 
.Lpf_1e6e:
in r22,S240_SPI
out S240_SPI,r2
nop 
.Lpf_1e70:
nop 
.Lpf_1e72:
nop 
.Lpf_1e74:
nop 
.Lpf_1e76:
nop 
.Lpf_1e78:
nop 
.Lpf_1e7a:
rjmp .Lpf_1ea0
.Lpf_1e7c:
lds r30, SpeechRead
.Lpf_1e80:
cpi r30,SPEECH_BUFFER_BYTES
.Lpf_1e82:
brcc .Lpf_1ec2
.Lpf_1e84:
ldi r31, 0x00
.Lpf_1e86:
subi r30,lo8(-(SpeechBuffer))
.Lpf_1e88:
sbci r31,hi8(-(SpeechBuffer))
.Lpf_1e8a:
ld r0, Z
.Lpf_1e8c:
lds r30, SpeechRead
.Lpf_1e90:
inc r30
.Lpf_1e92:
in r22,S240_SPI
out S240_SPI,r2
sts SpeechRead, r30
.Lpf_1e96:
mov r31, r0
.Lpf_1e98:
and r31, r31
.Lpf_1e9a:
breq .Lpf_1eda
.Lpf_1e9c:
add r0, r0
.Lpf_1e9e:
rjmp .Lpf_1ea0
.Lpf_1ea0:
sts SpeechPacked, r0
.Lpf_1ea4:
ldi r31, 0x02
.Lpf_1ea6:
brcs .Lpf_1eaa
.Lpf_1ea8:
ldi r31, 0xFE
.Lpf_1eaa:
lds r0, SpeechLast
.Lpf_1eae:
add r31, r0
.Lpf_1eb0:
sts SpeechLast, r31
.Lpf_1eb4:
in r23,S240_SPI
out S240_SPI,r2
pop r30
.Lpf_1eb6:
add r30, r31
.Lpf_1eb8:
nop 
.Lpf_1eba:
nop 
.Lpf_1ebc:
nop 
.Lpf_1ebe:
nop 
.Lpf_1ec0:
rjmp .Lpf_1f00
.Lpf_1ec2:
nop 
.Lpf_1ec4:
nop 
.Lpf_1ec6:
nop 
.Lpf_1ec8:
nop 
.Lpf_1eca:
nop 
.Lpf_1ecc:
nop 
.Lpf_1ece:
nop 
.Lpf_1ed0:
in r22,S240_SPI
out S240_SPI,r2
nop 
.Lpf_1ed2:
nop 
.Lpf_1ed4:
nop 
.Lpf_1ed6:
nop 
.Lpf_1ed8:
rjmp .Lpf_1eda
.Lpf_1eda:
eor r31, r31
.Lpf_1edc:
sts SpeechEnabled, r31
.Lpf_1ee0:
sts SpeechLast, r31
.Lpf_1ee4:
pop r30
.Lpf_1ee6:
nop 
.Lpf_1ee8:
nop 
.Lpf_1eea:
nop 
.Lpf_1eec:
nop 
.Lpf_1eee:
nop 
.Lpf_1ef0:
in r23,S240_SPI
out S240_SPI,r2
nop 
.Lpf_1ef2:
nop 
.Lpf_1ef4:
nop 
.Lpf_1ef6:
nop 
.Lpf_1ef8:
nop 
.Lpf_1efa:
nop 
.Lpf_1efc:
nop 
.Lpf_1efe:
rjmp .Lpf_1f00
.Lpf_1f00:
sts ApuLastSample, r30
.Lpf_1f04:
ret 
.Lpf_1f22:
lds r0, ApuLastSample
.Lpf_1f26:
sts 0x00B3, r0
.Lpf_1f2a:
nop 
.Lpf_1f2c:
nop 
.Lpf_1f2e:
nop 
.Lpf_1f30:
nop 
.Lpf_1f32:
nop 
.Lpf_1f34:
out 0x2e, r12
.Lpf_1f36:
lds r0, 0x00C0
.Lpf_1f3a:
sbrs r0, 7
.Lpf_1f3c:
rjmp .Lpf_1f60
.Lpf_1f3e:
lds r0, 0x00C6
.Lpf_1f42:
lds r30, link_rx_head
.Lpf_1f46:
andi r30, 0x1F
.Lpf_1f48:
ldi r31, 0x00
.Lpf_1f4a:
subi r30,lo8(-(link_rx))
.Lpf_1f4c:
sbci r31,hi8(-(link_rx))
.Lpf_1f4e:
st Z, r0
.Lpf_1f50:
GAUNTLET_UART_ADVANCE r30
.Lpf_1f54:
.Lpf_1f56:
.Lpf_1f58:
out 0x2e, r7
.Lpf_1f5a:
sts link_rx_head, r30
.Lpf_1f5e:
rjmp .Lpf_1fa6
.Lpf_1f60:
nop 
.Lpf_1f62:
nop 
.Lpf_1f64:
nop 
.Lpf_1f66:
nop 
.Lpf_1f68:
nop 
.Lpf_1f6a:
nop 
.Lpf_1f6c:
nop 
.Lpf_1f6e:
nop 
.Lpf_1f70:
nop 
.Lpf_1f72:
nop 
.Lpf_1f74:
nop 
.Lpf_1f76:
nop 
.Lpf_1f78:
nop 
.Lpf_1f7a:
out 0x2e, r7
.Lpf_1f7c:
nop 
.Lpf_1f7e:
nop 
.Lpf_1f80:
rjmp .Lpf_1fa6
.Lpf_1f82:
nop 
.Lpf_1f84:
nop 
.Lpf_1f86:
nop 
.Lpf_1f88:
nop 
.Lpf_1f8a:
nop 
.Lpf_1f8c:
nop 
.Lpf_1f8e:
nop 
.Lpf_1f90:
nop 
.Lpf_1f92:
nop 
.Lpf_1f94:
nop 
.Lpf_1f96:
rjmp .Lpf_1fc6
.Lpf_1f98:
nop 
.Lpf_1f9a:
nop 
.Lpf_1f9c:
nop 
.Lpf_1f9e:
nop 
.Lpf_1fa0:
nop 
.Lpf_1fa2:
nop 
.Lpf_1fa4:
rjmp .Lpf_1fc6
.Lpf_1fa6:
lds r0, 0x00C0
.Lpf_1faa:
sbrs r0, 5
.Lpf_1fac:
rjmp .Lpf_1f82
.Lpf_1fae:
lds r30, link_tx_left
.Lpf_1fb2:
subi r30, 0x01
.Lpf_1fb4:
brcs .Lpf_1f98
.Lpf_1fb6:
sts link_tx_left, r30
.Lpf_1fba:
ldi r31, 0x00
.Lpf_1fbc:
subi r30,lo8(-(link_tx))
.Lpf_1fbe:
sbci r31,hi8(-(link_tx))
.Lpf_1fc0:
ld r0, Z
.Lpf_1fc2:
sts 0x00C6, r0
.Lpf_1fc6:
out 0x2e, r6
.Lpf_1fc8:
nop 
.Lpf_1fca:
nop 
.Lpf_1fcc:
rjmp .Lpf_1d0a
