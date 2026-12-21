/* Generated active-line SPI lookahead mixer. See tools/generate_prefetch_mixer.py. */
#include "speech_buffer.h"
#define S240_SPI _SFR_IO_ADDR(SPDR)
.section .text.w_mixer_0,"ax",@progbits
.global w_mixer_0
w_mixer_0:
cbi _SFR_IO_ADDR(PORTA),4
out S240_SPI,r11
cbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN
ldi ZL,2
rjmp .
call .Lwm0_1f22
lds ZL,sync_pulse
dec ZL
sts sync_pulse,ZL
ret
.Lwm0_1d0a:
ldi r30, 0x80
.Lwm0_1d0c:
lds r31, ApuPulse1PhaseLo
.Lwm0_1d10:
lds r0, ApuPulse1StepLo
.Lwm0_1d14:
add r31, r0
.Lwm0_1d16:
sts ApuPulse1PhaseLo, r31
.Lwm0_1d1a:
lds r31, ApuPulse1PhaseHi
.Lwm0_1d1e:
lds r0, ApuPulse1StepHi
.Lwm0_1d22:
out S240_SPI,r2
adc r31, r0
.Lwm0_1d24:
sts ApuPulse1PhaseHi, r31
.Lwm0_1d28:
lds r0, ApuPulse1DutyLimit
.Lwm0_1d2c:
cp r31, r0
.Lwm0_1d2e:
eor r0, r0
.Lwm0_1d30:
sbc r0, r0
.Lwm0_1d32:
lds r31, ApuPulse1Amp
.Lwm0_1d36:
and r31, r0
.Lwm0_1d38:
add r30, r31
.Lwm0_1d3a:
lds r31, ApuPulse2PhaseLo
.Lwm0_1d3e:
lds r0, ApuPulse2StepLo
.Lwm0_1d42:
add r31, r0
.Lwm0_1d44:
in r1,S240_SPI
out S240_SPI,r2
sts ApuPulse2PhaseLo, r31
.Lwm0_1d48:
lds r31, ApuPulse2PhaseHi
.Lwm0_1d4c:
lds r0, ApuPulse2StepHi
.Lwm0_1d50:
adc r31, r0
.Lwm0_1d52:
sts ApuPulse2PhaseHi, r31
.Lwm0_1d56:
lds r0, ApuPulse2DutyLimit
.Lwm0_1d5a:
cp r31, r0
.Lwm0_1d5c:
eor r0, r0
.Lwm0_1d5e:
sbc r0, r0
.Lwm0_1d60:
lds r31, ApuPulse2Amp
.Lwm0_1d64:
and r31, r0
.Lwm0_1d66:
in r15,S240_SPI
out S240_SPI,r2
add r30, r31
.Lwm0_1d68:
lds r31, ApuTriPhaseLo
.Lwm0_1d6c:
lds r0, ApuTriStepLo
.Lwm0_1d70:
add r31, r0
.Lwm0_1d72:
sts ApuTriPhaseLo, r31
.Lwm0_1d76:
lds r31, ApuTriPhaseHi
.Lwm0_1d7a:
lds r0, ApuTriStepHi
.Lwm0_1d7e:
adc r31, r0
.Lwm0_1d80:
sts ApuTriPhaseHi, r31
.Lwm0_1d84:
sbrc r31, 7
.Lwm0_1d86:
com r31
.Lwm0_1d88:
in r10,S240_SPI
out S240_SPI,r2
swap r31
.Lwm0_1d8a:
andi r31, 0x0F
.Lwm0_1d8c:
sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN /* Edge remains at cycle 127. */
subi r31, 0x08
.Lwm0_1d8e:
lds r0, ApuTriAmp
.Lwm0_1d92:
neg r0
.Lwm0_1d94:
sbc r0, r0
.Lwm0_1d96:
and r31, r0
.Lwm0_1d98:
add r30, r31
.Lwm0_1d9a:
.Lwm0_1d9c:
lds r31, SpeechEnabled
.Lwm0_1da0:
cpi r31, 0x01
.Lwm0_1da2:
brne .Lwm0_1da6
.Lwm0_1da4:
rjmp .Lwm0_1e4a
.Lwm0_1da6:
lds r31, ApuNoiseDivider8
.Lwm0_1daa:
dec r31
.Lwm0_1dac:
in r21,S240_SPI
out S240_SPI,r2
breq .Lwm0_1de8
.Lwm0_1dae:
sts ApuNoiseDivider8, r31
.Lwm0_1db2:
lds r0, ApuNoiseLfsr
.Lwm0_1db6:
nop 
.Lwm0_1db8:
nop 
.Lwm0_1dba:
nop 
.Lwm0_1dbc:
nop 
.Lwm0_1dbe:
nop 
.Lwm0_1dc0:
nop 
.Lwm0_1dc2:
nop 
.Lwm0_1dc4:
nop 
.Lwm0_1dc6:
nop 
.Lwm0_1dc8:
nop 
.Lwm0_1dca:
nop 
.Lwm0_1dcc:
nop 
.Lwm0_1dce:
in r22,S240_SPI
out S240_SPI,r2
nop 
.Lwm0_1dd0:
nop 
.Lwm0_1dd2:
nop 
.Lwm0_1dd4:
nop 
.Lwm0_1dd6:
nop 
.Lwm0_1dd8:
nop 
.Lwm0_1dda:
nop 
.Lwm0_1ddc:
nop 
.Lwm0_1dde:
nop 
.Lwm0_1de0:
nop 
.Lwm0_1de2:
nop 
.Lwm0_1de4:
nop 
.Lwm0_1de6:
rjmp .Lwm0_1e32
.Lwm0_1de8:
lds r31, ApuNoiseReload8
.Lwm0_1dec:
sts ApuNoiseDivider8, r31
.Lwm0_1df0:
lds r0, ApuNoiseLfsr
.Lwm0_1df4:
lds r31, ApuNoiseMode
.Lwm0_1df8:
and r31, r31
.Lwm0_1dfa:
brne .Lwm0_1e0e
.Lwm0_1dfc:
mov r31, r0
.Lwm0_1dfe:
lsr r31
.Lwm0_1e00:
eor r31, r0
.Lwm0_1e02:
nop 
.Lwm0_1e04:
nop 
.Lwm0_1e06:
in r22,S240_SPI
out S240_SPI,r2
nop 
.Lwm0_1e08:
nop 
.Lwm0_1e0a:
bst r31, 0
.Lwm0_1e0c:
rjmp .Lwm0_1e20
.Lwm0_1e0e:
mov r31, r0
.Lwm0_1e10:
lsr r31
.Lwm0_1e12:
lsr r31
.Lwm0_1e14:
lsr r31
.Lwm0_1e16:
in r22,S240_SPI
out S240_SPI,r2
lsr r31
.Lwm0_1e18:
lsr r31
.Lwm0_1e1a:
lsr r31
.Lwm0_1e1c:
eor r31, r0
.Lwm0_1e1e:
bst r31, 0
.Lwm0_1e20:
lds r31, ApuNoiseLfsr+1
.Lwm0_1e24:
lsr r31
.Lwm0_1e26:
ror r0
.Lwm0_1e28:
bld r31, 6
.Lwm0_1e2a:
sts ApuNoiseLfsr, r0
.Lwm0_1e2e:
sts ApuNoiseLfsr+1, r31
.Lwm0_1e32:
lds r31, ApuNoiseAmp
.Lwm0_1e36:
sbrs r0, 0
.Lwm0_1e38:
add r30, r31
.Lwm0_1e3a:
in r23,S240_SPI
out S240_SPI,r2
sbrc r0, 0
.Lwm0_1e3c:
nop 
.Lwm0_1e3e:
nop 
.Lwm0_1e40:
nop 
.Lwm0_1e42:
nop 
.Lwm0_1e44:
nop 
.Lwm0_1e46:
nop 
.Lwm0_1e48:
rjmp .Lwm0_1f00
.Lwm0_1e4a:
push r30
.Lwm0_1e4c:
in r21,S240_SPI
out S240_SPI,r2
lds r0, SpeechPacked
.Lwm0_1e50:
add r0, r0
.Lwm0_1e52:
breq .Lwm0_1e7c
.Lwm0_1e54:
nop 
.Lwm0_1e56:
nop 
.Lwm0_1e58:
nop 
.Lwm0_1e5a:
nop 
.Lwm0_1e5c:
nop 
.Lwm0_1e5e:
nop 
.Lwm0_1e60:
nop 
.Lwm0_1e62:
nop 
.Lwm0_1e64:
nop 
.Lwm0_1e66:
nop 
.Lwm0_1e68:
nop 
.Lwm0_1e6a:
nop 
.Lwm0_1e6c:
nop 
.Lwm0_1e6e:
in r22,S240_SPI
out S240_SPI,r2
nop 
.Lwm0_1e70:
nop 
.Lwm0_1e72:
nop 
.Lwm0_1e74:
nop 
.Lwm0_1e76:
nop 
.Lwm0_1e78:
nop 
.Lwm0_1e7a:
rjmp .Lwm0_1ea0
.Lwm0_1e7c:
lds r30, SpeechRead
.Lwm0_1e80:
cpi r30,SPEECH_BUFFER_BYTES
.Lwm0_1e82:
brcc .Lwm0_1ec2
.Lwm0_1e84:
ldi r31, 0x00
.Lwm0_1e86:
subi r30,lo8(-(SpeechBuffer))
.Lwm0_1e88:
sbci r31,hi8(-(SpeechBuffer))
.Lwm0_1e8a:
ld r0, Z
.Lwm0_1e8c:
lds r30, SpeechRead
.Lwm0_1e90:
inc r30
.Lwm0_1e92:
in r22,S240_SPI
out S240_SPI,r2
sts SpeechRead, r30
.Lwm0_1e96:
mov r31, r0
.Lwm0_1e98:
and r31, r31
.Lwm0_1e9a:
breq .Lwm0_1eda
.Lwm0_1e9c:
add r0, r0
.Lwm0_1e9e:
rjmp .Lwm0_1ea0
.Lwm0_1ea0:
sts SpeechPacked, r0
.Lwm0_1ea4:
ldi r31, 0x02
.Lwm0_1ea6:
brcs .Lwm0_1eaa
.Lwm0_1ea8:
ldi r31, 0xFE
.Lwm0_1eaa:
lds r0, SpeechLast
.Lwm0_1eae:
add r31, r0
.Lwm0_1eb0:
sts SpeechLast, r31
.Lwm0_1eb4:
in r23,S240_SPI
out S240_SPI,r2
pop r30
.Lwm0_1eb6:
add r30, r31
.Lwm0_1eb8:
nop 
.Lwm0_1eba:
nop 
.Lwm0_1ebc:
nop 
.Lwm0_1ebe:
nop 
.Lwm0_1ec0:
rjmp .Lwm0_1f00
.Lwm0_1ec2:
nop 
.Lwm0_1ec4:
nop 
.Lwm0_1ec6:
nop 
.Lwm0_1ec8:
nop 
.Lwm0_1eca:
nop 
.Lwm0_1ecc:
nop 
.Lwm0_1ece:
nop 
.Lwm0_1ed0:
in r22,S240_SPI
out S240_SPI,r2
nop 
.Lwm0_1ed2:
nop 
.Lwm0_1ed4:
nop 
.Lwm0_1ed6:
nop 
.Lwm0_1ed8:
rjmp .Lwm0_1eda
.Lwm0_1eda:
eor r31, r31
.Lwm0_1edc:
sts SpeechEnabled, r31
.Lwm0_1ee0:
sts SpeechLast, r31
.Lwm0_1ee4:
pop r30
.Lwm0_1ee6:
nop 
.Lwm0_1ee8:
nop 
.Lwm0_1eea:
nop 
.Lwm0_1eec:
nop 
.Lwm0_1eee:
nop 
.Lwm0_1ef0:
in r23,S240_SPI
out S240_SPI,r2
nop 
.Lwm0_1ef2:
nop 
.Lwm0_1ef4:
nop 
.Lwm0_1ef6:
nop 
.Lwm0_1ef8:
nop 
.Lwm0_1efa:
nop 
.Lwm0_1efc:
nop 
.Lwm0_1efe:
rjmp .Lwm0_1f00
.Lwm0_1f00:
sts ApuLastSample, r30
.Lwm0_1f04:
ret 
.Lwm0_1f22:
lds r0, ApuLastSample
.Lwm0_1f26:
sts 0x00B3, r0
.Lwm0_1f2a:
nop 
.Lwm0_1f2c:
nop 
.Lwm0_1f2e:
nop 
.Lwm0_1f30:
nop 
.Lwm0_1f32:
nop 
.Lwm0_1f34:
out 0x2e, r12
.Lwm0_1f36:
lds r0, 0x00C0
.Lwm0_1f3a:
sbrs r0, 7
.Lwm0_1f3c:
rjmp .Lwm0_1f60
.Lwm0_1f3e:
lds r0, 0x00C6
.Lwm0_1f42:
lds r30, link_rx_head
.Lwm0_1f46:
andi r30, 0x1F
.Lwm0_1f48:
ldi r31, 0x00
.Lwm0_1f4a:
subi r30,lo8(-(link_rx))
.Lwm0_1f4c:
sbci r31,hi8(-(link_rx))
.Lwm0_1f4e:
st Z, r0
.Lwm0_1f50:
GAUNTLET_UART_ADVANCE r30
.Lwm0_1f54:
.Lwm0_1f56:
.Lwm0_1f58:
out 0x2e, r7
.Lwm0_1f5a:
sts link_rx_head, r30
.Lwm0_1f5e:
rjmp .Lwm0_1fa6
.Lwm0_1f60:
nop 
.Lwm0_1f62:
nop 
.Lwm0_1f64:
nop 
.Lwm0_1f66:
nop 
.Lwm0_1f68:
nop 
.Lwm0_1f6a:
nop 
.Lwm0_1f6c:
nop 
.Lwm0_1f6e:
nop 
.Lwm0_1f70:
nop 
.Lwm0_1f72:
nop 
.Lwm0_1f74:
nop 
.Lwm0_1f76:
nop 
.Lwm0_1f78:
nop 
.Lwm0_1f7a:
out 0x2e, r7
.Lwm0_1f7c:
nop 
.Lwm0_1f7e:
nop 
.Lwm0_1f80:
rjmp .Lwm0_1fa6
.Lwm0_1f82:
nop 
.Lwm0_1f84:
nop 
.Lwm0_1f86:
nop 
.Lwm0_1f88:
nop 
.Lwm0_1f8a:
nop 
.Lwm0_1f8c:
nop 
.Lwm0_1f8e:
nop 
.Lwm0_1f90:
nop 
.Lwm0_1f92:
nop 
.Lwm0_1f94:
nop 
.Lwm0_1f96:
rjmp .Lwm0_1fc6
.Lwm0_1f98:
nop 
.Lwm0_1f9a:
nop 
.Lwm0_1f9c:
nop 
.Lwm0_1f9e:
nop 
.Lwm0_1fa0:
nop 
.Lwm0_1fa2:
nop 
.Lwm0_1fa4:
rjmp .Lwm0_1fc6
.Lwm0_1fa6:
lds r0, 0x00C0
.Lwm0_1faa:
sbrs r0, 5
.Lwm0_1fac:
rjmp .Lwm0_1f82
.Lwm0_1fae:
lds r30, link_tx_left
.Lwm0_1fb2:
subi r30, 0x01
.Lwm0_1fb4:
brcs .Lwm0_1f98
.Lwm0_1fb6:
sts link_tx_left, r30
.Lwm0_1fba:
ldi r31, 0x00
.Lwm0_1fbc:
subi r30,lo8(-(link_tx))
.Lwm0_1fbe:
sbci r31,hi8(-(link_tx))
.Lwm0_1fc0:
ld r0, Z
.Lwm0_1fc2:
sts 0x00C6, r0
.Lwm0_1fc6:
out 0x2e, r6
.Lwm0_1fc8:
nop 
.Lwm0_1fca:
nop 
.Lwm0_1fcc:
rjmp .Lwm0_1d0a

