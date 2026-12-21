/* TAS firmware layout: cluster foreground calls for AVR relaxation.
 * Keep the scanline/mixer/kernel group in its original order. Section selectors
 * accept isolated object directories used by tools/build_tas.py.
 * Derived from the toolchain AVR5 linker script. */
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
    *uzeboxVideoEngineCore.o(.text.GetVsyncFlag)
    *uzeboxVideoEngineCore.o(.text.ClearVsyncFlag)
    *uzeboxVideoEngineCore.o(.text.GetVsyncCounter)
    *uzeboxVideoEngineCore.o(.text.ReadJoypad)
    *uzeboxVideoEngineCore.o(.text.SoftReset)
    *uzeboxVideoEngineCore.o(.text.WaitUs)
    *uzeboxVideoEngineCore.o(.text.WriteEeprom)
    *uzeboxVideoEngineCore.o(.text.ReadEeprom)
    *uzeboxCore.o(.text.SetRenderingParameters)
    *uzeboxCore.o(.text.ReadButtons)
    *uzeboxCore.o(.text.ReadControllers)
    *uzeboxCore.o(.text.FormatEeprom)
    *uzeboxCore.o(.text.isEepromFormatted)
    *uzeboxVideoEngine.o(.text.DisplayLogo)
    *uzeboxVideoEngine.o(.text.InitializeVideoMode)
    *uzeboxVideoEngine.o(.text.VideoModeVsync)
    *uzeboxVideoEngine.o(.text.WaitVsync)
    *uzeboxVideoEngine.o(.text.doFade)
    *uzeboxVideoEngine.o(.text.FadeIn)
    *uzeboxVideoEngine.o(.text.FadeOut)
    *uzeboxVideoEngine.o(.text.ProcessFading)
    *spiram.o(.text.SpiRamInitGetSize)
    *spiram.o(.text.SpiRamReadU8)
    *spiram.o(.text.SpiRamWriteU8)
    *spiram.o(.text.SpiRamReadU16)
    *spiram.o(.text.SpiRamReadInto)
    *spiram.o(.text.SpiRamWriteFrom)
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
    *Gauntlet.o(.text.LoadLevel)
    *Gauntlet.o(.text.HeroesLoad)
    *Gauntlet.o(.text.LoadWorld)
    *monsters.o(.text.PlayerOtherClass)
    *foreground.o(.text.HudInventoryText)
    *pff.o(.text.dir_rewind)
    *loader-helpers.o(.text.SpiCopy)
    *foreground.o(.text.ArrowExpand)
    *pff.o(.text.clust2sect)
    *Gauntlet.o(.text.GuiLoad)
    *pff.o(.text.pf_open)
    *foreground.o(.text.Decimal)
    *Gauntlet.o(.text.WorldPalette)
    *Gauntlet.o(.text.ReadExact)
    *Gauntlet.o(.text.StreamAsset)
    *pff.o(.text.get_fat)
    *pff.o(.text.pf_lseek)
    *pff.o(.text.pf_read)
    *video-init.o(.text.SpiReadSmall0)
    *Gauntlet.o(.text.FrontCursor)
    *Gauntlet.o(.text.FrontPreload)
    *diskio.o(.text.xmit_spi)
    *Gauntlet.o(.text.RouteLoad)
    *diskio.o(.text.rcv_spi)
    *diskio.o(.text.disk_readp)
    *diskio.o(.text.send_cmd)
    *Gauntlet.o(.text.PauseLoad)
    *pff.o(.text.ld_dword)
    *Gauntlet.o(.text.CompressedAsset)
    *2a03.o(.text.ApuSilence)
    *Gauntlet.o(.text.FrontendRun)
    *pff.o(.text.pf_mount)
    *Gauntlet.o(.text.GuiReadMap)
    *link.o(.text.LinkResume)
    *Gauntlet.o(.text.GameError)
    *Gauntlet.o(.text.RouteScreen)
    *game_audio.o(.text.GameAudioStart)
    *Gauntlet.o(.text.PauseNumber)
    *Gauntlet.o(.text.ScreenFade)
    *diskio.o(.text.disk_initialize)
    *Gauntlet.o(.text.RankScreen)
    *monsters.o(.text.PlayerSetOtherClass)
    *pff.o(.text.check_fs)
    *foreground.o(.text.PlayerSpritesRestore)
    *Gauntlet.o(.text.PauseScreen)
    *Gauntlet.o(.text.FrontLevel)
    *2a03.o(.text.ApuReset)
    *Gauntlet.o(.text.startup.main)
    *Gauntlet.o(.text.HudByte)
    *Gauntlet.o(.text.Prepare)
    *foreground.o(.text.ClearDirection)
    *Gauntlet.o(.text.RouteTick)
    *monsters.o(.text.DemonFire)
    *link.o(.text.LinkInit)
    *slime.o(.text.Slime)
    *speech.o(.text.SpeechPause)
    *monsters.o(.text.Move)
    *foreground.o(.text.FireballGet)
    *dragon.o(.text.DragonRead)
    *pursuit.o(.text.Pursuit)
    *monsters.o(.text.BumpMonster)
    *actor-probes.o(.text.Occupy)
    *actor-probes.o(.text.ObjectInsert)
    *monsters.o(.text.Remove)
    *foreground.o(.text.NearTarget)
    *dragon.o(.text.Dragon)
    *Gauntlet.o(.text.LevelRestore)
    *monsters.o(.text.QueueDraw)
    *monsters.o(.text.FireballPut)
    *foreground.o(.text.FloorVisibleMask)
    *foreground.o(.text.LevelRestorePart)
    *monsters.o(.text.LobWrite)
    *monsters.o(.text.Teleporter)
    *monsters.o(.text.MonsterDraw)
    *actor-probes.o(.text.Get)
    *actor-probes.o(.text.ObjectUnlink)
    *actor-probes.o(.text.MoveMask)
    *actor-probes.o(.text.Put)
    *actor-probes.o(.text.Generate)
    *foreground.o(.text.DiagonalClearance)
    *actor-probes.o(.text.ProjectileTerrain)
    *link.o(.text.Byte)
    *foreground.o(.text.LinkPacket)
    *monsters.o(.text.Damage)
    *actor-probes.o(.text.ProjectileTerrainCell)
    *actor-probes.o(.text.ReadWorldRow)
    *actor-probes.o(.text.BombActor)
    *link.o(.text.TxReady)
    *link.o(.text.SendByte)
    *link.o(.text.Receive)
    *foreground.o(.text.GeneratorFamily)
    *link.o(.text.ClientSnapshot)
    *link.o(.text.Clock)
    *monsters.o(.text.TeleporterProbe.part.0)
    *actor-probes.o(.text.ObjectFree)
    *foreground.o(.text.BlockCrc)
    *actor-probes.o(.text.DragonTail)
    *link.o(.text.Wait.constprop.1)
    *link.o(.text.Exchange)
    *actor-probes.o(.text.TerrainAt)
    *link.o(.text.RawRead.constprop.0)
    *link.o(.text.Send)
    *Gauntlet.o(.text.FrontPalette)
    *link.o(.text.RxMode)
    *video-init.o(.text.SpiWriteSmall)
    *foreground.o(.text.MonsterArt)
    *foreground.o(.text.LevelObject)
    *foreground.o(.text.LevelFloorFlash)
    *actor-probes.o(.text.DiagonalTarget)
    *link.o(.text.unlikely.Drain)
    *link.o(.text.LinkMenuTick)
    *link.o(.text.SendJoin)
    *foreground.o(.text.LevelMonster)
    *video-init.o(.text.MoveDescriptors)
    *link.o(.text.Word)
    *foreground.o(.text.GameCrc16)
    *Gauntlet.o(.text.GuiReadTiles)
    *link.o(.text.LinkTick)
    *video-init.o(.text.SpiReadSmall)
    *monsters.o(.text.PlayerJoin)
    *link.o(.text.Snapshot)
    *foreground.o(.text.GameAudioApply)
    *foreground.o(.text.ProjectileSlots)
    *Gauntlet.o(.text.FrontLoad)
    *foreground.o(.text.Stamp)
    *foreground.o(.text.Descriptor)
    *foreground.o(.text.WallPresent)
    *foreground.o(.text.DescriptorWindow)
    *Gauntlet.o(.text.FrontWipeRow)
    *game_audio.o(.text.GameAudioTick)
    *Gauntlet.o(.text.GuiWriteTile)
    *video-init.o(.text.ReadDescriptors)
    *foreground.o(.text.SpriteBackground)
    *foreground.o(.text.HeroRemap)
    *Gauntlet.o(.text.LinkLoadLevel)
    *foreground.o(.text.EffectByte)
    *foreground.o(.text.GameMusicDecode)
    *monsters.o(.text.StateCopy)
    *monsters.o(.text.MonstersSave)
    *monsters.o(.text.MonstersLoad)
    *link.o(.text.SnapshotAddress)
    *video-init.o(.text.ProjectileRowMask)
    *foreground.o(.text.GameEffectDecode)
    *foreground.o(.text.ComposeProjectile)
    *video-init.o(.text.ExpandSpriteTile)
    *Gauntlet.o(.text.LinkRebuildWorld)
    *video-init.o(.text.SpiWriteSmall0)
    *foreground.o(.text.LevelWallTick)
    *monsters.o(.text.MonstersInit)
    *video-init.o(.text.StampRows)
    *foreground.o(.text.SpriteCell)
    *contents.o(.text.SpecialRegister)
    *monsters.o(.text.OpenNextDoor)
    *shots-tick.o(.text.ShotsTick)
    *video-init.o(.text.CopySpriteTile)
    *monsters.o(.text.ProjectileImpact)
    *video-init.o(.text.SpiWriteSmall1)
    *monsters.o(.text.Reveal)
    *monsters.o(.text.EraseObject)
    *actor-probes.o(.text.ObjectX)
    *monsters.o(.text.Ricochet)
    *video-init.o(.text.SpiWriteByte0)
    *monsters.o(.text.ShotFlags)
    *game-state.o(.text.ClearFields)
    *Gauntlet.o(.text.FireballArt)
    *video-init.o(.text.RestoreSpriteCells)
    *video-init.o(.text.SpiWriteByte1)
    *monsters.o(.text.DoorNeighbor)
    *video-init.o(.text.SpiReadByte0)
    *special-art.o(.text.SpecialPixels)
    *monsters.o(.text.BumpObject)
    *foreground.o(.text.FireballPixels)
    *contents.o(.text.PlaceContents)
    *video-init.o(.text.SpiReadByte1)
    *foreground.o(.text.DrawShots)
    *monsters.o(.text.InitContents)
    *video-init.o(.text.PairLut)
    *monsters.o(.text.EraseDoor)
    *monsters.o(.text.OpenKeyDoors)
    *Gauntlet.o(.text.PauseTransfer)
    *video-init.o(.text.SpiReadSmall1)
    *actor-probes.o(.text.ContactAt)
    *Gauntlet.o(.text.RestorePairLut)
    *contents.o(.text.Initial)
    *monsters.o(.text.FireballContact)
    *monsters.o(.text.Touch)
    *monsters.o(.text.CollectAt)
    *foreground.o(.text.MovingX)
    *Gauntlet.o(.text.PlayerSpritesDraw)
    *foreground.o(.text.PlayerRenderSwap)
    *Gauntlet.o(.text.FrontTalk)
    *monsters.o(.text.PlayerResults)
    *fireball-tick.o(.text.FireballsTick)
    *actor-probes.o(.text.PlayerSwap)
    *special-art.o(.text.SpecialMirror)
    *foreground.o(.text.HudDraw)
    *monsters.o(.text.PlayerHurt)
    *foreground.o(.text.MonoTile)
    *foreground.o(.text.HealthLimit)
    *game_audio.o(.text.GameHurtVoice)
    *monsters.o(.text.CollectGhost)
    *Gauntlet.o(.text.LinkVideoRestore)
    *video-init.o(.text.ComposeHeroRow)
    *speech.o(.text.SpeechStart)
    *actor-probes.o(.text.NativeActor)
    *actor-probes.o(.text.LobberAdvance)
    *foreground.o(.text.HeroSlots)
    *video-init.o(.text.PairEncodeR22)
    *foreground.o(.text.HudGlyph)
    *monsters.o(.text.MonstersTick)
    *game_audio.o(.text.GameSound)
    *monsters.o(.text.PlayerTick)
    *foreground.o(.text.ActorOverlap)
    *monsters.o(.text.TeleportTick)
    *monsters.o(.text.HealthTick)
    *foreground.o(.text.ActorTimers)
    *foreground.o(.text.PlayerGuide)
    *video-init.o(.text.GameBit)
    *effects.o(.text.EffectsClock)
    *monsters.o(.text.Facing)
    *packed-level.o(.text.PackedRead)
    *packed-level.o(.text.PackedWrite)
    *packed-level.o(.text.PackedDelta)
    *foreground.o(.text.CameraUpdate)
    *monsters.o(.text.PortalTarget)
    *monsters.o(.text.Walkover)
    *actor-probes.o(.text.PlayerRelink)
    *foreground.o(.text.LevelWallRemoved)
    *actor-probes.o(.text.PlayerObstruction)
    *monsters.o(.text.PortalExits)
    *actor-probes.o(.text.PlayerBumpAt)
    *foreground.o(.text.PlayerAxis)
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
ASSERT(ADDR(.data) == 0x800e00, "Raster workspace overlaps initialized data")
ASSERT(ABSOLUTE(player_y - player_x) == 1, "PlayerSwap requires adjacent player X/Y bytes")
ASSERT(ABSOLUTE(player_invulnerable - player_attack) == 1, "PlayerSwap requires adjacent attack/hurt bytes")
ASSERT(gauntlet_tas_compat ? 1 : ABSOLUTE(player_py - player_px) == 2, "ActorViewport requires adjacent player position words")
ASSERT(gauntlet_tas_compat ? 1 : ABSOLUTE(s240_y - s240_x) == 2, "ActorViewport requires adjacent camera words")
ASSERT(gauntlet_tas_compat ? 1 : (ABSOLUTE(pair_encode) % 256) == 0, "Pair encoder must be page aligned")
ASSERT(gauntlet_tas_compat ? 1 : (ABSOLUTE(pair_decode) % 256) == 0, "Pair decoder must be page aligned")
PROVIDE(state_fields_end = state_fields);
ASSERT(gauntlet_tas_compat ? 1 : (ABSOLUTE(state_fields_end - state_fields) > 0 && ABSOLUTE(state_fields_end - state_fields) < 256), "StateCopy requires a bounded forward field table")
