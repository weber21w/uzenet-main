../data/music-uncompressed/track1.inc: ../resources/midi/track1.mid
	$(UZEBIN_DIR)/midiconv -f 60 ../resources/midi/track1.mid ../data/music-uncompressed/track1.inc -vtrack1

../data/music-uncompressed/track2.inc: ../resources/midi/track2.mid
	$(UZEBIN_DIR)/midiconv -f 60 ../resources/midi/track2.mid ../data/music-uncompressed/track2.inc -vtrack2

../data/music-uncompressed/track3.inc: ../resources/midi/track3.mid
	$(UZEBIN_DIR)/midiconv -f 60 ../resources/midi/track3.mid ../data/music-uncompressed/track3.inc -vtrack3

../data/music-compressed.inc: $(MIDI_UNCOMPRESSED_LIST)
	$(UZEBIN_DIR)/mconvert ../data/music-compression.cfg
../data/BARB-SND.DAT: ../data/sd-gen-sound.cfg $(SFX_RESOURCES) $(SFX_UNCOMPRESSED_LIST)
	$(UZEBIN_DIR)/dconvert ../data/sd-gen-sound.cfg