/* Generated active-line SPI lookahead mixer. See tools/generate_prefetch_mixer.py. */
#include "speech_buffer.h"
#define S240_SPI _SFR_IO_ADDR(SPDR)
.section .text.w_mixer_2,"ax",@progbits
.global w_mixer_2
w_mixer_2:
cbi _SFR_IO_ADDR(PORTA),4
out S240_SPI,r11
cbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN
ldi ZL,2
rjmp .
call .Lwm2_1f22
lds ZL,sync_pulse
dec ZL
sts sync_pulse,ZL
ret
.Lwm2_1d0a:
ldi r30, 0x80
.Lwm2_1d0c:
lds r31, ApuPulse1PhaseLo
.Lwm2_1d10:
lds r0, ApuPulse1StepLo
.Lwm2_1d14:
add r31, r0
.Lwm2_1d16:
sts ApuPulse1PhaseLo, r31
.Lwm2_1d1a:
lds r31, ApuPulse1PhaseHi
.Lwm2_1d1e:
lds r0, ApuPulse1StepHi
.Lwm2_1d22:
out S240_SPI,r2
adc r31, r0
.Lwm2_1d24:
sts ApuPulse1PhaseHi, r31
.Lwm2_1d28:
lds r0, ApuPulse1DutyLimit
.Lwm2_1d2c:
cp r31, r0
.Lwm2_1d2e:
eor r0, r0
.Lwm2_1d30:
sbc r0, r0
.Lwm2_1d32:
lds r31, ApuPulse1Amp
.Lwm2_1d36:
and r31, r0
.Lwm2_1d38:
add r30, r31
.Lwm2_1d3a:
lds r31, ApuPulse2PhaseLo
.Lwm2_1d3e:
lds r0, ApuPulse2StepLo
.Lwm2_1d42:
add r31, r0
.Lwm2_1d44:
in r10,S240_SPI
out S240_SPI,r2
sts ApuPulse2PhaseLo, r31
.Lwm2_1d48:
lds r31, ApuPulse2PhaseHi
.Lwm2_1d4c:
lds r0, ApuPulse2StepHi
.Lwm2_1d50:
adc r31, r0
.Lwm2_1d52:
sts ApuPulse2PhaseHi, r31
.Lwm2_1d56:
lds r0, ApuPulse2DutyLimit
.Lwm2_1d5a:
cp r31, r0
.Lwm2_1d5c:
eor r0, r0
.Lwm2_1d5e:
sbc r0, r0
.Lwm2_1d60:
lds r31, ApuPulse2Amp
.Lwm2_1d64:
and r31, r0
.Lwm2_1d66:
in r21,S240_SPI
out S240_SPI,r2
add r30, r31
.Lwm2_1d68:
lds r31, ApuTriPhaseLo
.Lwm2_1d6c:
lds r0, ApuTriStepLo
.Lwm2_1d70:
add r31, r0
.Lwm2_1d72:
sts ApuTriPhaseLo, r31
.Lwm2_1d76:
lds r31, ApuTriPhaseHi
.Lwm2_1d7a:
lds r0, ApuTriStepHi
.Lwm2_1d7e:
adc r31, r0
.Lwm2_1d80:
sts ApuTriPhaseHi, r31
.Lwm2_1d84:
sbrc r31, 7
.Lwm2_1d86:
com r31
.Lwm2_1d88:
in r22,S240_SPI
out S240_SPI,r2
swap r31
.Lwm2_1d8a:
andi r31, 0x0F
.Lwm2_1d8c:
sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN /* Edge remains at cycle 127. */
subi r31, 0x08
.Lwm2_1d8e:
lds r0, ApuTriAmp
.Lwm2_1d92:
neg r0
.Lwm2_1d94:
sbc r0, r0
.Lwm2_1d96:
and r31, r0
.Lwm2_1d98:
add r30, r31
.Lwm2_1d9a:
.Lwm2_1d9c:
lds r31, SpeechEnabled
.Lwm2_1da0:
cpi r31, 0x01
.Lwm2_1da2:
brne .Lwm2_1da6
.Lwm2_1da4:
rjmp .Lwm2_1e4a
.Lwm2_1da6:
lds r31, ApuNoiseDivider8
.Lwm2_1daa:
dec r31
.Lwm2_1dac:
in r23,S240_SPI
out S240_SPI,r2
breq .Lwm2_1de8
.Lwm2_1dae:
sts ApuNoiseDivider8, r31
.Lwm2_1db2:
lds r0, ApuNoiseLfsr
.Lwm2_1db6:
nop 
.Lwm2_1db8:
nop 
.Lwm2_1dba:
nop 
.Lwm2_1dbc:
nop 
.Lwm2_1dbe:
nop 
.Lwm2_1dc0:
nop 
.Lwm2_1dc2:
nop 
.Lwm2_1dc4:
nop 
.Lwm2_1dc6:
nop 
.Lwm2_1dc8:
nop 
.Lwm2_1dca:
nop 
.Lwm2_1dcc:
nop 
.Lwm2_1dce:
in r1,S240_SPI
out S240_SPI,r2
nop 
.Lwm2_1dd0:
nop 
.Lwm2_1dd2:
nop 
.Lwm2_1dd4:
nop 
.Lwm2_1dd6:
nop 
.Lwm2_1dd8:
nop 
.Lwm2_1dda:
nop 
.Lwm2_1ddc:
nop 
.Lwm2_1dde:
nop 
.Lwm2_1de0:
nop 
.Lwm2_1de2:
nop 
.Lwm2_1de4:
nop 
.Lwm2_1de6:
rjmp .Lwm2_1e32
.Lwm2_1de8:
lds r31, ApuNoiseReload8
.Lwm2_1dec:
sts ApuNoiseDivider8, r31
.Lwm2_1df0:
lds r0, ApuNoiseLfsr
.Lwm2_1df4:
lds r31, ApuNoiseMode
.Lwm2_1df8:
and r31, r31
.Lwm2_1dfa:
brne .Lwm2_1e0e
.Lwm2_1dfc:
mov r31, r0
.Lwm2_1dfe:
lsr r31
.Lwm2_1e00:
eor r31, r0
.Lwm2_1e02:
nop 
.Lwm2_1e04:
nop 
.Lwm2_1e06:
in r1,S240_SPI
out S240_SPI,r2
nop 
.Lwm2_1e08:
nop 
.Lwm2_1e0a:
bst r31, 0
.Lwm2_1e0c:
rjmp .Lwm2_1e20
.Lwm2_1e0e:
mov r31, r0
.Lwm2_1e10:
lsr r31
.Lwm2_1e12:
lsr r31
.Lwm2_1e14:
lsr r31
.Lwm2_1e16:
in r1,S240_SPI
out S240_SPI,r2
lsr r31
.Lwm2_1e18:
lsr r31
.Lwm2_1e1a:
lsr r31
.Lwm2_1e1c:
eor r31, r0
.Lwm2_1e1e:
bst r31, 0
.Lwm2_1e20:
lds r31, ApuNoiseLfsr+1
.Lwm2_1e24:
lsr r31
.Lwm2_1e26:
ror r0
.Lwm2_1e28:
bld r31, 6
.Lwm2_1e2a:
sts ApuNoiseLfsr, r0
.Lwm2_1e2e:
sts ApuNoiseLfsr+1, r31
.Lwm2_1e32:
lds r31, ApuNoiseAmp
.Lwm2_1e36:
sbrs r0, 0
.Lwm2_1e38:
add r30, r31
.Lwm2_1e3a:
in r15,S240_SPI
out S240_SPI,r2
sbrc r0, 0
.Lwm2_1e3c:
nop 
.Lwm2_1e3e:
nop 
.Lwm2_1e40:
nop 
.Lwm2_1e42:
nop 
.Lwm2_1e44:
nop 
.Lwm2_1e46:
nop 
.Lwm2_1e48:
rjmp .Lwm2_1f00
.Lwm2_1e4a:
push r30
.Lwm2_1e4c:
in r23,S240_SPI
out S240_SPI,r2
lds r0, SpeechPacked
.Lwm2_1e50:
add r0, r0
.Lwm2_1e52:
breq .Lwm2_1e7c
.Lwm2_1e54:
nop 
.Lwm2_1e56:
nop 
.Lwm2_1e58:
nop 
.Lwm2_1e5a:
nop 
.Lwm2_1e5c:
nop 
.Lwm2_1e5e:
nop 
.Lwm2_1e60:
nop 
.Lwm2_1e62:
nop 
.Lwm2_1e64:
nop 
.Lwm2_1e66:
nop 
.Lwm2_1e68:
nop 
.Lwm2_1e6a:
nop 
.Lwm2_1e6c:
nop 
.Lwm2_1e6e:
in r1,S240_SPI
out S240_SPI,r2
nop 
.Lwm2_1e70:
nop 
.Lwm2_1e72:
nop 
.Lwm2_1e74:
nop 
.Lwm2_1e76:
nop 
.Lwm2_1e78:
nop 
.Lwm2_1e7a:
rjmp .Lwm2_1ea0
.Lwm2_1e7c:
lds r30, SpeechRead
.Lwm2_1e80:
cpi r30,SPEECH_BUFFER_BYTES
.Lwm2_1e82:
brcc .Lwm2_1ec2
.Lwm2_1e84:
ldi r31, 0x00
.Lwm2_1e86:
subi r30,lo8(-(SpeechBuffer))
.Lwm2_1e88:
sbci r31,hi8(-(SpeechBuffer))
.Lwm2_1e8a:
ld r0, Z
.Lwm2_1e8c:
lds r30, SpeechRead
.Lwm2_1e90:
inc r30
.Lwm2_1e92:
in r1,S240_SPI
out S240_SPI,r2
sts SpeechRead, r30
.Lwm2_1e96:
mov r31, r0
.Lwm2_1e98:
and r31, r31
.Lwm2_1e9a:
breq .Lwm2_1eda
.Lwm2_1e9c:
add r0, r0
.Lwm2_1e9e:
rjmp .Lwm2_1ea0
.Lwm2_1ea0:
sts SpeechPacked, r0
.Lwm2_1ea4:
ldi r31, 0x02
.Lwm2_1ea6:
brcs .Lwm2_1eaa
.Lwm2_1ea8:
ldi r31, 0xFE
.Lwm2_1eaa:
lds r0, SpeechLast
.Lwm2_1eae:
add r31, r0
.Lwm2_1eb0:
sts SpeechLast, r31
.Lwm2_1eb4:
in r15,S240_SPI
out S240_SPI,r2
pop r30
.Lwm2_1eb6:
add r30, r31
.Lwm2_1eb8:
nop 
.Lwm2_1eba:
nop 
.Lwm2_1ebc:
nop 
.Lwm2_1ebe:
nop 
.Lwm2_1ec0:
rjmp .Lwm2_1f00
.Lwm2_1ec2:
nop 
.Lwm2_1ec4:
nop 
.Lwm2_1ec6:
nop 
.Lwm2_1ec8:
nop 
.Lwm2_1eca:
nop 
.Lwm2_1ecc:
nop 
.Lwm2_1ece:
nop 
.Lwm2_1ed0:
in r1,S240_SPI
out S240_SPI,r2
nop 
.Lwm2_1ed2:
nop 
.Lwm2_1ed4:
nop 
.Lwm2_1ed6:
nop 
.Lwm2_1ed8:
rjmp .Lwm2_1eda
.Lwm2_1eda:
eor r31, r31
.Lwm2_1edc:
sts SpeechEnabled, r31
.Lwm2_1ee0:
sts SpeechLast, r31
.Lwm2_1ee4:
pop r30
.Lwm2_1ee6:
nop 
.Lwm2_1ee8:
nop 
.Lwm2_1eea:
nop 
.Lwm2_1eec:
nop 
.Lwm2_1eee:
nop 
.Lwm2_1ef0:
in r15,S240_SPI
out S240_SPI,r2
nop 
.Lwm2_1ef2:
nop 
.Lwm2_1ef4:
nop 
.Lwm2_1ef6:
nop 
.Lwm2_1ef8:
nop 
.Lwm2_1efa:
nop 
.Lwm2_1efc:
nop 
.Lwm2_1efe:
rjmp .Lwm2_1f00
.Lwm2_1f00:
sts ApuLastSample, r30
.Lwm2_1f04:
ret 
.Lwm2_1f22:
lds r0, ApuLastSample
.Lwm2_1f26:
sts 0x00B3, r0
.Lwm2_1f2a:
nop 
.Lwm2_1f2c:
nop 
.Lwm2_1f2e:
nop 
.Lwm2_1f30:
nop 
.Lwm2_1f32:
nop 
.Lwm2_1f34:
out 0x2e, r12
.Lwm2_1f36:
lds r0, 0x00C0
.Lwm2_1f3a:
sbrs r0, 7
.Lwm2_1f3c:
rjmp .Lwm2_1f60
.Lwm2_1f3e:
lds r0, 0x00C6
.Lwm2_1f42:
lds r30, link_rx_head
.Lwm2_1f46:
andi r30, 0x1F
.Lwm2_1f48:
ldi r31, 0x00
.Lwm2_1f4a:
subi r30,lo8(-(link_rx))
.Lwm2_1f4c:
sbci r31,hi8(-(link_rx))
.Lwm2_1f4e:
st Z, r0
.Lwm2_1f50:
GAUNTLET_UART_ADVANCE r30
.Lwm2_1f54:
.Lwm2_1f56:
.Lwm2_1f58:
out 0x2e, r7
.Lwm2_1f5a:
sts link_rx_head, r30
.Lwm2_1f5e:
rjmp .Lwm2_1fa6
.Lwm2_1f60:
nop 
.Lwm2_1f62:
nop 
.Lwm2_1f64:
nop 
.Lwm2_1f66:
nop 
.Lwm2_1f68:
nop 
.Lwm2_1f6a:
nop 
.Lwm2_1f6c:
nop 
.Lwm2_1f6e:
nop 
.Lwm2_1f70:
nop 
.Lwm2_1f72:
nop 
.Lwm2_1f74:
nop 
.Lwm2_1f76:
nop 
.Lwm2_1f78:
nop 
.Lwm2_1f7a:
out 0x2e, r7
.Lwm2_1f7c:
nop 
.Lwm2_1f7e:
nop 
.Lwm2_1f80:
rjmp .Lwm2_1fa6
.Lwm2_1f82:
nop 
.Lwm2_1f84:
nop 
.Lwm2_1f86:
nop 
.Lwm2_1f88:
nop 
.Lwm2_1f8a:
nop 
.Lwm2_1f8c:
nop 
.Lwm2_1f8e:
nop 
.Lwm2_1f90:
nop 
.Lwm2_1f92:
nop 
.Lwm2_1f94:
nop 
.Lwm2_1f96:
rjmp .Lwm2_1fc6
.Lwm2_1f98:
nop 
.Lwm2_1f9a:
nop 
.Lwm2_1f9c:
nop 
.Lwm2_1f9e:
nop 
.Lwm2_1fa0:
nop 
.Lwm2_1fa2:
nop 
.Lwm2_1fa4:
rjmp .Lwm2_1fc6
.Lwm2_1fa6:
lds r0, 0x00C0
.Lwm2_1faa:
sbrs r0, 5
.Lwm2_1fac:
rjmp .Lwm2_1f82
.Lwm2_1fae:
lds r30, link_tx_left
.Lwm2_1fb2:
subi r30, 0x01
.Lwm2_1fb4:
brcs .Lwm2_1f98
.Lwm2_1fb6:
sts link_tx_left, r30
.Lwm2_1fba:
ldi r31, 0x00
.Lwm2_1fbc:
subi r30,lo8(-(link_tx))
.Lwm2_1fbe:
sbci r31,hi8(-(link_tx))
.Lwm2_1fc0:
ld r0, Z
.Lwm2_1fc2:
sts 0x00C6, r0
.Lwm2_1fc6:
out 0x2e, r6
.Lwm2_1fc8:
nop 
.Lwm2_1fca:
nop 
.Lwm2_1fcc:
rjmp .Lwm2_1d0a

