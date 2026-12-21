/* Default linker script, for normal executables */
/* Copyright (C) 2014-2015 Free Software Foundation, Inc.
   Copying and distribution of this script, with or without modification,
   are permitted in any medium without royalty provided the copyright
   notice and this notice are preserved.  */
OUTPUT_FORMAT("elf32-avr","elf32-avr","elf32-avr")
OUTPUT_ARCH(avr:5)
__TEXT_REGION_ORIGIN__ = DEFINED(__TEXT_REGION_ORIGIN__) ? __TEXT_REGION_ORIGIN__ : 0;
__DATA_REGION_ORIGIN__ = DEFINED(__DATA_REGION_ORIGIN__) ? __DATA_REGION_ORIGIN__ : 0x800060;
__TEXT_REGION_LENGTH__ = DEFINED(__TEXT_REGION_LENGTH__) ? __TEXT_REGION_LENGTH__ : 128K;
__DATA_REGION_LENGTH__ = DEFINED(__DATA_REGION_LENGTH__) ? __DATA_REGION_LENGTH__ : 0xffa0;
__EEPROM_REGION_LENGTH__ = DEFINED(__EEPROM_REGION_LENGTH__) ? __EEPROM_REGION_LENGTH__ : 64K;
__FUSE_REGION_LENGTH__ = DEFINED(__FUSE_REGION_LENGTH__) ? __FUSE_REGION_LENGTH__ : 1K;
__LOCK_REGION_LENGTH__ = DEFINED(__LOCK_REGION_LENGTH__) ? __LOCK_REGION_LENGTH__ : 1K;
__SIGNATURE_REGION_LENGTH__ = DEFINED(__SIGNATURE_REGION_LENGTH__) ? __SIGNATURE_REGION_LENGTH__ : 1K;
__USER_SIGNATURE_REGION_LENGTH__ = DEFINED(__USER_SIGNATURE_REGION_LENGTH__) ? __USER_SIGNATURE_REGION_LENGTH__ : 1K;
MEMORY
{
  text   (rx)   : ORIGIN = __TEXT_REGION_ORIGIN__, LENGTH = __TEXT_REGION_LENGTH__
  data   (rw!x) : ORIGIN = __DATA_REGION_ORIGIN__, LENGTH = __DATA_REGION_LENGTH__
  eeprom (rw!x) : ORIGIN = 0x810000, LENGTH = __EEPROM_REGION_LENGTH__
  fuse      (rw!x) : ORIGIN = 0x820000, LENGTH = __FUSE_REGION_LENGTH__
  lock      (rw!x) : ORIGIN = 0x830000, LENGTH = __LOCK_REGION_LENGTH__
  signature (rw!x) : ORIGIN = 0x840000, LENGTH = __SIGNATURE_REGION_LENGTH__
  user_signatures (rw!x) : ORIGIN = 0x850000, LENGTH = __USER_SIGNATURE_REGION_LENGTH__
}
SECTIONS
{
  /* Read-only sections, merged into text segment: */
  .hash          : { *(.hash)		}
  .dynsym        : { *(.dynsym)		}
  .dynstr        : { *(.dynstr)		}
  .gnu.version   : { *(.gnu.version)	}
  .gnu.version_d   : { *(.gnu.version_d)	}
  .gnu.version_r   : { *(.gnu.version_r)	}
  .rel.init      : { *(.rel.init)		}
  .rela.init     : { *(.rela.init)	}
  .rel.text      :
    {
      *(.rel.text)
      *(.rel.text.*)
      *(.rel.gnu.linkonce.t*)
    }
  .rela.text     :
    {
      *(.rela.text)
      *(.rela.text.*)
      *(.rela.gnu.linkonce.t*)
    }
  .rel.fini      : { *(.rel.fini)		}
  .rela.fini     : { *(.rela.fini)	}
  .rel.rodata    :
    {
      *(.rel.rodata)
      *(.rel.rodata.*)
      *(.rel.gnu.linkonce.r*)
    }
  .rela.rodata   :
    {
      *(.rela.rodata)
      *(.rela.rodata.*)
      *(.rela.gnu.linkonce.r*)
    }
  .rel.data      :
    {
      *(.rel.data)
      *(.rel.data.*)
      *(.rel.gnu.linkonce.d*)
    }
  .rela.data     :
    {
      *(.rela.data)
      *(.rela.data.*)
      *(.rela.gnu.linkonce.d*)
    }
  .rel.ctors     : { *(.rel.ctors)	}
  .rela.ctors    : { *(.rela.ctors)	}
  .rel.dtors     : { *(.rel.dtors)	}
  .rela.dtors    : { *(.rela.dtors)	}
  .rel.got       : { *(.rel.got)		}
  .rela.got      : { *(.rela.got)		}
  .rel.bss       : { *(.rel.bss)		}
  .rela.bss      : { *(.rela.bss)		}
  .rel.plt       : { *(.rel.plt)		}
  .rela.plt      : { *(.rela.plt)		}
  /* Internal text space or external memory.  */
  .text   :
  {
    *(.vectors)
    KEEP(*(.vectors))
    /* For data that needs to reside in the lower 64k of progmem.  */
     *(.progmem.gcc*)
    /* PR 13812: Placing the trampolines here gives a better chance
       that they will be in range of the code that uses them.  */
    . = ALIGN(2);
     __trampolines_start = . ;
    /* The jump trampolines for the 16-bit limited relocs will reside here.  */
    *(.trampolines)
     *(.trampolines*)
     __trampolines_end = . ;
    /* avr-libc expects these data to reside in lower 64K. */
     *libprintf_flt.a:*(.progmem.data)
     *libc.a:*(.progmem.data)
     /* These stable tables total 144 bytes: vectors end at $70. */
     *uzeboxVideoEngineCore.o(.progmem.data.s240_map_rows)
     *uzeboxVideoEngineCore.o(.progmem.data.s240_codes)
     *uzeboxCore.o(.progmem.data.io_table)
     *Gauntlet.o(.progmem.data.timer_pair)
     *Gauntlet.o(.progmem.data.pair_encode)
     *Gauntlet.o(.progmem.data.pair_decode)
     *(.progmem*)
    . = ALIGN(2);
    /* For future tablejump instruction arrays for 3 byte pc devices.
       We don't relax jump/call instructions within these sections.  */
    *(.jumptables)
     *(.jumptables*)
    /* For code that needs to reside in the lower 128k progmem.  */
    *(.lowtext)
     *(.lowtext*)
     __ctors_start = . ;
     *(.ctors)
     __ctors_end = . ;
     __dtors_start = . ;
     *(.dtors)
     __dtors_end = . ;
    KEEP(SORT(*)(.ctors))
    KEEP(SORT(*)(.dtors))
    /* From this point on, we don't bother about wether the insns are
       below or above the 16 bits boundary.  */
    *(.init0)  /* Start here after reset.  */
    KEEP (*(.init0))
    *(.init1)
    KEEP (*(.init1))
    *(.init2)  /* Clear __zero_reg__, set up stack pointer.  */
    KEEP (*(.init2))
    *(.init3)
    KEEP (*(.init3))
    *(.init4)  /* Initialize data and BSS.  */
    KEEP (*(.init4))
    *(.init5)
    KEEP (*(.init5))
    *(.init6)  /* C++ constructors.  */
    KEEP (*(.init6))
    *(.init7)
    KEEP (*(.init7))
    *(.init8)
    KEEP (*(.init8))
    *(.init9)  /* Call main().  */
    KEEP (*(.init9))
    *(.text)
    . = ALIGN(2);
    *uzeboxVideoEngineCore.o(.text.ClearVsyncFlag)
    *uzeboxVideoEngineCore.o(.text.GetVsyncCounter)
    *uzeboxVideoEngineCore.o(.text.ReadJoypad)
    *uzeboxVideoEngineCore.o(.text.SoftReset)
    *uzeboxCore.o(.text.SetRenderingParameters)
    *spiram.o(.text.SpiRamInitGetSize)
    *spiram.o(.text.SpiRamSeqReadEnd)
    *spiram.o(.text.SpiRamSeqWriteStart)
    *spiram.o(.text.SpiRamSeqWriteU8)
    *spiram.o(.text.SpiRamSeqWriteEnd)
    *spiram.o(.text.spiram_address)
    *sound.o(.text.w_mixer_0)
    *sound.o(.text.w_mixer_2)
    *sound.o(.text.w_mixer_4)
    *video-init.o(.text.NesCachePair)
    *nes-cache.o(.text.NesCache)
    *nes-cache.o(.text.NesCacheAccess)
    *uart.o(.text.GnUartInit)
    *menu.o(.text.FrontTalk)
    *bootstrap.o(.text.Bootstrap)
    *video-init.o(.text.ReadDescriptors)
    *link.o(.text.Pump)
    *uart.o(.text.GnUartTxIdle)
    *un_minimal_avr.o(.text.um_abort)
    *un_minimal_avr.o(.text.um_start)
    *un_minimal_avr.o(.text.um_flow)
    *un_minimal_avr.o(.text.um_crc8)
    *un_minimal_avr.o(.text.um_request)
    *un_minimal_avr.o(.text.um_set_baud)
    *un_minimal_avr.o(.text.um_poll)
    *un_minimal_avr.o(.text.um_byte)
    *requests.o(.text.SendOperation)
    *video.o(.text.ProcessFading)
    *Gauntlet.o(.text.Prepare)
    *prepare-view.o(.text.Prepare)
    *uart.o(.text.GnUartStop)
    *foreground.o(.text.EffectByte)
    *monsters.o(.text.PlayerSetOtherClass)
    *frame-helpers.o(.text.PlayerHurt)
    *uart.o(.text.um_write)
    *link.o(.text.NetEmulatorHints)
    *error-screen.o(.text.SaveText)
    *video-init.o(.text.MoveDescriptors)
    *foreground.o(.text.DescriptorWindow)
    *link.o(.text.Fail)
    *menu.o(.text.FrontCursor)
    *video.o(.text.Fade)
    *foreground.o(.text.GameAudioApply)
    *link.o(.text.Now)
    *uart.o(.text.GnUartFlow)
    *2a03.o(.text.ApuReset)
    *link.o(.text.DropSample)
    *uart.o(.text.GnUartRead)
    *link.o(.text.Baud)
    *front-menu.o(.text.FrontendRun)
    *(.text.libgcc.mul)
    *policy.o(.text.LinkTick)
    *save-menu.o(.text.SaveMenu)
    *save-menu.o(.text.SaveSlotDraw)
    *foreground.o(.text.PlayerSpritesRestore)
    *menu.o(.text.PauseMenu)
    *save-players.o(.text.SaveSelect)
    *foreground.o(.text.GameEffectDecode)
    *Gauntlet.o(.text.ScreenFade)
    *link.o(.text.JoinWrite)
    *foreground.o(.text.GameMusicDecode)
    *hot-orchestration.o(.text.GameAudioTick)
    *link.o(.text.LinkInit)
    *error-screen.o(.text.GameError)
    *video.o(.text.WaitVsync)
    *game-state.o(.text.ApuResetCompact)
    *video-init.o(.text.RestoreSpriteCells)
    *link.o(.text.JoinBegin)
    *game-state.o(.text.ApuSilence)
    *Gauntlet.o(.text.LinkJoined)
    *save-players.o(.text.SaveWait)
    *Gauntlet.o(.text.RouteTick)
    *frame-helpers.o(.text.RouteTick)
    *frame-helpers.o(.text.WaitFrame)
    *frame-helpers.o(.text.SceneScroll)
    *frame-helpers.o(.text.PresentScreen)
    *link.o(.text.LinkResume)
    *speech.o(.text.SpeechPause)
    *Gauntlet.o(.text.startup.main)
    *save-players.o(.text.SaveStageRead)
    *Gauntlet.o(.text.RankScreen)
    *(.text.avr-libc)
    *Gauntlet.o(.text.PauseScreen)
    *link.o(.text.JoinAdvance)
    *Gauntlet.o(.text.RouteScreen)
    *Gauntlet.o(.text.SceneBegin)
    *Gauntlet.o(.text.SceneShow)
    *scene-loader.o(.text.HintScreen)
    *link.o(.text.JoinStreamRead)
    *front-loader.o(.text.FrontLoad)
    *game_audio.o(.text.GameAudioStart)
    *(.text.avr-libc)
    *Gauntlet.o(.text.LinkVideoRestore)
    *foreground.o(.text.HudDraw)
    *foreground.o(.text.Decimal)
    *Gauntlet.o(.text.LinkJoinProgress)
    *foreground.o(.text.MonsterArt)
    *frame-helpers.o(.text.PlayerJoinClass)
    *monsters.o(.text.HeroHealth.constprop.1)
    *Gauntlet.o(.text.RestorePairLut)
    *route-loader.o(.text.GuiScene)
    *link.o(.text.LinkService)
    *loader-helpers.o(.text.GuiReadTiles)
    *save-players.o(.text.SaveApply)
    *frame-helpers.o(.text.DrawPlayerView)
    *video-init.o(.text.CopySpriteTile)
    *Gauntlet.o(.text.FireballArt)
    *foreground.o(.text.DivideByTen)
    *frame-helpers.o(.text.ResetSpriteCache)
    *foreground.o(.text.MonoTile)
    *foreground.o(.text.HudInventoryText)
    *loader-helpers.o(.text.GuiReadMap)
    *foreground.o(.text.FireballPixels)
    *link.o(.text.JoinRead)
    *hot-orchestration.o(.text.HudUpdate)
    *Gauntlet.o(.text.FrontWipeRow)
    *loader-helpers.o(.text.PauseNumber)
    *monsters.o(.text.PlayerJoin)
    *special-art.o(.text.SpecialPixels)
    *join-codec.o(.text.JoinCodec)
    *video-init.o(.text.ExpandSpriteTile)
    *foreground.o(.text.DrawShots)
    /* Keep private shot leaves in short-call range of their drawing pass. */
    *(.text.libgcc.div)
    *video-init.o(.text.ProjectileRowMask)
    *foreground.o(.text.ProjectilePrepare)
    *foreground.o(.text.ProjectileCompose)
    *foreground.o(.text.ProjectileSlots)
    *link.o(.text.JoinStreamWrite)
    *Gauntlet.o(.text.WorldPalette)
    *video-init.o(.text.SpiWriteSmall)
    *link.o(.text.JoinBaseline)
    *video-init.o(.text.SpiReadSmall)
    *video-init.o(.text.SpiWriteSmall0)
    *foreground.o(.text.HudGlyph)
    *frame-helpers.o(.text.ShotReserve)
    *Gauntlet.o(.text.RenderCheckpoint)
    *(.text.libgcc.div)
    *Gauntlet.o(.text.RenderResume)
    *game-state.o(.text.StateCopy)
    *monsters.o(.text.MonstersSave)
    *monsters.o(.text.MonstersLoad)
    *link.o(.text.Blank)
    *(.text.avr-libc)
    *(.text.avr-libc)
    *foreground.o(.text.SpriteBackground)
    *special-art.o(.text.SpecialMirror)
    *Gauntlet.o(.text.LinkJoinScreen)
    *Gauntlet.o(.text.PlayerSpritesDraw)
    *video-init.o(.text.SpiReadSmall0)
    *player-draw.o(.text.PlayerSpritesDraw)
    *Gauntlet.o(.text.LinkRebuildWorld)
    *video-init.o(.text.SpiReadSmall1)
    *Gauntlet.o(.text.LinkLoadLevel)
    *video-init.o(.text.ComposeHeroRow)
    *video-init.o(.text.ComposeHeroRows)
    *foreground.o(.text.SpriteCell)
    *special-draw.o(.text.SpecialDraw)
    *player-death.o(.text.PlayerDeath)
    *monsters.o(.text.PlayerDeath)
    *Gauntlet.o(.text.LinkBaseline)
    *Gauntlet.o(.text.FrontPalette)
    *foreground.o(.text.ComposeProjectile)
    *Gauntlet.o(.text.PackedLoad)
    *foreground.o(.text.RenderDeadline)
    *foreground.o(.text.HeroSlots)
    *Gauntlet.o(.text.LoadLevel)
    *world-loader.o(.text.LoadWorld)
    *Gauntlet.o(.text.PauseLoad)
    *pause-loader.o(.text.PauseLoad)
    *foreground.o(.text.GameCrc16)
    *(.text.libgcc.prologue)
    *foreground.o(.text.BootFsSpiSpeed)
    *(.text.libgcc.prologue)
    *packed-level.o(.text.PackedRead)
    *packed-level.o(.text.PackedWrite)
    *packed-level.o(.text.PackedDelta)
    *bootfs-io.o(.text.BootFsReadSector)
    *bootfs.o(.text.pf_mount)
    *packed-level.o(.text.PackedChain)
    *Gauntlet.o(.text.ReadExact)
    *bootfs.o(.text.BootFsOpen)
    *bootfs-io.o(.text.BootFsWriteSector)
    *loader-helpers.o(.text.SpiCopy)
    *foreground.o(.text.BootFsAvailable)
    *Gauntlet.o(.text.StreamAsset)
    *video-init.o(.text.SpiWriteSmall1)
    *(.text.avr-libc)
    *monsters.o(.text.PlayerOtherClass)
    *loader-helpers.o(.text.GuiWriteTile)
    *enemy-fire.o(.text.DemonFire)
    *game-state.o(.text.ClearFields)
    *enemy-fire.o(.text.EnemyShot)
    *Gauntlet.o(.text.EndingLoad)
    *enemy-fire.o(.text.EnemyShotSlot)
    *Gauntlet.o(.text.CompressedAsset)
    *foreground.o(.text.ArrowExpand)
    *(.text.avr-libc)
    *bootfs-io.o(.text.Advance)
    *bootfs.o(.text.pf_lseek)
    *hero-loader.o(.text.HeroesLoad)
    *foreground.o(.text.BlockCrc)
    *save-players.o(.text.SaveValid)
    *loader-helpers.o(.text.GuiLoad)
    *Gauntlet.o(.text.FrontPreload)
    *scene-loader.o(.text.SceneLoad)
    *foreground.o(.text.HeroRemap)
    *bootfs.o(.text.pf_read)
    *bootfs-io.o(.text.BootFsInvoke)
    *save-players.o(.text.SaveAccess)
    *monsters.o(.text.MonstersInit)
    *frame-helpers.o(.text.PlayerViewSwap)
    *route-loader.o(.text.RouteLoad)
    *monster-init.o(.text.MonstersInit)
    *foreground.o(.text.ActorTimers)
    *save-players.o(.text.SavePlayers)
    *frame-helpers.o(.text.ActorViewport)
    *effects.o(.text.EffectPickup)
    *health-clock.o(.text.HealthTick)
    *monsters.o(.text.PortalExits)
    *player-tick.o(.text.PlayerTick)
    *video-init.o(.text.GameBit)
    *actor-probes.o(.text.PlayerSwap)
    *foreground.o(.text.CameraUpdate)
    *monsters.o(.text.MonstersTick)
    *dragon-defeat.o(.text.DragonDefeatTick)
    *foreground.o(.text.HealthLimit)
    *effects.o(.text.EffectsClock)
    *monsters.o(.text.PortalTarget)
    *door-queue.o(.text.OpenNextDoor)
    *monsters.o(.text.Ricochet)
    *fireball-tick.o(.text.ProjectileInView)
    *monsters.o(.text.TeleportTick)
    *video.o(.text.VideoModeHooks)
    *actor-probes.o(.text.ContactAt)
    *fireball-tick.o(.text.FireballsTick)
    *hot-orchestration.o(.text.GameSound)
    *results-award.o(.text.PlayerResults)
    *door-queue.o(.text.OpenKeyDoors)
    *game-state.o(.text.LobWrite)
    *foreground.o(.text.MovingX)
    *interactions.o(.text.CollectAt)
    *shots-tick.o(.text.ShotsTick)
    *dragon.o(.text.DragonRead)
    *actor-probes.o(.text.LobberAdvance)
    *actor-probes.o(.text.ObjectX)
    *video-init.o(.text.SpiReadByte1)
    *monsters.o(.text.Reveal)
    *pickups.o(.text.Touch)
    *monsters.o(.text.TeleporterProbe.part.0)
    *(.text.avr-libc)
    *door-queue.o(.text.EraseDoor)
    *game-state.o(.text.FireballPut)
    *video-init.o(.text.SpiWriteByte0)
    *foreground.o(.text.FireballGet)
    *contents.o(.text.Initial)
    *monsters.o(.text.CollectGhost)
    *speech.o(.text.SpeechStart)
    *projectile-impact.o(.text.ProjectileImpact)
    *actor-probes.o(.text.PlayerRelink)
    *projectile-impact.o(.text.ShotFlags)
    *actor-probes.o(.text.ProjectileTerrain)
    *video-init.o(.text.GameHurtVoice)
    *door-queue.o(.text.DoorNeighbor)
    *monsters.o(.text.FireballContact)
    *video-init.o(.text.SpiReadByte0)
    *monsters.o(.text.DragonRemove)
    *dragon.o(.text.Dragon)
    *lobber-ai.o(.text.Lobber)
    *video-init.o(.text.SpiWriteByte1)
    *combat-helpers.o(.text.Damage)
    *spiram.o(.text.SpiRamWriteU8)
    *contents.o(.text.PlaceContents)
    *object-erase.o(.text.EraseObject)
    *monsters.o(.text.InitContents)
    *actor-probes.o(.text.Occupy)
    *contents.o(.text.SpecialRegister)
    *spiram.o(.text.SpiRamWriteU16)
    *monsters.o(.text.QueueDraw)
    *actor-retire.o(.text.Remove)
    *monsters.o(.text.Teleporter)
    *actor-probes.o(.text.ObjectUnlink)
    *actor-probes.o(.text.Put)
    *actor-probes.o(.text.Get)
    *actor-probes.o(.text.ObjectInsert)
    *foreground.o(.text.ClearDirection)
    *monster-move.o(.text.Move)
    *foreground.o(.text.GeneratorFamily)
    *actor-probes.o(.text.ProjectileTerrainCell)
    *interactions.o(.text.BumpObject)
    *actor-probes.o(.text.BombActor)
    *video-init.o(.text.PairLut)
    *slime.o(.text.Slime)
    *actor-probes.o(.text.DragonTail)
    *foreground.o(.text.LevelObject)
    *foreground.o(.text.LevelFloorFlash)
    *foreground.o(.text.LevelWallRemoved)
    *Gauntlet.o(.text.LevelRestore)
    *monsters.o(.text.BumpMonster)
    *foreground.o(.text.LevelMonster)
    *actor-probes.o(.text.Generate)
    *video-init.o(.text.StampRows)
    *actor-retire.o(.text.Walkover)
    *actor-probes.o(.text.ObjectFree)
    /* Foreground SPI bodies retain fixed-width instructions. Place them
     * near their hot callers so ordinary calls can relax without changing
     * the SPI transfer schedule or scanline/mixer instruction streams. */
    *spiram.o(.text.SpiRamReadU16)
    *spiram.o(.text.SpiRamReadInto)
    *spiram.o(.text.SpiRamWriteFrom)
    *foreground.o(.text.FloorVisibleMask)
    *foreground.o(.text.Descriptor)
    *controllers.o(.text.ReadButtons)
    *pursuit.o(.text.Pursuit)
    *foreground.o(.text.LevelRestorePart)
    *spiram.o(.text.SpiRamReadU8)
    *actor-probes.o(.text.MoveMask)
    *foreground.o(.text.NearTarget)
    *actor-probes.o(.text.NativeActor)
    *preview-motion.o(.text.PreviewStep)
    *actor-probes.o(.text.TerrainAt)
    *foreground.o(.text.PlayerAxis)
    *actor-probes.o(.text.PlayerBumpAt)
    *requests.o(.text.StateAddress)
    *monsters.o(.text.Facing)
    *foreground.o(.text.DiagonalClearance)
    *actor-scan.o(.text.NesActorScan)
    *actor-probes.o(.text.DiagonalTarget)
    *foreground.o(.text.Stamp)
    *actor-probes.o(.text.PlayerObstruction)
    *actor-probes.o(.text.ReadWorldRow)
    *actor-probes.o(.text.PreviewObstruction)
    *foreground.o(.text.LevelWallTick)
    *foreground.o(.text.PlayerActorSwap)
    *foreground.o(.text.PlayerRenderSwap)
    *foreground.o(.text.PlayerGuide)
    *foreground.o(.text.WallPresent)
    *foreground.o(.text.ActorOverlap)
    *player-motion.o(.text.PlayerMotion)
    *preview-motion.o(.text.PreviewLocal)
     *(.text.*)
    . = ALIGN(2);
    *(.fini9)  /* _exit() starts here.  */
    KEEP (*(.fini9))
    *(.fini8)
    KEEP (*(.fini8))
    *(.fini7)
    KEEP (*(.fini7))
    *(.fini6)  /* C++ destructors.  */
    KEEP (*(.fini6))
    *(.fini5)
    KEEP (*(.fini5))
    *(.fini4)
    KEEP (*(.fini4))
    *(.fini3)
    KEEP (*(.fini3))
    *(.fini2)
    KEEP (*(.fini2))
    *(.fini1)
    KEEP (*(.fini1))
    *(.fini0)  /* Infinite loop after program termination.  */
    KEEP (*(.fini0))
     _etext = . ;
  }  > text
  .video 0x800100 (NOLOAD) : { KEEP(*(.video)) }
  .data          :
  {
     PROVIDE (__data_start = .) ;
    *(.data)
     *(.data*)
    *(.gnu.linkonce.d*)
    *(.rodata)  /* We need to include .rodata here if gcc is used */
     *(.rodata*) /* with -fdata-sections.  */
    *(.gnu.linkonce.r*)
    . = ALIGN(2);
     _edata = . ;
     PROVIDE (__data_end = .) ;
  }  > data AT> text
  .bss  ADDR(.data) + SIZEOF (.data)   : AT (ADDR (.bss))
  {
     PROVIDE (__bss_start = .) ;
    *(.bss)
     *(.bss*)
    *(COMMON)
     PROVIDE (__bss_end = .) ;
  }  > data
   __data_load_start = LOADADDR(.data);
   __data_load_end = __data_load_start + SIZEOF(.data);
  /* Global data not cleared after reset.  */
  .noinit  ADDR(.bss) + SIZEOF (.bss)  :  AT (ADDR (.noinit))
  {
     PROVIDE (__noinit_start = .) ;
    *(.noinit*)
     PROVIDE (__noinit_end = .) ;
     _end = . ;
     PROVIDE (__heap_start = .) ;
  }  > data
  .eeprom  :
  {
    /* See .data above...  */
    KEEP(*(.eeprom*))
     __eeprom_end = . ;
  }  > eeprom
  .fuse  :
  {
    KEEP(*(.fuse))
    KEEP(*(.lfuse))
    KEEP(*(.hfuse))
    KEEP(*(.efuse))
  }  > fuse
  .lock  :
  {
    KEEP(*(.lock*))
  }  > lock
  .signature  :
  {
    KEEP(*(.signature*))
  }  > signature
  .user_signatures  :
  {
    KEEP(*(.user_signatures*))
  }  > user_signatures
  /* Stabs debugging sections.  */
  .stab 0 : { *(.stab) }
  .stabstr 0 : { *(.stabstr) }
  .stab.excl 0 : { *(.stab.excl) }
  .stab.exclstr 0 : { *(.stab.exclstr) }
  .stab.index 0 : { *(.stab.index) }
  .stab.indexstr 0 : { *(.stab.indexstr) }
  .comment 0 : { *(.comment) }
  .note.gnu.build-id : { *(.note.gnu.build-id) }
  /* DWARF debug sections.
     Symbols in the DWARF debugging sections are relative to the beginning
     of the section so we begin them at 0.  */
  /* DWARF 1 */
  .debug          0 : { *(.debug) }
  .line           0 : { *(.line) }
  /* GNU DWARF 1 extensions */
  .debug_srcinfo  0 : { *(.debug_srcinfo) }
  .debug_sfnames  0 : { *(.debug_sfnames) }
  /* DWARF 1.1 and DWARF 2 */
  .debug_aranges  0 : { *(.debug_aranges) }
  .debug_pubnames 0 : { *(.debug_pubnames) }
  /* DWARF 2 */
  .debug_info     0 : { *(.debug_info .gnu.linkonce.wi.*) }
  .debug_abbrev   0 : { *(.debug_abbrev) }
  .debug_line     0 : { *(.debug_line .debug_line.* .debug_line_end ) }
  .debug_frame    0 : { *(.debug_frame) }
  .debug_str      0 : { *(.debug_str) }
  .debug_loc      0 : { *(.debug_loc) }
  .debug_macinfo  0 : { *(.debug_macinfo) }
  /* SGI/MIPS DWARF 2 extensions */
  .debug_weaknames 0 : { *(.debug_weaknames) }
  .debug_funcnames 0 : { *(.debug_funcnames) }
  .debug_typenames 0 : { *(.debug_typenames) }
  .debug_varnames  0 : { *(.debug_varnames) }
  /* DWARF 3 */
  .debug_pubtypes 0 : { *(.debug_pubtypes) }
  .debug_ranges   0 : { *(.debug_ranges) }
  /* DWARF Extension.  */
  .debug_macro    0 : { *(.debug_macro) }
}

