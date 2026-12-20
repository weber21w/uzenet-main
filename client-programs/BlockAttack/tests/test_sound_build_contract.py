from pathlib import Path

root = Path(__file__).resolve().parents[1]
make = (root / "default" / "Makefile").read_text()
wave = (root / "data" / "blockattack_waves.inc").read_text()
sound = (root / "ba_sound.c").read_text()

assert "SOUND ?= 1" in make
assert "-DBA_ENABLE_SOUND=1" in make
assert "-DBA_ENABLE_SOUND=0" in make
assert 'MIXER_WAVES=\\\"blockattack_waves.inc\\\"' in make
assert "ba_sound.o" in make
assert "uzeboxSoundEngineCore.o: $(KERNEL_DIR)/uzeboxSoundEngineCore.s ../data/blockattack_waves.inc" in make
assert "-DNO_PC_TREMOLO=1" in make
assert "-DNO_PC_SLIDE=1" in make
assert "-DNO_PC_LOOP=1" in make
assert "-DNO_CHAN_EXPRESSION=1" in make
assert wave.count(".rept 128") == 2
assert "TriggerFx" in sound
assert "InitMusicPlayer" in sound
assert "BA_CHAIN_PATCH(ba_patch_chain2, 78)" in sound
assert "BA_CHAIN_PATCH(ba_patch_chain3, 82)" in sound
assert "BA_CHAIN_PATCH(ba_patch_chain4, 86)" in sound
assert "BA_CHAIN_PATCH(ba_patch_chain5, 90)" in sound
assert "BA_CHAIN_PATCH(ba_patch_chain6, 94)" in sound
assert "BA_CHAIN_PATCH(ba_patch_chain7, 98)" in sound
assert "ba_patch_garbage_in" in sound
assert "ba_patch_garbage_break" in sound
assert "ba_patch_garbage_land" in sound
assert "ba_patch_danger" in sound
assert "BA_SoundGarbageLandingStarted" in sound
assert "BA_SoundLocalDanger" in sound
assert "ba_patch_combo" in sound
assert "ba_patch_menu_move" in sound
assert "ba_patch_menu_confirm" in sound
assert "ba_patch_menu_back" in sound
print("sound build contract passed")

assert "MUSIC ?= 1" in make
assert "TriggerNote" in sound
assert "ba_music_melody" in sound
assert "BA_SoundMusicFrame" in sound
