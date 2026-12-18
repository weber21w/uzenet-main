# Pass 177 — recover the proven Mode-18 sync contract

Pass 173-176 accidentally made the MegaBomber 224-cycle ADPCM `update_sound`
the kernel HSync mixer.  That exact configuration was already hardware-proven
bad in Pass 133/134: the stable custom-mode raster disappeared when that mixer
replaced the stock VSYNC timing path.

Pass 177 restores a 135-cycle/68-cycle custom timing stub derived from the
hardware-stable VSYNC mixer.  It allocates no 524-byte mix buffer.  The 4 MiB
SPI probe, FAT/UZE loader, packed music and skid SFX are retained, but playback
is deliberately disabled (`M18_AUDIO_PLAYBACK=0`) for this recovery pass.

The loading-raster experiment is also removed.  `rcproam_vm_ready==0` already
makes Mode 18 return without any SPI-video access, so SD/FAT and the bulk copy
can run while the normal kernel continues to own HSync/VSYNC.

If hardware returns to the Pass-172 picture, the next audio step is to decode
behind the 135-cycle Mode-18 timing contract rather than installing the old
224-cycle MegaBomber kernel mixer.