ASSERT(SIZEOF(.video) == 3328, "Unexpected raster workspace size")
PROVIDE(apu_reset_span = 31);
ASSERT(ABSOLUTE(ApuNoiseReload8 - ApuPulse1PhaseLo) == apu_reset_span - 1, "Compact APU reset requires contiguous hot state")
ASSERT(ADDR(.data) == 0x800e00, "Raster workspace overlaps initialized data")
ASSERT(ABSOLUTE(player_y - player_x) == 1, "PlayerSwap requires adjacent player X/Y bytes")
ASSERT(ABSOLUTE(player_invulnerable - player_attack) == 1, "PlayerSwap requires adjacent attack/hurt bytes")
ASSERT(gauntlet_tas_compat || ABSOLUTE(player_py - player_px) == 2, "ActorViewport requires adjacent player position words")
ASSERT(gauntlet_tas_compat || ABSOLUTE(s240_y - s240_x) == 2, "ActorViewport requires adjacent camera words")
ASSERT(gauntlet_tas_compat || (ABSOLUTE(pair_encode) % 256) == 0, "Pair encoder must be page aligned")
ASSERT(gauntlet_tas_compat || (ABSOLUTE(pair_decode) % 256) == 0, "Pair decoder must be page aligned")
PROVIDE(state_fields_end = state_fields);
ASSERT(gauntlet_tas_compat || (ABSOLUTE(state_fields_end - state_fields) > 0 && ABSOLUTE(state_fields_end - state_fields) < 256), "StateCopy requires a bounded forward field table")

ASSERT(gauntlet_tas_compat || (ABSOLUTE(player_keys - player_treasure)==2 && ABSOLUTE(player_bombs - player_treasure)==3), "Compact inventory reset layout")
ASSERT(gauntlet_tas_compat || (ABSOLUTE(player_repellent_time - player_repellent)==1 && ABSOLUTE(player_effects - player_repellent)==2 && ABSOLUTE(player_attack - player_repellent)==6), "Compact effect reset layout")

ASSERT(gauntlet_tas_compat || ((ABSOLUTE(s240_cache)+40) % 256) <= 192, "Cached actor bands must not carry into the next SRAM page")

ASSERT(DEFINED(gn_compact_reset) ? (ABSOLUTE(link_state - serial)==42 && ABSOLUTE(link_error - serial)==43 && ABSOLUTE(link_frame - serial)==44 && ABSOLUTE(local_input - serial)==46 && ABSOLUTE(input_latched - serial)==52) : 1, "Compact network reset requires contiguous transport/input state")
