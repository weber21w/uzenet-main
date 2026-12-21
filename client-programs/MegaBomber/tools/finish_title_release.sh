#!/bin/sh
# Reuse the already verified gameplay records; only BASE changed after the build.
set -eu
cd "$(dirname "$0")/../default"
make ADPCM=1 validate-adpcm4 verify-adpcm4-elf
make intro-adpcm4
python3 ../tools/build_uze_bundle.py --output MGB4ADPC.DAT --maps-dir . --map-prefix MB4MAP --intro-parent --no-midi --trophy TROPHY.DAT --previews-dir . --setup SETUP.DAT --adpcm MB4ADPCM.DAT
cp MB4INTRO.UZE mb4intro_patch.uze
../../../bin/packrom mb4intro_patch.uze MGABMB4X.UZE ../gameinfo_adpcm4.properties
python3 ../tools/verify_release_adpcm_tail.py MGABMB4X.UZE MB4ADPCM.DAT
python3 ../tools/verify_bundle_identity.py MGABMB4X.UZE --maps-dir . --map-prefix MB4MAP --intro-parent --parent-uze MB4INTRO.UZE
make intro-midi
cp MBINTRO.UZE mbintro_patch.uze
../../../bin/packrom mbintro_patch.uze MGABMBER.UZE ../gameinfo_midi.properties
python3 ../tools/verify_release_pair.py MGABMBER.UZE MGABMB4X.UZE