/* Generated active-line SPI lookahead mixer. See tools/generate_prefetch_mixer.py. */
#include "speech_buffer.h"
#define S240_SPI _SFR_IO_ADDR(SPDR)
.section .text.w_mixer_4,"ax",@progbits
.global w_mixer_4
w_mixer_4:
cbi _SFR_IO_ADDR(PORTA),4
out S240_SPI,r11
cbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN
ldi ZL,2
rjmp .
call .Lwm4_1f22
lds ZL,sync_pulse
dec ZL
sts sync_pulse,ZL
ret
.Lwm4_1d0a:
ldi r30, 0x80
.Lwm4_1d0c:
lds r31, ApuPulse1PhaseLo
.Lwm4_1d10:
lds r0, ApuPulse1StepLo
.Lwm4_1d14:
add r31, r0
.Lwm4_1d16:
sts ApuPulse1PhaseLo, r31
.Lwm4_1d1a:
lds r31, ApuPulse1PhaseHi
.Lwm4_1d1e:
lds r0, ApuPulse1StepHi
.Lwm4_1d22:
out S240_SPI,r2
adc r31, r0
.Lwm4_1d24:
sts ApuPulse1PhaseHi, r31
.Lwm4_1d28:
lds r0, ApuPulse1DutyLimit
.Lwm4_1d2c:
cp r31, r0
.Lwm4_1d2e:
eor r0, r0
.Lwm4_1d30:
sbc r0, r0
.Lwm4_1d32:
lds r31, ApuPulse1Amp
.Lwm4_1d36:
and r31, r0
.Lwm4_1d38:
add r30, r31
.Lwm4_1d3a:
lds r31, ApuPulse2PhaseLo
.Lwm4_1d3e:
lds r0, ApuPulse2StepLo
.Lwm4_1d42:
add r31, r0
.Lwm4_1d44:
in r22,S240_SPI
out S240_SPI,r2
sts ApuPulse2PhaseLo, r31
.Lwm4_1d48:
lds r31, ApuPulse2PhaseHi
.Lwm4_1d4c:
lds r0, ApuPulse2StepHi
.Lwm4_1d50:
adc r31, r0
.Lwm4_1d52:
sts ApuPulse2PhaseHi, r31
.Lwm4_1d56:
lds r0, ApuPulse2DutyLimit
.Lwm4_1d5a:
cp r31, r0
.Lwm4_1d5c:
eor r0, r0
.Lwm4_1d5e:
sbc r0, r0
.Lwm4_1d60:
lds r31, ApuPulse2Amp
.Lwm4_1d64:
and r31, r0
.Lwm4_1d66:
in r23,S240_SPI
out S240_SPI,r2
add r30, r31
.Lwm4_1d68:
lds r31, ApuTriPhaseLo
.Lwm4_1d6c:
lds r0, ApuTriStepLo
.Lwm4_1d70:
add r31, r0
.Lwm4_1d72:
sts ApuTriPhaseLo, r31
.Lwm4_1d76:
lds r31, ApuTriPhaseHi
.Lwm4_1d7a:
lds r0, ApuTriStepHi
.Lwm4_1d7e:
adc r31, r0
.Lwm4_1d80:
sts ApuTriPhaseHi, r31
.Lwm4_1d84:
sbrc r31, 7
.Lwm4_1d86:
com r31
.Lwm4_1d88:
in r1,S240_SPI
out S240_SPI,r2
swap r31
.Lwm4_1d8a:
andi r31, 0x0F
.Lwm4_1d8c:
sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN /* Edge remains at cycle 127. */
subi r31, 0x08
.Lwm4_1d8e:
lds r0, ApuTriAmp
.Lwm4_1d92:
neg r0
.Lwm4_1d94:
sbc r0, r0
.Lwm4_1d96:
and r31, r0
.Lwm4_1d98:
add r30, r31
.Lwm4_1d9a:
.Lwm4_1d9c:
lds r31, SpeechEnabled
.Lwm4_1da0:
cpi r31, 0x01
.Lwm4_1da2:
brne .Lwm4_1da6
.Lwm4_1da4:
rjmp .Lwm4_1e4a
.Lwm4_1da6:
lds r31, ApuNoiseDivider8
.Lwm4_1daa:
dec r31
.Lwm4_1dac:
in r15,S240_SPI
out S240_SPI,r2
breq .Lwm4_1de8
.Lwm4_1dae:
sts ApuNoiseDivider8, r31
.Lwm4_1db2:
lds r0, ApuNoiseLfsr
.Lwm4_1db6:
nop 
.Lwm4_1db8:
nop 
.Lwm4_1dba:
nop 
.Lwm4_1dbc:
nop 
.Lwm4_1dbe:
nop 
.Lwm4_1dc0:
nop 
.Lwm4_1dc2:
nop 
.Lwm4_1dc4:
nop 
.Lwm4_1dc6:
nop 
.Lwm4_1dc8:
nop 
.Lwm4_1dca:
nop 
.Lwm4_1dcc:
nop 
.Lwm4_1dce:
in r10,S240_SPI
out S240_SPI,r2
nop 
.Lwm4_1dd0:
nop 
.Lwm4_1dd2:
nop 
.Lwm4_1dd4:
nop 
.Lwm4_1dd6:
nop 
.Lwm4_1dd8:
nop 
.Lwm4_1dda:
nop 
.Lwm4_1ddc:
nop 
.Lwm4_1dde:
nop 
.Lwm4_1de0:
nop 
.Lwm4_1de2:
nop 
.Lwm4_1de4:
nop 
.Lwm4_1de6:
rjmp .Lwm4_1e32
.Lwm4_1de8:
lds r31, ApuNoiseReload8
.Lwm4_1dec:
sts ApuNoiseDivider8, r31
.Lwm4_1df0:
lds r0, ApuNoiseLfsr
.Lwm4_1df4:
lds r31, ApuNoiseMode
.Lwm4_1df8:
and r31, r31
.Lwm4_1dfa:
brne .Lwm4_1e0e
.Lwm4_1dfc:
mov r31, r0
.Lwm4_1dfe:
lsr r31
.Lwm4_1e00:
eor r31, r0
.Lwm4_1e02:
nop 
.Lwm4_1e04:
nop 
.Lwm4_1e06:
in r10,S240_SPI
out S240_SPI,r2
nop 
.Lwm4_1e08:
nop 
.Lwm4_1e0a:
bst r31, 0
.Lwm4_1e0c:
rjmp .Lwm4_1e20
.Lwm4_1e0e:
mov r31, r0
.Lwm4_1e10:
lsr r31
.Lwm4_1e12:
lsr r31
.Lwm4_1e14:
lsr r31
.Lwm4_1e16:
in r10,S240_SPI
out S240_SPI,r2
lsr r31
.Lwm4_1e18:
lsr r31
.Lwm4_1e1a:
lsr r31
.Lwm4_1e1c:
eor r31, r0
.Lwm4_1e1e:
bst r31, 0
.Lwm4_1e20:
lds r31, ApuNoiseLfsr+1
.Lwm4_1e24:
lsr r31
.Lwm4_1e26:
ror r0
.Lwm4_1e28:
bld r31, 6
.Lwm4_1e2a:
sts ApuNoiseLfsr, r0
.Lwm4_1e2e:
sts ApuNoiseLfsr+1, r31
.Lwm4_1e32:
lds r31, ApuNoiseAmp
.Lwm4_1e36:
sbrs r0, 0
.Lwm4_1e38:
add r30, r31
.Lwm4_1e3a:
in r21,S240_SPI
out S240_SPI,r2
sbrc r0, 0
.Lwm4_1e3c:
nop 
.Lwm4_1e3e:
nop 
.Lwm4_1e40:
nop 
.Lwm4_1e42:
nop 
.Lwm4_1e44:
nop 
.Lwm4_1e46:
nop 
.Lwm4_1e48:
rjmp .Lwm4_1f00
.Lwm4_1e4a:
push r30
.Lwm4_1e4c:
in r15,S240_SPI
out S240_SPI,r2
lds r0, SpeechPacked
.Lwm4_1e50:
add r0, r0
.Lwm4_1e52:
breq .Lwm4_1e7c
.Lwm4_1e54:
nop 
.Lwm4_1e56:
nop 
.Lwm4_1e58:
nop 
.Lwm4_1e5a:
nop 
.Lwm4_1e5c:
nop 
.Lwm4_1e5e:
nop 
.Lwm4_1e60:
nop 
.Lwm4_1e62:
nop 
.Lwm4_1e64:
nop 
.Lwm4_1e66:
nop 
.Lwm4_1e68:
nop 
.Lwm4_1e6a:
nop 
.Lwm4_1e6c:
nop 
.Lwm4_1e6e:
in r10,S240_SPI
out S240_SPI,r2
nop 
.Lwm4_1e70:
nop 
.Lwm4_1e72:
nop 
.Lwm4_1e74:
nop 
.Lwm4_1e76:
nop 
.Lwm4_1e78:
nop 
.Lwm4_1e7a:
rjmp .Lwm4_1ea0
.Lwm4_1e7c:
lds r30, SpeechRead
.Lwm4_1e80:
cpi r30,SPEECH_BUFFER_BYTES
.Lwm4_1e82:
brcc .Lwm4_1ec2
.Lwm4_1e84:
ldi r31, 0x00
.Lwm4_1e86:
subi r30,lo8(-(SpeechBuffer))
.Lwm4_1e88:
sbci r31,hi8(-(SpeechBuffer))
.Lwm4_1e8a:
ld r0, Z
.Lwm4_1e8c:
lds r30, SpeechRead
.Lwm4_1e90:
inc r30
.Lwm4_1e92:
in r10,S240_SPI
out S240_SPI,r2
sts SpeechRead, r30
.Lwm4_1e96:
mov r31, r0
.Lwm4_1e98:
and r31, r31
.Lwm4_1e9a:
breq .Lwm4_1eda
.Lwm4_1e9c:
add r0, r0
.Lwm4_1e9e:
rjmp .Lwm4_1ea0
.Lwm4_1ea0:
sts SpeechPacked, r0
.Lwm4_1ea4:
ldi r31, 0x02
.Lwm4_1ea6:
brcs .Lwm4_1eaa
.Lwm4_1ea8:
ldi r31, 0xFE
.Lwm4_1eaa:
lds r0, SpeechLast
.Lwm4_1eae:
add r31, r0
.Lwm4_1eb0:
sts SpeechLast, r31
.Lwm4_1eb4:
in r21,S240_SPI
out S240_SPI,r2
pop r30
.Lwm4_1eb6:
add r30, r31
.Lwm4_1eb8:
nop 
.Lwm4_1eba:
nop 
.Lwm4_1ebc:
nop 
.Lwm4_1ebe:
nop 
.Lwm4_1ec0:
rjmp .Lwm4_1f00
.Lwm4_1ec2:
nop 
.Lwm4_1ec4:
nop 
.Lwm4_1ec6:
nop 
.Lwm4_1ec8:
nop 
.Lwm4_1eca:
nop 
.Lwm4_1ecc:
nop 
.Lwm4_1ece:
nop 
.Lwm4_1ed0:
in r10,S240_SPI
out S240_SPI,r2
nop 
.Lwm4_1ed2:
nop 
.Lwm4_1ed4:
nop 
.Lwm4_1ed6:
nop 
.Lwm4_1ed8:
rjmp .Lwm4_1eda
.Lwm4_1eda:
eor r31, r31
.Lwm4_1edc:
sts SpeechEnabled, r31
.Lwm4_1ee0:
sts SpeechLast, r31
.Lwm4_1ee4:
pop r30
.Lwm4_1ee6:
nop 
.Lwm4_1ee8:
nop 
.Lwm4_1eea:
nop 
.Lwm4_1eec:
nop 
.Lwm4_1eee:
nop 
.Lwm4_1ef0:
in r21,S240_SPI
out S240_SPI,r2
nop 
.Lwm4_1ef2:
nop 
.Lwm4_1ef4:
nop 
.Lwm4_1ef6:
nop 
.Lwm4_1ef8:
nop 
.Lwm4_1efa:
nop 
.Lwm4_1efc:
nop 
.Lwm4_1efe:
rjmp .Lwm4_1f00
.Lwm4_1f00:
sts ApuLastSample, r30
.Lwm4_1f04:
ret 
.Lwm4_1f22:
lds r0, ApuLastSample
.Lwm4_1f26:
sts 0x00B3, r0
.Lwm4_1f2a:
nop 
.Lwm4_1f2c:
nop 
.Lwm4_1f2e:
nop 
.Lwm4_1f30:
nop 
.Lwm4_1f32:
nop 
.Lwm4_1f34:
out 0x2e, r12
.Lwm4_1f36:
lds r0, 0x00C0
.Lwm4_1f3a:
sbrs r0, 7
.Lwm4_1f3c:
rjmp .Lwm4_1f60
.Lwm4_1f3e:
lds r0, 0x00C6
.Lwm4_1f42:
lds r30, link_rx_head
.Lwm4_1f46:
andi r30, 0x1F
.Lwm4_1f48:
ldi r31, 0x00
.Lwm4_1f4a:
subi r30,lo8(-(link_rx))
.Lwm4_1f4c:
sbci r31,hi8(-(link_rx))
.Lwm4_1f4e:
st Z, r0
.Lwm4_1f50:
GAUNTLET_UART_ADVANCE r30
.Lwm4_1f54:
.Lwm4_1f56:
.Lwm4_1f58:
out 0x2e, r7
.Lwm4_1f5a:
sts link_rx_head, r30
.Lwm4_1f5e:
rjmp .Lwm4_1fa6
.Lwm4_1f60:
nop 
.Lwm4_1f62:
nop 
.Lwm4_1f64:
nop 
.Lwm4_1f66:
nop 
.Lwm4_1f68:
nop 
.Lwm4_1f6a:
nop 
.Lwm4_1f6c:
nop 
.Lwm4_1f6e:
nop 
.Lwm4_1f70:
nop 
.Lwm4_1f72:
nop 
.Lwm4_1f74:
nop 
.Lwm4_1f76:
nop 
.Lwm4_1f78:
nop 
.Lwm4_1f7a:
out 0x2e, r7
.Lwm4_1f7c:
nop 
.Lwm4_1f7e:
nop 
.Lwm4_1f80:
rjmp .Lwm4_1fa6
.Lwm4_1f82:
nop 
.Lwm4_1f84:
nop 
.Lwm4_1f86:
nop 
.Lwm4_1f88:
nop 
.Lwm4_1f8a:
nop 
.Lwm4_1f8c:
nop 
.Lwm4_1f8e:
nop 
.Lwm4_1f90:
nop 
.Lwm4_1f92:
nop 
.Lwm4_1f94:
nop 
.Lwm4_1f96:
rjmp .Lwm4_1fc6
.Lwm4_1f98:
nop 
.Lwm4_1f9a:
nop 
.Lwm4_1f9c:
nop 
.Lwm4_1f9e:
nop 
.Lwm4_1fa0:
nop 
.Lwm4_1fa2:
nop 
.Lwm4_1fa4:
rjmp .Lwm4_1fc6
.Lwm4_1fa6:
lds r0, 0x00C0
.Lwm4_1faa:
sbrs r0, 5
.Lwm4_1fac:
rjmp .Lwm4_1f82
.Lwm4_1fae:
lds r30, link_tx_left
.Lwm4_1fb2:
subi r30, 0x01
.Lwm4_1fb4:
brcs .Lwm4_1f98
.Lwm4_1fb6:
sts link_tx_left, r30
.Lwm4_1fba:
ldi r31, 0x00
.Lwm4_1fbc:
subi r30,lo8(-(link_tx))
.Lwm4_1fbe:
sbci r31,hi8(-(link_tx))
.Lwm4_1fc0:
ld r0, Z
.Lwm4_1fc2:
sts 0x00C6, r0
.Lwm4_1fc6:
out 0x2e, r6
.Lwm4_1fc8:
nop 
.Lwm4_1fca:
nop 
.Lwm4_1fcc:
rjmp .Lwm4_1d0a
