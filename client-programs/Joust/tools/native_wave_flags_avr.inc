/* Foreground-only wave/result flags. r0/T scratch; source and Z preserved.
 * Encoded offsets 0x4100..0x4107 identify bits in the shared byte. */
.macro JW_LOAD reg,offset
#ifdef JO_WavePackedFlags
    lds \reg,ram+JO_WavePackedFlags
    bst \reg,(\offset)-0x4100
    clr \reg
    bld \reg,0
#else
    lds \reg,ram+(\offset)
#endif
.endm
.macro JW_STORE reg,offset
#ifdef JO_WavePackedFlags
    bst \reg,0
    lds r0,ram+JO_WavePackedFlags
    bld r0,(\offset)-0x4100
    sts ram+JO_WavePackedFlags,r0
#else
    sts ram+(\offset),\reg
#endif
.endm
/* These seven clears have no callback/observer between them. Keep IsEggWave. */
.macro JW_RESET reg
#ifdef JO_WavePackedFlags
    lds \reg,ram+JO_WavePackedFlags
    andi \reg,16
    sts ram+JO_WavePackedFlags,\reg
#else
    sts ram+JO_LevelWasSurvived,r1
    sts ram+JO_PlayersWereATeam,r1
    sts ram+JO_PlayerWasGladiator,r1
    sts ram+JO_SurvivalWaveFlag,r1
    sts ram+JO_TeamWaveFlag,r1
    sts ram+JO_GladiatorWaveFlag,r1
    sts ram+JO_PterryWave,r1
#endif
.endm
