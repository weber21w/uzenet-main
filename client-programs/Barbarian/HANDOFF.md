# GitHub build layout corrected — 25 November 2026

User requires conventional uzebox-master/demos/Barbarian placement and only
default/Makefile. Latest main commit4105ab047362d5ec503a8e37d90ba83a367724b1
uses ../../../bin/packrom from default/, removes bundled tools/packrom.cpp and
the host C++ compiler requirement. Prior commita54b2ec removed root Makefile.
README/BUILDING/AGENTS and release/reproduction.json now reflect this layout.
Fresh source export at /home/datastream/dev/barbarian-tree-check/uzebox-master/
demos/Barbarian passed make verify from default/ with a copy of existing shared
bin/packrom. Both complete UZE hashes unchanged. The lean Git checkout remains
/home/datastream/dev/Barbarian-release for edits/pushes; its external location
does not meet the required build layout. Earlier self-contained host-tool build
statements below are historical and superseded. platform/main.c contains main;
game.inc/root C fragments compile into that translation unit; runtime is mixed
C and handwritten assembly, not fully assembly. No gameplay or loader edits.

# Lean GitHub source published — 25 November 2026

User requested minimal self-contained source reproducing both current ROMs
exactly, then explicitly authorized pushing after GitHub login. New checkout:
/home/datastream/dev/Barbarian-release, branch release/build22-reproducible.
Pushed normal fast-forward to https://github.com/weber21w/Barbarian main,
commit72089d578af1ca65e0c0df58f8bd7c3460bbd0f2. Remote had been reinitialized
by the user while preparing; preserved its current LICENSE and commit as parent.
Old local clone history retained on archive/pre-cleanup-20261125, not pushed.

Fresh Git-index-only export at /home/datastream/dev/barbarian-repro-check
passed make verify: BOTH complete243101byte UZEs match the published build22
hashes below. No external project file reads in traced build. Lean source has
232tracked files, about1MiB. Only consumed edited PNGs, canonical logic/state/
animation data, source SID, compact source ADPCM2 bank, private runtime, required
7UzeNet SDK files and build utilities. No original ROMs, output UZEs/ELFs/object
files, duplicate packed/generated assets or old analysis tree. Reference ADPCM
bank padding removed131584->50609bytes; all24 rebuilt effects remain exact.
Canonical game.inc/render.inc replace extracting from the larger root C file;
translation outputs are now editable source. Animation definitions retained as
canonical sources. Full dev/original-ROM audit sources remain HERE untouched.

Network compatibility bytes must be pinned to preserve the ROM during cleanup:
data/network-release.json full241,156,225,204/public25,243,74,87. Original tree
digest included unused sources. Future gameplay/protocol changes require new
IDs and expected release hashes; never mix changed gameplay under build22 IDs.
Standalone build: make verify (Ubuntu22 AVR-GCC5.4/avr-libc2.0 and pinned Python
dependencies). No adjacent Uzebox/UzeNet tree needed. Complete hashes cover UZE
header, program, FFpadding and embedded dependency. No gameplay changes.

Original loading optimization request remains investigated but unapplied:
platform/main.c already loads full512byte file sectors into workBuf, unlike the
old SFA2 128byte reads. Potential improvements: skip redundant pf_lseek before
every sequential sector, load frontend assets before effects to avoid a backward
seek, replace per-byte BarbarianSdReadU8 calls with bounded bulk copies. Save
baseline under build/sector-loading/before/. No production loader edits yet;
user directed preserving published binaries for clean-source task. Resume future
optimization in the lean Git checkout and treat it as a NEW release.

# Published build 22 — 25 November 2026

Published the exact verified ROMs below, without rebuilding or patching them.
Both editions appear at https://uzenet.us/roms.html#barbarian and /downloads/.
Full: https://uzenet.us/downloads/barbarian-build22/BARBARIN.UZE
Public: https://uzenet.us/downloads/barbarian-build22/BARBCENS.UZE
Official catalog entry29 BARBNET1 now selects full edition build22; all prior
releases retained. The censored edition is a static download, not a second
catalog identity: both verified binaries retain BARBNET1 and distinct edition
compatibility hashes. Do not change their bytes merely for catalog metadata.

Each remains243101bytes, embedded181149byte payload via PackRom dependency=.
No separate runtime files. Source archive and frozen verification accompany
the downloads; supplied ADF/Kickstart ROMs are excluded. Source ZIP SHA256:
edadb81b5769ce7ebbc60c03bc78acb1193bdf4be54555f0d02a6106a5bccf05.

Publication stage: build/publication-20261125-build22/. verified-publication.json
proves anonymous HTTPS downloads byte-for-byte, source/checksums/reports and
catalog build22. Browser confirmed both edition links. Existing SFA2 download
entry preserved. Local uzenet-master/uzenet-site pages and this release folder
are synchronized. Old local disabled ROM page backed up in the stage.
Server database/page/catalog backups and publication evidence are root-only at
/var/backups/uzenet/barbarian-release22-20261125. No service restart required.
tools/stage_release22.py, publish_release22.py and verify_release22_publication.py
record this immutable publication. Do not re-run the mutating scripts as a new
release; inspect live catalog/history and stage a new version instead.
Physical hardware qualification remains outstanding; emulator results only.

# Ordinary guard contact ranges corrected — 23 November 2026

Authoritative root: /home/datastream/dev/uzebox-master/demos/Barbarian.
User said Continue after the decapitation range fix. New ordinary guard-range
corrections are applied. Read [docs/amiga-ordinary-guard.md](docs/amiga-ordinary-guard.md).
Previous guard/decap correction remains intact; older release hashes/budgets
and broad pending statements are historical.

Fresh original FS-UAE collision probe:1960cases,7attackselectors/7guardtargets,
bothactors/facings,gaps0..4,health1/12. All returned state/health/score agree with
original profiles;1352miss/block cases retain all64defender bytes unchanged.
Only volatile RAM edited; original disk/read-onlysavedbaseline preserved.
Owned FS-UAE/Xvfb:94 stopped. tools/audit_ordinary_guard_ranges.py reproduces
reaudit; data/amiga-ordinary-guard.json pins source/probe/code hashes. Not a
natural-input whole-game replay. Shared guard anchor:original headbutt gap0
maps toportgap4, as inpreceding correction.

Maximum port gaps by targets firstHigh/lateHigh/heldHigh/midPrep/heldMid/
midExit/neckWindup:
neck6/6/7/6/7/6/6; middle5/5/5/5/6block/5/5; knee6/5/6/5/7/5/5;
webFirst4all; webSecond5firstHigh,4others; kick4exceptheldMidimmune;
headbutt control4firstHigh/heldMid,othersimmune. Contact reaction classes and
point awards unchanged; ordinary lethal hits still normal defeat. Local weapon
tip only changes, no actor/hurtbox mutation or new state bytes. Existing
neutral/facing/crouch/roll/decap/overhead rules preserved.

barbarian_contacts.inc uses guardTrim[6]:5packedbytes plus padding. Two bits
pergroup firstHigh/heldHigh/heldMid/otherGuard. Keep even length: a5byte trial
left Contact atodd0x29a1 and failed nativeboot. Its failed UZEs underbuild are
DIAGNOSTIC ONLY, neverdeploy. tools/build_sfa.py now rejects odd-addressed
ELF FUNC symbols beforepackaging; linkedcontact test checksentryalignment.
Web first/second uses published attacker picture27/29, not opposite actor's
elapsed time. Roll-only picture/exit flag calculations moved inside roll branch
to keep registerpressure bounded. Contact frame remains0 with17savedregs;
existing guarded shared-prologue/epilogue rewrite emits explicit PUSH/POP,
no SP IO/IRQmasking/helpercalls. Linked fixtures observe82..485clocks, not a
whole-frameWCET orFPS improvement claim. Keep outline pool beforePostB.

Final flash61070full/58452public,370/2988free. SRAM3654/442stackavailable;
SPI129397reserved/1675free; runtime11948; score5074; canonical133/snapshot139.
Continuous262DACsamples/field,1820clockinterval; noEEPROM or newIRQmasking.
Each243101byteUZE embeds unchanged181149payload viaPackRomdependency= after
512header+padded60KiBprogram. Deploy ONLYchosenUZE, retainingfilename:
BARBARIN.UZE SHA256 18f6150e15c6c70ad0c9d3fbaf0a687de8a354558f4356e02cfdd15b6a9fa944
BARBCENS.UZE SHA256 0fbd5fefe28f134fca71c533ff7886e239af5d73c6682dfb0155fd446e27b3cd
Defaultcopies=editions. default/release-manifest.json andSHA256SUMS updated;
neither neededatruntime. No separateDATfiles required.

Final evidence:build/amiga-ordinary-guard/verified/final-check.json. Before
sources/ROMs underbuild/amiga-ordinary-guard/before/. Independent newhelper4312,
fullhostlogic/state/ordered sounds2642784, linkedcontact159520 (79760each),
allstate/ABI/noIRQaccess pass. Nativeordinary2304 plusphaseboundary288=2592;
health1/12, bothactors/facings, bothwebphases, highsandmiddle guard classes.
Same-state neck-versus-neck-windup full-duel precheck is NOTcertified; isolated
contact tests coverthat pair. Do not alter that globalclash rule from this probe.
Existing decap392each, overhead336each, public/fullcombat/corpse, pause/hash,
residentassets, standing/crouch/roll/noncombat/score controls PASS.

Both editions128exactmusicparameterframes/1200fields:zero gameplaySDreads/
seeks/underruns, scoreunchanged, observedstack147/155. All24effects DACexact;
controlledmusic+2loopFX1200fields/1000renders/12070decoder calls, zeroSD/
underruns, observedstack152. Existingrollback soundgate isolatesstress; only
producercontrols seeded, noFIFO/SPIinjection. Mixer3x864, timer3640/UART19831,
SPI155cases18/17; sync68/136/774 and910/1820. Network final:
build/network-room/20261123-215751/results.json copiedtoverified/network.json:
5settledchecksums, forcedpause/resume,cancel/disconnect, synchronizedpause/quit,
exactphysicalsync, zero musicunderruns. Auditedbuild/network-emulator/cuzebox
fornetwork; /home/datastream/dev/cuzebox-ex/cuzebox for media. Noownedtest
processes remain. Physical hardware listening/scope validation stilloutstanding.

Further original-fidelity audits can examine attack-versus-attack/globalclash,
overlap/crossing/facing, AI and sound-index/knockdown timing. This pass certifies
ordinary guard ranges, not all those systems. Preserve reference/ anduserPNGs.

---

# Guard/decapitation distance corrected — 23 November 2026

Authoritative root: /home/datastream/dev/uzebox-master/demos/Barbarian.
User said Continue after the assembly release sweep; the remaining documented
seven-pose decapitation-distance discrepancy is now fixed. Read
[docs/amiga-decap-distance-port.md](docs/amiga-decap-distance-port.md).
The pending statements in older sections are superseded for these seven poses.

Original profile5 next-state0 returns after sound BEFORE score/health, despite
raw points100/healthmode1. Reaudited all280 saved original-routine cases including
64 sound-only cases with all64 defender bytes unchanged. No new original live
replay was claimed. Original source/probe/code hashes and reference/ preserved.
Port guard origin: original headbutt gap0 corresponds to port actor gap4.

Current ranges: high-first fatal<=5; late-high/middle-prep/middle-exit/neck-windup
fatal<=5 and sound-only6..7; held-high fatal<=6, gap7miss; held-middle ordinary
125points/onehealth throughgap7. Close fatalities still5000 and full/censored
fatal reactions preserved. Statezero far contacts NEVER award100/125, damage,
replace pose, reset reference time or increment hurt counters. Existing caller
sounds clash for contact result below64 while retaining its current phase.

barbarian_contacts.inc changes only local weapon normalization for pictures6/18
on active, matching-facing decap height16 and an outer-band return for picture17
excluding held-high39/41. Canonical actor/hurtbox fields are not changed by the
normalization. Neutral weapon, other heights/classes and crouch rules retained.
tools/amiga_contacts.py keeps expanded independent per-actor reference; frozen
reference files untouched. data/amiga-decap-distance-port.json records scope.

To fit, tools/outline_logic.py emits the existing shared instruction pool before
PostB, between the two largest passes. All114full/117public helpers retain EXACT
instructions/operands; call count remains1026/1020. Linker relaxes339/333 helper
CALLs toRCALL, saving2bytes/1clock each; same two transient stack bytes and SREG.
Whitelist and zero-frame Contact guard remain. Do not move pool to the end and
silently lose these savings. Contact retains zero local frame,15 saved registers,
no calls/IO/CLI/SEI; linked fixtures observe74..447clocks, not a full-frameWCET.

Final flash60832full/58214public:608/3226free, improved from38/2668 despite fix.
StaticSRAM3654/442stackavailable; SPI129397reserved/1675free; runtime11948;
score5074; canonical133/snapshot139. Continuous262audio samples/field and
1820clock cadence retained, noEEPROM or newIRQ masking. Both243101byteUZEs
embed unchanged181149bytepayload throughPackRomdependency= after512header and
padded60KiBprogram. Deploy ONLYchosenUZE retainingfilename:
BARBARIN.UZE SHA256 62c21bcfe645057e0ddd5bed5e684d559aa7c7873dba6ac2d311b8f60eba5bea
BARBCENS.UZE SHA256 b4c506ffeb59fb4bc4394ae100fb98c7fd44513600822db3340dabbcd8e03c99
Default copies match editions. default/release-manifest.json and SHA256SUMS are
updated; neither is required at runtime. No separate DAT files are deployed.

Final evidence: build/amiga-decap-fix/verified/final-check.json. Source/baseline
artifacts under build/amiga-decap-fix/before/. Host complete logic/state/ordered
sounds2642784; source-derived new contacts616; linked contact150896 acrossboth
editions (75448each), allstate/ABI/noIRQ access pass. Native decap392each plus
phase-boundary168each=1120total, health1/12, bothactors/facings, seven poses.
Existing native overhead336each, crouch672each, guard controls, public/full
combat/corpse and4096hit/24fatalHUD cases pass. Earlier independent frozen
standing/guard/crouch/roll helper controls also pass.

Both editions128exact music parameter frames/1200combatfields, zeroSDreads/
seeks/underruns, unchangedscore, observedstack147/155. All24effects DACexact;
controlled music+2loopSFX1200fields/1000renders/12080decoder calls, zeroSD/
underruns, observedstack165. Existing rollback sound gate isolates stress; only
producer controls are seeded, no FIFO/SPI media injected. Mixer3x864; timer3640/
UART19831; SPI155cases18/17; sync widths68/136/774 periods910/1820; assets and
pause/hash pass. Network final build/network-room/20261123-212753/results.json
(copied toverified/network.json):5settledchecksums, forcedpause/resume, cancel/
disconnect, synchronizedpause/quit, physicalsync, zero musicunderruns. Audited
build/network-emulator/cuzebox fornetwork; /home/datastream/dev/cuzebox-ex/cuzebox
for native media. No owned test processes remain.

Physical hardware listening/scope validation is STILL outstanding. This closes
the known seven-pose guard/decap follow-up, not a certification of every Amiga
attack/target combination. Preserve original references and user PNG edits.
Earlier release hashes/budgets and pending statements below are historical.

---

# Assembly release point — 23 November 2026

Authoritative root: /home/datastream/dev/uzebox-master/demos/Barbarian.
User requested a final assembly sweep and release point. Read
[docs/release-assembly-sweep.md](docs/release-assembly-sweep.md).
Only production change: AudioReadSfx selects symbols as0/64/128/192, removing
swap+lsl+lsl per symbol. Every decoded byte saves12CPUclocks includingworst
prefix paths, and6flashbytes. No extraSRAM/registersaves/IRQ/SPI/gameplaychanges.
Keep shiftedconstants; do not shiftagain. 22linkedassembly routines unchanged
exceptverifiedrelocations. Final:build/release-assembly/verified/final-check.json.

Linked old/new FIFO9600cases,419555decodedbytes: allRAM/state/ABIexact, including
9216head/tailpairs,384consumerinterleavings,repeat/EOF/partialcarry. ModeledCPU
83289929→78255269, exactly12saved/byte; realSPI/wait/IRQbodies excluded, no
whole-gameFPS or globaloptimalityclaim. tests/check_sfx_huffman.py optionally
accepts--baseline-dir and--output. PrecedingROMs/source/evidence archivedunder
build/release-assembly/before/; no needto rebuild previouspoint.

Final flash61402full/58772public,38/2668free; SRAM3654/442stackavailable;
SPI129397reserved/1675free, runtime11948, score5074, canonical133/snapshot139.
Each243101byteUZE embeds unchanged181149payload after512header+padded60KiB
viaPackRomdependency=. Deploy ONLYchosenUZE retainingfilename:
BARBARIN.UZE SHA256 bfc79b965bfa3f6d25558f142b4d832a075fec23aab2f7e041af292be5e85f46
BARBCENS.UZE SHA256 6411ae6e29869804c43eb07ce15d36863f8a4ef47b3dfe596b37c3427d13b33f
Defaultcopies=editioncopies. default/release-manifest.json andSHA256SUMS freeze
thispoint butareNOTneededatruntime. No separateDATfiles needed.

Final both-edition128exactparameterframes/1200musicfields: zeroSD/underruns,
scoreunchanged, observedstack146/130. All24nativeeffects DACexactto resampled
ADPCM, neutralEOF; controlled2loopSFX+music1200fields,1000renders,12047decoder
calls,zeroSD/underruns,165observedstackmargin. Existingrollback soundgate keeps
gameevents fromreplacingloops; onlyproducercontrols seeded, noFIFO/SPIinjection.
DAC1820clocks/262perfield; sync68/136/774 and910/1820 preserved. Mixer3x864,
timer3640/UART19831,SPI155cases18/17, public/fullcombat/corpse,pause/hash,assets,
full3songhostPCM,envelope,pitch PASS. Finalnetwork:
build/network-room/20261123-204443/results.json copiedtoverified/network.json;
5settledchecksums, forcedpause/resume,cancel/disconnect,pausesync,physicalsync,
zero musicunderruns, auditedbuild/network-emulator/cuzebox. Native media uses
/home/datastream/dev/cuzebox-ex/cuzebox. Noownedtestprocesses remain.

Releasequalifications: physicalhardware listening/scope NOTtested; pre-existing
Amiga decap-distance correction stillPENDING (reported in userupdate and notes).
Do not call this discrepancy-free Amigafidelity. Farstate-zero reactions return
afterSOUND beforehealth/score. PreserveuserPNGs and reference/. Earlieraudio
notes below remainvalid except supersededROMhashes/flashcounts/observedstack.

---

# Continuous VSYNC audio fixed — 23 November 2026

Authoritative root: /home/datastream/dev/uzebox-master/demos/Barbarian.
User identified audible distortion from skipped VSYNC samples. Timer1 interrupts
were NOT disabled; the private mixer skipped nine whole-line audio slots per
field. Production now writes all262 samples/field, every1820CPUclocks, including
VSYNC: physical15734.263736Hz, nominal262*60=15720 media clock. Read
[docs/continuous-vsync-audio.md](docs/continuous-vsync-audio.md).

Mixer all3 modes retain240cyclebody, syncwidths68/136/774, periods910/1820.
Pre/post equalization kernel call gains1NOP, early mixeredge60→59 to preserve
physicalsync and alignDAC stores. Normaledge127 retained. Workers tailreturn,
saturatedmix simplified; noSPI/prefixdecode inIRQ. Production explicitlyrequires
BARB_SID=1; legacyADPCM4music cannot fit this continuous240cyclecontract.
No newCLI/SEI in changed linkedproducer/parser/pitchfunctions. UART ownership,
thresholds/hysteresis,nestedexit andbothTimer1comparechecks preserved.

SIDretuned exact10263/41920, lowerfixedpoint32089, residualthreshold20960;
IMPORTANT: this fraction does NOT reduce to311/1270. That trial was wrong and
caught by complete-songcomparison. Samplecadence39+293/933, initialphase466.
All3 complete songs exact to independently regenerated6502-writecatalog; frozen
referencefile unchanged. Catalogends have odd samplecounts; finalpending low
nibble is intentionally omitted from full-byte comparison. Score timing P/PS
anddispatch identities shrinkcode, preservetimestamps, and save48parsercycles
for commonnotes,215..220 forF4 against precedingalready-cachedplayer. These
excludeSPIreadbodies, not whole-gameFPS orglobaloptimality claims.

All24 effects resampled262/253 from unchangeddata/BARB-SND.DAT, ADPCM2reencoded,
then LOSSLESS prefix-packed over those NEW symbols. Resampling changes oldPCM;
all24 DACs exact to newADPCM, no clips removed/shortened; rounding<0.253ms.
tools/build_sfx_vsync.py reproduces49392-byteBARB-SFX.DAT automatically onbuild.
RawnewADPCM52420 would notfitSPI. Prefix2=0,1=10,0=110,3=111 LSBfirst.
AudioReadSfx ASM fills≤16decodedbytes using dedicated16bytecompressedcache and
4bytes carry state. DO NOT reuseunpublishedFIFOspace ascache: lastfreechunks
can have less than32free bytes andwouldoverwrite liveFIFOdata. Original96byte
lanes,32lowwater,head-lastpublication,ISRtails,repeat/EOF retained.

Final flash61408full/58778public,32/2662free. SRAM3654 (442stackavailable).
SPI129397reserved/1675free, runtime11948, score5074, canonical133/snapshot139.
Each243101byteUZE embeds181149bytepayload throughPackRomdependency= after
512header+padded60KiBprogram. Deploy ONLYchosenUZE, retainingfilename:
BARBARIN.UZE SHA256 bc72640c5f3195d538bb326bee39b06534dde5c8a66c50cbf98ed887fe733972
BARBCENS.UZE SHA256 64ea741e4f0a115d7f73f9e4749fdc06bb1bedcfd9ca662ed6a1dd8b5eb07694
Bothdefault/ copies matchdefault/editions/. No runtimeDATfiles required.

Final evidence: build/vsync-audio/verified/final-check.json. Both editions128
exactparameterframes +1200musicfields, zeroSDreads/seeks/underruns, stack111/153.
All24 effects fullnativeDAC exact, alternatinglanes, neutralEOFtails. Separate
controlled1200fieldstress music+2LOOPINGeffects: zeroSD/underruns,1000renders,
12032decoder calls,168stackmargin; existingrollback soundgate suppresses game
commands replacingloops. Onlyproducercontrols seeded; noFIFO/SPIbytes injected.
NativeDACstartup/loading/title/gameplay/stress traces every1820clocks. Hostfull
3songs,200000envelopestates/5millionwrites; pitchall65536; kernel10982; parser
2826; idleprepare18531; pagecost262144+3072+10; compressedFIFO9600 includingall
9216head/tailpairs,384consumerinterleavings,head-lastchecks,repeat/EOF/ABI pass.
3mixermodes864each; timer3640/UART19831, SPI18/17, allresidentassets, public16
combat/32corpsefixtures peredition pass. Finalnetwork5settledchecksums, forced
pause/resume,cancel/disconnect,pausesync,exactphysicalsync,zero musicunderruns:
build/network-room/20261123-085530/results.json, copied toverified/network.json.

Native media uses /home/datastream/dev/cuzebox-ex/cuzebox. This neweremulator
failed roomprotocol; auditedbuild/network-emulator/cuzebox passes network.
Do not conflate emulatorresults. Nohardwaretested. Noownedtestprocesses left.
Originaldecapdistance portcorrection remainsPENDING, unrelated tothisaudiofix:
farstate-zero reactions returnafterSOUND beforehealth/score. PreserveuserPNGs,
reference/, renderer/envelopeoptimizations, noEEPROM. Previousnotes below are
historical; old15180Hz/VSYNCskip/oldassetoffsets andoldROMhashes are superseded.

---

# SID player audit: duration read reuse — 23 November 2026

Authoritative root: /home/datastream/dev/uzebox-master/demos/Barbarian.
User redirected current work to SID optimization. Read docs/sid-duration-read.md.
Production F4 extended duration reads its second immutable SPI operand once,
reusing it for original P() page-cross timing and duration lookup. The byte is
read at FIRST USE after preceding P checks to keep its live range short. Earlier
placement savedflash but slowed common commands; DO NOT move it to case entry.
Final F4 saves28parsercycles even excluding realreadbodies,plus2SPItransactions.
F4 occurs31times per song in complete-loop fixtures. Notes/durations/rests and
instrument/filter controls match baselinecycles; raretempo/call +1/+2cycles,
patternjump/return -2 in testedfixtures. No whole-game FPS or globaloptimality
claim. Complete driver timestamps/state/audio are exact.

A16bit spanLimit candidate passes audio/state tests and cuts advancecount~5%,
but event-heavy ScoreEmit542→551cycles,anotherSRAMbyte,26moreflashbytes. Rejected;
production cap255/u8 retained. count-trial changes onlyvariable naming and gives
identical earlycandidate code. Wide/late/count trial .elf andsynthetic .UZE files
underbuild are diagnostic, neverdeploythem. The actual finalbuild is default/.

Final flash61410full/58780public,30/2660free. SRAM3634;SPI130614/458free;
runtime11948;canonical133/snapshot139 unchanged. No newIRQ masking, renderer,
networkfields,EEPROM orSPIqueue behavior; existing compiler SP handling remains.
Both325293-byte paddedUZEs embed unchanged263341-byte payload viaPackRom
 dependency=. Deploy ONLYchosenUZE retainingfilename:
BARBARIN.UZE SHA256 cecb7d55922ede8c4cf3a957ab9bb8c70bb736dec3768c607a6058448ef9ffc4
BARBCENS.UZE SHA256 26af9a3e4b3076dc772c35ebd6cefd792a5f34e6458dca56af8a783af52bdedf

Verification COMPLETE:build/sid-duration-read/final-check.json pins exactfinal
ROMs,embeddedpayload,5652linkedparsercases(2826each),3complete exactsongs in
staged/starved/refillreentry/songchange/scratch-preservation tests. Independent
200000envelopestates/5000000timedwrites/4096amplitudes;65536host/AVRpitchinputs;
10982kernelcases/252186samples/500splits,per-case no-slowdown/equalcycles.
check_sid_kernel.py now has explicit --allow-equal regression mode, while its
DEFAULT optimization comparison still requires strict aggregate improvement.
Idleprepare18531cases/6259reentries,unchangedcycles; native1200fields/128exact
parameterframes each,zeroSDreads/underruns,stack169/190. SPI18/17,mixer864,
timer3640/UART19831 andfinalnetwork5checksums/pause/sync/teardown pass.
Parser model stubs read bodies; checks reallinked logic/ABI/stack/SREG andall
readarguments/traces. It permits only existing SP/SREG IO, with unchanged mask
counts. The final test includes instrument/filter/jump/tempo/call/return paths.
FullsongPCM is independent of this focused instruction model. Hardware untested.
Final buildlog build-final.log; editions.json and copiedreports colocated.
Before/early-results store olderhashes and rejectedcode diagnostics; usefinal.

No decap gameplay correction included. Original sound-only finding below remains
pending; new30flashbytes mayhelp, but retain normalizedranges,zero Contact frame,
IRQ safety,allpriorgameplay andSIDoutput. Other SID changes need measured
common/event-heavy behavior, not just fewer helpercalls or a faster rarecase.

---

# Original decapitation far reaction is SOUND ONLY — 23 November 2026

Authoritative root: /home/datastream/dev/uzebox-master/demos/Barbarian.
Read docs/amiga-decap-distance.md. IMPORTANT correction to preceding notes:
profile5 far-row nextstate0/sound4/points100/healthmode1 does NOT apply health
or points. Original0x2ddc8 returns at0x2e174 before score0x2de18 orhealth logic.
Sound is dispatched first at0x2dd8c. Thus late-high75/middle-prep63/exit64/
neckwindup65 at originalgaps2..3 are sound-only, preserving the entire actor.
Previous proposed100point/onehealth far reaction would be WRONG.

New original matrix280isolatedcalls: selector26,7targets,4roles/facings,
gaps0..4,initialhealth1/12.64far cases preserve all64actorbytes,health,score;
at1health they remainalive. Near fatalities queue state9/5000 but health stays
unchanged inside this isolatedcall; laterdeathplayback not covered. Heldmiddle24
is ordinary state14/125points/onehealth, overridden by defeat28 at1health. No natural-input replay/hardware claim.
Source/probe/code hashes plusallrows in data/amiga-decap-distance.json.
Verifier tools/audit_decap_distance.py; evidence build/amiga-decap-distance/.
Disassembly collision.asm and reaction.asm document the early-return path.
Probe tool adds --health and --record-actors, preserving prior defaultshape;
commands are prompt-serialized, eliminating unnecessary future send delays.

NO AVR game-source/asset/package changes this pass. Previous final11group
verification and exact embedded-payload ROM hashes below remain authoritative.
Port fix still pending: normalize target ranges; far hits sound only without
score/health/phase change; near fatal andheldmiddle ordinary hits preserved.
Fullflash0free requires recovery before newreaction. Contactmustretain guarded
zero-byte localframe andinterruptible return; don't use ordinaryhurt to fakefar.
See verified.json for completed originalmatrix validation. Owned FS-UAE/Xvfb
stopped after audit; original disk/save unchanged.

---

# First-high / held-middle overhead boundary — 23 November 2026

Authoritative root: /home/datastream/dev/uzebox-master/demos/Barbarian.
Read docs/amiga-overhead-boundary.md. Overhead60/61 exact weapon/body equality
now misses against first-high picture6 and held-middle18. Their maximum is6
instead of7; headbutt remains4. All8 relative target/actor/facing comparisons
match original extra reach2. data/amiga-overhead-boundary.json pins comparisons
and preceding reference facts. Existing original probes140overhead/336guard are
reused and hashchecked; no new original emulator run this pass.

Contact reloads pose/state only on equality, then applies expanded guard filter.
Preserve zero-local-frame interruptible PUSH/POP/RET. Initial upper-gate version
exceeded flash; current equality version is final. To recover space the two
GruntSound calls share arithmetic selection between adjacent PAIN1/2 samples.
Independent helper test now6656cases including all256 grunt starting bytes,
priorclash andscoring controls. Independent expanded oracle uses strict bounds.
No IRQ/hardware/EEPROM/audio-buffer/render/UART/canonical-field changes.
Assets/frozen reference unchanged. No future source cosmetics without updating
source-derived ROM compatibility ID and corresponding package verification.

Final builds: full61440flash/0free; public58810/2630free. SRAM3634;SPI130614/
458free;runtime11948;canonical133/snapshot139. Each325293-byte paddedUZE embeds
unchanged263341-byte payload throughPackRom dependency=. Deploy onlychosenUZE:
BARBARIN.UZE SHA256 b3916ca2f47b5748646ecb403f62d3c57e1f78a2673cd77d237da847dae69eff
BARBCENS.UZE SHA256 62ebc5e41323f9508a4c2e35f1e5a65ad2f6c6fd252f69d979c63cf4f9aa7cec

Final evidence:build/amiga-overhead-boundary/verified/final-check.json andlogs.
All11 groups run on exact final ROM hashes (no prior compatibility-ID exemption).
Overhead336each+blockphase144each=960native cases; priorguardcontacts240each;
guardroll648each,strikes180each,ground168each,landing16/air24/noncombat228/
attack274,score/publiccorpse and40tickrollsequences. Guardhelper5544;linked149664/
74832each,54..433observedclocks (fixturemax,notframeWCET),ABI/writes/IRQ pass.
Full2642784logic/sound,wordflags,roundclock,timer/UART,18/17SPI tests included.
Music1200fields/128exactparameterframes each,zeroSDreads/underruns,stack169/190.
Networkfinal.json pins exact fullROM,5checksums,forcedpause/resume,cancel/
disconnect,pausesync andphysicalsync. build-final.log pins packaging/budgets.
Native fixture expected first-high/held-middle hits now stop6; far7 miss. Prior
late/held high block5..7 andpreparation completion14 remain covered.

Next unresolved: distance-dependent fatal/nonfatal decap. Original profile5 for
selectors75/63/64/65 has fatalgap0..1/state9/5000pts, farthergap2..3/state0/
1health/100pts/sound4; far hit preserves phase, so ordinary125pt hurt entry is
not equivalent. Heldmiddle24 remains ordinary125pt/state14. Establish per-target
range before implementing. Other low-strike guard ranges,overlap/crossing/facing,
AI,soundmapping remain. Hardware untested. Fullflash completely occupied;
recover space before further production additions. Compiler trials underbuild
are diagnostics, not final packages.

---

# Guard overhead reactions and phase preservation — 22 November 2026

Authoritative root: /home/datastream/dev/uzebox-master/demos/Barbarian.
Read docs/amiga-guard-overhead.md. Latest fix: picture17 middle-prep/exit andneck
windup now evade overheads. Late high-guard preparation blocks without switching
early to held guard; reference time is retained and held starts at14. Late/held
high guard uses local port gaps5..7, corresponding to original1..3 relative to
the first-high headbutt anchor4(original0). Do not generalize that coordinate
translation to other target classes. First-high6/held-middle18 remain controls;
their overhead far boundary and broader guard ranges still need work.

Contact returns own state38/40 for a preparation clash; incoming callers sound
nonzero results below64 and retain state before normal animation management.
All prior damage/block entries are above63. No sentinel is stored in canonical
state. Expanded oracle uses literal phase IDs and independent gap predicates.
No new canonical/network bytes or IRQ masking; zero-local-frame guarded
PUSH/POP/RET retained. Actor byte accesses use existing compile-time pair checks.
Score adds use one path with adjacent-score assertion; clash sample arithmetic
preserves all256 starting counter bytes. Preserve assets/frozen source and all
audio/render/UART/EEPROM-free work. Previous contact corrections remain covered.

Original overhead probe140cases COMPLETE: selector32,7targets,4roles/facings,
gaps0..4. All returned state/health/points match profile7. Isolated routine calls,
not natural replays. data/amiga-guard-overhead.json pins source/probe hashes and
raw rows. Owned FS-UAE andXvfb:94 stopped. Native newmatrix336PER EDITION plus
phaseboundary144PER EDITION =960total. Ages8/13/14 verify unchanged reference,
retained preparation through13 and held at14, including blocks onfinaltick.

Final flash61434full/58804public,6/2636free (2bytes smaller thanprecedingbuild).
SRAM3634;SPI130614reserved/458free;runtime11948;canonical133/snapshot139 unchanged.
Each325293-byte paddedUZE embeds unchanged263341-byte payload throughPackRom
dependency=. Deploy ONLY chosenUZE, retainingfilename:
BARBARIN.UZE SHA256 a7c8badddf47fc8345baf1a7fe71ee5fcf4dfbcf06d3e7a8a2b95f9322763a3c
BARBCENS.UZE SHA256 7fa40469b66eebd08268f3f1fa0803c23edc7f8015237da84ae35da732ba55b0

Final verification COMPLETE:build/amiga-guard-overhead/verified/final-check.json.
Nine regressiongroups plus two new native matrices pass. Independent combat
helper6400cases cover clashcounter andscore owners/reactions/allattackerbytes.
Updatedguardhelper5544cases;linked149664/74832each,54..426observedclocks,
ABI/writes/interrupts preserved (prior observedmax446,notfullframeWCET).
2642784full logic/ordered-sound comparisons pass; prior guardcontacts240each,
guardroll648each,strikes180each,ground168each,landing16/air24/noncombat228/
attack274,score/publiccorpse,40tickrollsequences pass. Both editions pass1200
musicfields/128exactparameterframes,zeroSDreads/underruns,stack169full/190public.
Timer3640/UART19831,18/17SPI checks pass. Final5networkchecksums,forcedpause/
resume,cancel/disconnect,pausesync,physicalsync pass; copiednetwork-final.json
pins finalfullROMhash. Hardware untested.

Provenance qualification: final cleanup moved layouttypedef tofile scope and
addedcomments. Sourcehash-derived compatibilityID changed. Old tested ROMhashes:
3f4e690cabc9a46411d9632db14f00e87aa25fd66acd9c27014b15c4d74ba32a full,
670c982a3ee9a1971c2135e9ca1a395c40b615d3001256d2f0b63737f5a6cea2 public.
Old/new differ ONLY atUZEoffsets334..337(headerCRC) and1363..1366(networkID).
Every executable instruction,otherconstant,payloadbyte is identical. Some native
reports hashold,othersfinal; retainactualhashes. compatibility-only-rebuild.json
records proof; final_verify.py independently rechecks exact bytewhitelist and
bothacceptedhashsets, plusfinalnetworkrun. Do not claimallnativehashesliterally
equalfinal. editions-before-cleanup.json pinsold; editions.json pinsfinal.
build-final-clean.log is finalbuild; build-initial.log is historical overbudget
candidate. Initial compiler trials are diagnostic only. Source/oracle final
check uses logic-final.log; build_timelines --check confirms production stable.

Next: distance-dependent fatal/nonfatal decap reactions for late guard/prep/exit;
first-high/held-middle overhead far boundaries; broad lower-strike guard ranges.
Overlap/crossing/facing,AI,soundmapping/timing remain. Fullflash only6bytes free;
recover space without changing guarded Contact frame/interrupt behavior.

---

# Guard headbutts, kicks and knees corrected — 22 November 2026

Authoritative root: /home/datastream/dev/uzebox-master/demos/Barbarian.
Read docs/amiga-guard-contacts.md. Newest builds fix three verified rules:
picture17 (late/held high guard, middle prep/exit and neck windup) rejects
headbutts; held middle guard ignores kicks without clash; knees against held
middle guard cause immediate ordinary100-point/one-health damage, bypassing
the old first-tick block reaction. First high-guard picture6 and held middle18
remain headbutt-vulnerable; middle-strike parry remains and sounds once.

Original routine probes COMPLETE:336cases (head/kick/knee,7targets,4roles/facings,
gaps0..3) all match decoded state/score/health. Isolated function calls, not
natural replays. data/amiga-guard-contacts.json archives profiles/source/probe
hashes. Owned FS-UAE and Xvfb:94 stopped. No canonical bytes added.

Contact still has zero local frame and interruptible PUSH/POP/RET. Equality
boundary reloads enemy state late using checked adjacent actor layout rather
than retaining a spill-causing intermediate. Counter paths share reaction
handling; blood commits only on accepted reactions. Expanded oracle keeps
literal independent rules. Frozen reference and user assets remain preserved.
No audio/render/UART/EEPROM or IRQ-masking changes. Preserve preceding duck,
roll,standing boundary rules and ADIW/SBIW N/S model updates.

Final flash61436full/58806public,4/2634free;SRAM3634;SPI130614reserved/458free;
runtime11948;canonical133/snapshot139 unchanged. Both325293-byte paddedUZEs
embed unchanged263341-byte asset dependency with PackRom dependency=.
Deploy ONLY chosen UZE, retaining filename:
BARBARIN.UZE SHA256 5d26309a8b5444cd7a86dc71f8e68938aaa84eed5e3ced168b81169bc66875ca
BARBCENS.UZE SHA256 6a598a0015959aa02a42f51a472b8a2cc211c0b580e85c3a7fa436d79f597ede

Final verification COMPLETE:build/amiga-guard-contacts/verified/final-check.json.
All8regressiongroups andnew nativeguardmatrix pass. New5544helpercases;
linked149664total/74832each,54..446observedCPUclocks,ABI/writes/interrupts pass.
2642784full logic/ordered-sound comparisons pass. New240native PER EDITION
(480total) checks7targets,roles/facings,near/fargaps,health1/12,immediatehurt/
defeat,actualscore andclashfunctioncalls pluscanonicalcounter. Native profiler
must explicitly PROFILE ON; defaultOFF caused an intermediate false zero-count
assertion, not a game failure. Final native-contacts.log andverified/contacts
pass; diagnostic.log is historical failed setup. --focus is diagnostic only.
Test original-row assertions now use archived data rather than transient tables.
Priorstrikes180each/guard648each/ground168each/landing16/air24/noncombat228/
attacks274,scores/publiccorpse,40tickrollsequence,room5checksums pause/sync pass.
Music1200fields/128exactframes each,zeroSDreads/underruns,stack169full/190public;
timer3640/UART19831,18/17SPIspacing. Linked report copied into verified/.
build-final.log pins final build; run.py reproduces8groups pluscontacts group.
Compiler candidates andbefore.inc underbuild are diagnostics, not production.

Remaining definite guard discrepancies: overhead versus late high-guard prep
needs phase-preserving block (existing77forces heldphase tooearly); overhead
versus middleprep/exit/neckwindup has no original reaction; decap versuslate
guard/prep/exit needs nearfatal/farnonfatal split with normalized ranges.
Read-only1,728case guard audit is tools/audit_guard_contacts.py; before/after
logs/results live underbuild/amiga-guard-contacts. Do not copy raw original
distances blindly: port normal standing separation is4 andposeboxorigins vary.
Broader guard/lowercontactranges,overlap/crossing/facing,AI andsoundmapping/timing
remain. Hardware untested. Fullflash is now only4bytes frombudget; any further
fix must recover space while preserving guarded zero-frame contact behavior.

---

# Ducking upper contacts and crouch decapitation fixed — 22 November 2026

Authoritative root: /home/datastream/dev/uzebox-master/demos/Barbarian.
Read docs/amiga-duck-contacts.md. Held crouch picture10 and knee pictures24/10/25
now reject upper attack heights before any contact write. Original selectors
58/10/11/12/91/57 have NO neck/headbutt/decap/front reactions. Ordinary crouch
entry13/rise59 instead have normal decapitation reactions (125points,1damage).
The four damage-entry fatal checks now require sprite!=9. At1health this yields
ordinary defeat, not severing, in both editions. Middle-exit picture17 remains
separate. Lower attacks retain prior behavior; their full fidelity matrix is
still pending, not certified by the frozen-C scope controls.

New original routine matrix256cases: four upper selectors, eight targetselectors,
actors/facings,gaps0/2; reaction/health/points allmatch. Synthetic function calls,
not natural replay. data/amiga-duck-contacts.json pins source/probe hashes and
raw profiles. Owned FS-UAE and Xvfb:94 stopped. No new canonical bytes.

To fit flash, Contact roll-target classification sets one byte flag rather
than keeping several Boolean intermediates live. Expanded oracle keeps literal
independent rules. Enemy-pose access uses existing asserted BARB_ACTOR pairing.
Final Contact remains zero-local-frame, interruptible PUSH/POP/RET with no
hardware/IRQ masking. Preserve the late pose reload and all prior range/roll
rules, model ADIW/SBIW flag fix, assets/reference/audio/render/UART/EEPROM-free.

Final flash61422full/58792public,18/2648free (six bytes saved vspriorbuild).
SRAM3634;SPI130614reserved/458free;runtime11948;canonical133/snapshot139 unchanged.
Both325293-byte padded UZEs contain unchanged263341-byte asset dependency through
PackRom dependency=. Deploy ONLY chosen UZE, retain filename:
BARBARIN.UZE SHA256 26a9c308cfbfffb1788bd6554abf343622c449bf73f85e5e38e23f0aa8697ca2
BARBCENS.UZE SHA256 19f216a9b3fdf5426162d7833f5aeb9f67b116ae831792f2299c51f57856a1e9

Final verification COMPLETE: build/amiga-duck-contacts/verified/final-check.json
pins all eight groups, native hashes, deployment copies and exact embedded
payloads. Groups split music from native to avoid combined-command tooltimeout.
New3648helpercases;linked138576total/69288each,56..440observedCPUclocks,
ABI/writes/interrupts preserved. 2642784full logic/sound passes. New672native
cases PER EDITION (1344total) cover6held/kneeclasses,upperstrikes,actors/facings,
gapsandhealth1/12,plusactualentry/rise125point/health/ordinarydefeat checks.
Native duck log is native-duck.log; finalJSON verified/duck/results.json.
Previousstanding strike180each/guard648each/ground168each/landing16/air24/
noncombat228/attack274,actualscores andpublic16combat32corpse,40tickrollsequences
pass. Music1200fields/128exactframes each,zeroSDreads/underruns,stack169/190;
room5checksums pause/sync,UART19831/timer3640,18/17SPIspacing. Linked-contact.json
copied locally; build-final.log holds final build. The compiler candidates and
before.inc files under build/ are intermediate diagnostics, not shipped results.

Native fixtures publish correct crouch FT boxes (entrymask8/7,held/rise12/3).
Transition neck connects atportgaps1..3,decap1..2 in these fixtures; this pass
certifies reaction/fatality, not a global crouch-range normalization. Do not
replace original raw distances directly: the port's standing separation and
per-pose box origins still need their own comparisons.

Hardware untested. Remaining work: ordinary lower/crouch and guard reach/reaction
matrices, overlap/crossing/facing, AI and sound mapping/timing. Extracted guard
profiles show more pose-dependent rules; check actual port geometry and original
routine before claiming discrepancies or changing them.

---

# Standing-target strike range corrected and verified — 22 November 2026

Authoritative root: /home/datastream/dev/uzebox-master/demos/Barbarian.
Read docs/amiga-standing-strikes.md. Six ordinary strikes (neck,middle,knee,
web/twirl bothpulses,kick,front) exceeded original RELATIVE reach by1cell versus
headbutt. They now exclude exact weapon/body-edge equality only for standing/
idle pictures0..3. Headbutt and decapitation retain their bounds. No global
actor-coordinate rewrite or changes to non-standing targets were made.

IMPORTANT normalization: original actor distance lists cannot be substituted
blindly for port distances, since the port enforces normal standing gap4. Each
maximum minus headbutt maximum cancels a common origin shift: all36 comparisons
now match. At normal port gap>=4: head/web/kickmax4,middle5,neck/knee/front6,
decap6. Raw overlap below normal separation/crossing remains separate audit.

Original324collision routine probes (9selectors x4actor/facing x9distances)
match raw distances,reactions,points andordinaryhealth. Fatal selector26 queues
state9/5000points but health remains12 within that isolated routine, not a new
full death replay. data/amiga-standing-strikes.json pins rows/source/probe hashes.
Owned FS-UAE and Xvfb:94 stopped. Existing userassets/reference preserved.

Production Contact uses unsigned LOCAL state IDs to save flash (canonicalstate
fields unchanged). Initial pose read uses proven adjacent spriteA/B offsets with
compile-time assertion. Reload pose only on equality via volatile SRAM load;
keeping it live caused GCC localframe spills. Preserve zero-byte-frame guard,
PUSH/POP/RET rewriting and interruptibility. Final linked table/ABI/writes checks
pass. Expanded oracle instead uses strict inequality at selected boundaries.

The test AVR model lacked N/S updates for ADIW/SBIW, exposed by a new signed
branch after SBIW. Fixed tests/sfa_avr_model.py, not shipped ISR semantics.
check_avr_word_flags.py passes1,048,576cases:every16bitoperand,eightboundary
immediates,bothoperations; independent signed arithmetic expectedS. Keep fix.

Final builds: flash61428full/58798public,12/2642free. SRAM3634;SPI130614reserved/
458free;runtime11948;canonical133/snapshot139 unchanged. Both325293bytes contain
unchanged263341-byte dependency through PackRom dependency=. Deploy only UZE:
BARBARIN.UZE SHA256 56c0ff974f0909fce5c66ec0f28ccbd6385afe5409fb0b87210e5d5ef8013a37
BARBCENS.UZE SHA256 1a47135af749fd63bb8147003c5ec3d87ded050210972aa3b0a17c74189be772

Evidence: build/amiga-nonroll-reach/verified/editions.json,run.py,logs/results;
new strikes native180 PER EDITION (9pulses,actors/facings,gaps4..8) allpass real
health/scoring. Helper1728new cases;linked131280total (65640each),56..453clocks,
ABI/writes/interrupts pass. Standalone2642784full logic passes,then hostgroupall
pass. Six groups includepriorguard/roll/landing/attack/score/corpse/music/room;
all final checks COMPLETE. verified/final-check.json confirmsfinalhashes,
exactpaddedUZEs/dependencybytes,324originalprobes and36relativecomparisons.
Linked-contact.json is preserved locally. Native combined runner hittooltimeout
duringmusic; separatemusic.log continuation exits0,bothfinalhashesvalidated.
Music1200fields/128exactframes each,zeroSDreads/underruns,stack169full/190public;
room5checksums pause/sync;UART19831/timer3640cases,18/17SPIspacing.
All six groups plus separate360native strike cases pass.
Historical host/results.json is BEFORE; verified/relative is final (36/36).
Helper-only alternate candidates and failed builds under build/ are intermediate.
Do not cite their hashes. Final build log is build/amiga-nonroll-reach/build-final.log.
Hardware remains untested. Next:nonstandingordinarycontacts,overlap/crossing,
facingchanges,AI,soundmapping/timing. Keep audio/render/UART/EEPROM-free work.

---

# Attack-phase roll and neutral-weapon contacts fixed — 22 November 2026

Authoritative root: /home/datastream/dev/uzebox-master/demos/Barbarian.
Read docs/amiga-attack-roll.md. All38 published phases of all8 attacks now use
original roll reactions: immunity, normal0/0..1/0range, first-pulse-only middle/
headbutt phases, and all-pulse0..1 activekick. New data/amiga-attack-roll.json
pins raw original rows/hash; host independently verifies every copied row.

Additional discovered bug: ordinary neutral weapons could hit overlapping boxes
(e.g inactivekick vsroller). Gate only the facing-specific neutral position,
not both offsets: headbutt active offset4/0 must remain valid. Other point
priority/reactions/counters and real scores retain checks. Full final native
attack matrix keeps counterattacks enabled. An intermediate attempt isolated
counterattacks, then was replaced after confirming/fixing this bug. Do not cite
intermediate artifacts/hashes from this pass.

Shared Contact uses a16-byte packed two-bit-per-phase flash table. Published
age: normalA sees g->temps from previous tick; normalB subtracts1 from current
time; outgoingB sees updatedA currenttime. No new canonical fields. Preserve
B's pre-separation outgoing queue. Independent expanded oracle uses literal
phase conditions and neutral-weapon gate; frozen reference remains unchanged.

Compiler now selected shared zero-frame prologue+return (10savedregisters).
Guarded outline pass verifies exact shared prologue/count and substitutes local
PUSHes; verified POP/RET return remains. Linked checks reject CLI/SEI/IN/OUT,
validate ABI/stack and full memory writes. No interrupt disabling introduced.

Both builds final: flash61396full/58766public,44/2674free; SRAM3634,
SPI130614reserved/458free,runtime11948,state133/snapshot139. Both325293bytes,
unchanged263341-byte payload using dependency=. Deploy only chosen UZE:
BARBARIN.UZE SHA256 52b5c416d3d1785dffccfc21ae712a75861e518a5631859c383b191ec735d355
BARBCENS.UZE SHA256 88c212051cff1c24868eaa3ebf8ac7a822372061d58fdbefa3d8403007db5257

Original collision probes COMPLETE:360attack-target +36inactivekick cases,
all agree. Hashes under build/amiga-attack-roll/original-evidence.json. Synthetic
routine calls, not natural replay. Owned FS-UAE and Xvfb:94 stopped.
Final validation COMPLETE. build/amiga-attack-roll/verified/final-check.json
verifies all six groups, both final native ROM hashes, exact padded UZEs and
embedded dependency bytes. Original probes360+36 pass. Host30,720 contact
cases (29,184roll+1,536neutral/active),27,720legacy+gate,960standing,4,512guard;
127,824linkedAVR (63,912peredition),56..427observedclocks,ABI/writes/IRQs pass.
2,642,784full logic comparisons,score68cases pass. All8 reach matrices84/84.
Nativeattack matrix1,368cases PER EDITION (all38phases,pulses,bothactors/facings,
gaps0/1/2,health1),withcounterattacksenabled; verified/attack/results.json and
native-attack.log. Correct target neutral weapon fixture for mirror facing:
Aleft=xA+4,Bleft=xB+4; do not initialize them all atx regardlessoffacing.
Previous fixture attempts used wrong neutral seed and were rerun in full.
Other final packaged tests:168standing,648guard,16landing,24air,228transitions,
274attackstates peredition;8actualscores,16combat/32corpse each;40tick roll
sequences health1/12 pass. Music1200fields/128exactframes each,zeroSDreads/
underruns,stack clearance169full/190public. Room5settledchecksums pause/sync;
UART19831/timer3640cases,18/17SPIspacing. Final build log at
build/amiga-attack-roll/build-final.log; linked-contact.json is copied locally.
Hardware remains untested. Preserve assets/reference/audio/render/UART/EEPROM-free.

The confirmed roll/attack list and neutral-hit bug are fixed and verified; crossing/facing,
AI, other non-roll reach and sound mapping/timing remain broader audit areas,
not certified exact matches or confirmed defects from this pass.

---

# Crouch/guard roll rules and B publication fixed — 22 November 2026

Authoritative root: /home/datastream/dev/uzebox-master/demos/Barbarian.
Read docs/amiga-guard-roll.md. This checkpoint supersedes the standing-only
checkpoint below. Crouch entry/held/rise and high/held-middle guard use original
roll range0/0..1/0 at phases7/14/21. Middle preparation states42/44 picture17
and exit28/31 picture17+protegeD2 are roll-immune, not immune to other attacks.
Shared art17 must not be used as a blanket vulnerability predicate.

New original FS-UAE routine probe:144 cases for selectors24/59/63/64, both
actors/facings, phases36/37/38, gaps0/1/2. Results at
build/amiga-guard-roll/original/results.json. Synthetic routine calls, not a
full original input replay. Remaining classes use preceding decoded/probed
profiles; data/amiga-guard-roll.json pins raw rows/hashes.

An uninterrupted-roll test exposed missed B trips in the preceding standing
patch: physical separation invalidated the published pulse before ContactA.
B now evaluates corrected targets before separation, queues A's existing72/74
entry state with Aoccupe1; A processes it on the next slot. No new canonical
bytes. Contact argument bit1 means corrected-roll-only; unsupported targets and
nonroll handoffs return0 in this mode. Expanded Before oracle uses independent
literal predicates. Do not loosen weapon equality to hide separation changes.

GCC initially emitted a shared Contact return with CLI/SP writes. New guarded
outline pass replaces only verified zero-local-frame shared returns with reverse
POPs/RET and rejects IRQ/hardware/helper access. Final code already compiles to
local POP/RET (rewrittenfalse,seven saved registers). Keep the guard and linked
ABI/memory/interrupt checks. Preserve renderer/audio/UART optimizations.

Final flash61146full/58516public,294/2924free. SRAM3634; SPI130614reserved/
458free; runtime11948; canonical133/snapshot139 unchanged. LUT pages0x600/0x800.
Both325293-byte padded UZEs include263341-byte unchanged dependency payload.
Deploy only chosen UZE and retain filename:
BARBARIN.UZE SHA256 bb4c0b74ff91a47078fc3c4ad30206b8fe86462888e7d0fe7ee507708ce7a293
BARBCENS.UZE SHA256 7ad6b714bbf8d35f4fc27382e1163c770969fe37c8ef181d8d9afa866f94e4f5

Final verification: build/amiga-guard-roll/verified/editions.json, run.py and
logs/JSONs. build-final.log records packaging/budgets. Earlier native-guard/
uses intermediate hashes; sequence-before/ documents the B failure (audit mode,
so its PASS means completed capture, not correct behavior).
Final new rules4512helper cases;27720frozen+960standing;66384linked AVR total
(33192each),44..382observedclocks,ABI/writes/IRQs preserved;2642784full logic
passes; six target reach matrices84/84 each. Native648guard+168standing cases
per edition plus landing16/air24/transitions228/attacks274 and scored contacts,
public/corpse checks. Forty-tick uninterrupted sequences cover both actors,
facings and health1/12, first recovery7forA/8forB, queuedA72/74at7, stable
recovery ref through28ticks, finish and0damage/0score. See final logs for the
completed native music/room/timing evidence. All five groups and separate
sequence pass; final-check.json validates final hashes/dependency bytes. Music
1200fields/128exactframes each,zeroSDreads/underruns,stack169full/190public;
room5checksums withpause/sync;UART19831/timer3640cases,18/17SPIspacing.
Hardware remains untested.

Remaining read-only audit: neck_windup and kick_active each60/84roll reach
differences; original kick selector28 has0..1range all phases. Roll-immune
attack selectors neck65/69/60,middle61,kick27/70,decap69 require phase-aware
correction (same pictures occur in vulnerable/immune phases). Selector50 is
headbutt, not neck. See attack-targets.json and original attack timing data.
Other attack-target reach,crossing/turns,AI,sound mapping/timing remain pending.
Preserve user PNGs/reference; do not run make media. No EEPROM.

---

# Standing-roll reach fixed; contact routing shared — 22 November 2026

Authoritative root: /home/datastream/dev/uzebox-master/demos/Barbarian.
Read docs/amiga-standing-roll.md. Standing/idle pictures0..3 now follow original
roll profiles9/10/11: phases7/21 accept equal actor X only;phase14 accepts forward
gap0..1. Reject behind targets, out-of-range and inactive published weapons.
Trips remain0damage/0points even at1health. Nonhits preserve normal input flow.
Includes standing picture during landing/recovery; other pictures retain legacy
rules. Reference is the preceding executed original matrix and decoded profiles;
no new original replay or hardware session was run this pass.

New barbarian_contacts.inc consolidates four duplicate contact blocks. Preserve
front/throat/middle/leg priority, guard/attack routing, positionSANG, counter
increments and wrap, strict ordering for nonchanged targets. Byte-offset flash
tables are placed after mixer alignment; ISR LUTs remain0x600/0x800. No hardware
access/IRQ masking in the helper. Expanded test oracle keeps legacy branches
and applies literal standing-roll override independently of production helper.

Saves460flash:60952 full/58322public,488/3118free. SRAM3634; SPI130614reserved/
458free; runtime11948; canonical state133/snapshot139 unchanged. Both325293byte
padded UZEs contain complete unchanged asset dependency. Deploy ONLY the edition
UZE and retain filename:
BARBCENS.UZE SHA256 7f5de1f296023cd427114a77c85bc7674f01de1f89def0bc81894a9b2edf5a21
BARBARIN.UZE SHA256 72fe9ff3dda49e71994fe0140aa5e6a1ac788531550a19c67c14e8a861b4be4b

Final evidence: build/amiga-ground-roll/verified; build-final.log records budgets.
Initial native-range/ results use intermediate hashes; cite verified/ground/.
All four verified/run.py groups pass, plus expanded contact-boundaries.log and
linked-contact.json. Standing audit84/84match (previous68differences),960
standing/idle rule/write cases,27720 frozen contact cases,28680 linked AVR cases,
2,642,784 full logic/sound comparisons. Linked call observed44..337 CPUclocks
in these fixtures (not complete-frame worst case),ABI/state writes/IRQ checks pass.
Per edition:168 new full-tick ground cases,16landing,24air-roll,228transition,
274attack states;8scored contacts,16combat/32corpse fixtures. Music1200fields/
128exact parameter frames each,zero SDreads/underruns;stack clearance169full/
190public. Resident bytes match;UART19831/timer3640 cases,18/17SPI spacing;
five private-room settled checksums includingpause/sync pass. All final native
hashes verified. Hardware untested. Frozen references and edited PNGs preserved.

Further audits (table/host,not new original replay): crouch58,heldhighguard81,
heldmidguard24 each68/84range differences. Middle preparation63/exit64 each
60/84differences: original roll profiles exclude them entirely. This is ROLL-ONLY
immunity; e.g middle preparation is still decapitable by other attacks. Picture17
is shared: do NOT blindly widen the standing predicate. Midprep states42/44;
midexit is rise28/31 with protegeD==2, ordinaryrise flag0 differs. Evidence under
next-crouch,next-high_guard,next-middle_guard,next-middle_prep,next-middle_exit.
Other target profiles/attack reach,crossing/turns,AI,sound mapping/timing pending.

Test fixture note: B contacts seed published roll picture along with weapon.
Natural trip fixture enemy changed22->17 to hit at correct gap0. Physical
separation changes post-hit positions, so free roll motion is checked separately;
trip fixture still checks first hit,recovery reference,no repeat,0damage/score.

---

# Landing geometry fixed; standing-roll reach quantified — 22 November 2026

Authoritative root: /home/datastream/dev/uzebox-master/demos/Barbarian.
Read docs/amiga-landing-hitboxes.md. Jump landing21..27, completion28 and early
repeat cancellation now restore standing middle/leg X, leg height20 and normal
decapitation vulnerability. Previously the standing picture retained airborne
leg height18; completion/cancel also retained airborne protection briefly.
Shared restoration and one final publish of the local grounded flag saves12
flash bytes. First/repeat release rules, timing, attack handoff and descending
roll-hit exception preserved. No new canonical state or snapshot fields.

Flash61412 full/58782 public,28/2658 free. SRAM3634; SPI130614 reserved/458free;
runtime11948; state133/snapshot139. All assets remain embedded in a single padded
UZE per edition; both325293 bytes. Retain filenames when deploying:
BARBCENS.UZE SHA256 7fd08c8c6aa08b1b400f1c48cc1f8a090ea3a6a908c78284391249c6cf8a7ff4
BARBARIN.UZE SHA256 8c196f19a6471d07f091482f3540870f42edcb868ce9360c4b9306b317119b57

Evidence: build/amiga-landing-fix/verified identifies final frozen binaries;
parent build.log records both budgets. Earlier fit.log/intermediate binaries
must not be cited as final. New tests check_jump_landing.py (64 geometry/contact
controls) and check_jump_landing_native.py (16 full ticks/edition). Geometry is
checked across clock wrap; host kick-contact controls reset to an ordinary epoch
to avoid host/AVR integer-promotion differences in old attack timer expressions.
Do not infer an actual AVR kick-wrap defect from that host-only observation.
Native noncombat traces now include both actor X and leg heights for auditing.

Final validation: all four verified/run.py groups PASS (host/native/combat/
integration).64 independent landing/low-hit cases,268 air-roll cases,288 roll
states,496 noncombat states,232 recovery states,68 score cases,2,642,784 full
logic comparisons. Packaged AVR per edition16 landing full ticks,24 air-roll
full ticks,228 transition states,274 attack states,8 scored contacts and16
combat/32corpse fixtures. Music1200fields/128exact parameter frames each,zero
SD reads/underruns,observed stack clearance169 full/190public. Resident bytes
match; UART19831/timer3640 cases,18/17SPI spacing,interrupt-enabled foreground;
5settled private-room checksums includingpause/sync. Native result hashes all
match the two packaged files above. Hardware untested.

Read-only tools/audit_standing_roll_reach.py compared84 host contact/reaction
cases against the preceding executed original selector0 matrix;68 differ.
All actor/facing combinations: original phases7/21 accept gap0, phase14 gap0..1;
port accepts gap1..5 at each phase. No ground health/score discrepancy (0/0).
Both strict-order equality rejection and excessive weapon reach need correction;
shortening the weapon offset alone does not fix equal-X contacts. Evidence in
standing-reach/results.json and reach.csv. Standing roll behavior unchanged here.
Other target/guard/crouch profiles, remaining attack ranges, crossing/turning,
AI and original sound mapping/timing still need comparison. No hardware tests.

---

# Descending jump / roll collision correction — 22 November 2026

Authoritative root: /home/datastream/dev/uzebox-master/demos/Barbarian.
Read docs/amiga-roll-air.md. Original collision routine0x2e5c6 was directly
executed in initialized FS-UAE for240 cases: both actor roles/facings, four
jump/standing selectors, three roll profiles, distances0..4. Actual outputs
match the decoded table. This is controlled function execution, not an input
replay. Volatile emulator memory only; disk/save state untouched. Owned private
FS-UAE and Xvfb:94 stopped.

Corrected descending selector56: first/third roll contacts deal1 damage and
award100 within2 actor cells; middle contact trips harmlessly within1. Early
jump/apex remain unaffected. New predicate in existing BarbarianHandleJump
phase14..20 dispatches through normal source reaction handlers in the same
pass. Requires an active published roll weapon; no repeat on held pictures.
Scoring reaction kinds0 ordinary/1 decapitation/2 knockdown distinguish air
hurt100 from trip0 without new canonical state. One-health victims use normal
defeat; both editions retain their established censorship behavior.

The38-byte hit-sound helper was moved into existing pre-mixer alignment space,
with no semantic sound change. Mixer tables remain at0x600/0x800. Flash61424
full/58794 public,16/2646 free. SRAM3634; SPI130614/458free; runtime11948; state133
and pause snapshot139 unchanged. Preserve original references and edited PNGs.

Only deploy the single padded edition UZE, retaining its filename. Both325293
bytes with complete PackRom dependency payload embedded; no separate data files:
BARBCENS.UZE SHA256 2ef8dc6d30c6245e48847b9b75ab8f8b1f87e15266dda752a45e69201d222d65
BARBARIN.UZE SHA256 f5e449df1514eba6a6d41a8ae8cb72ca3cb363f4435625f110390453f49e912e

Evidence: build/amiga-roll-air/verified/ identifies final frozen binaries.
Original matrix/console logs under original-matrix; portable descending cases
and hash in data/amiga-rom-roll-air.json. Parent build.log identifies budgets.
Earlier intermediate build logs/artifacts must not be cited as final.

Final validation: all verified/run.py groups PASS.268 independent air-roll
cases,288 roll states,496 noncombat states,232 recovery/contact states,68 score
contacts;2,642,784 full logic and2,365,440 movement comparisons. Actual AVR per
edition24 air-roll full ticks plus228 noncombat/roll/trip states,274 attack
states,8 scored contacts,16combat/32corpse fixtures. Native music1200fields and
128 exact parameter frames each;zero pf_read/pf_lseek/LoadBG or underruns;
observed stack clearance169 full/190 public. Resident regions byte exact.
UART19831/timer3640 cases,18/17SPI clocks,interrupt-enabled foreground;5matched
private-room checksums includingpause/sync. All native JSON hashes verified.
No hardware results. Original matrix240 cases all match expected rules.

Remaining: standing roll reach retains legacy port geometry, while original
profiles9/11 allow only gap0 and profile10 gap0..1. Full target/guard/crouch
matrix, normalized attack reach, crossing and AI remain pending. Landing-phase low hitboxes
also need a targeted comparison (jump helper retains airborne leg height until
standing dispatch). Sound mapping
and knockdown sound timing are not fully certified. No hardware tests performed.

---

# Original roll phase corrections — 22 November 2026

Current authoritative root: /home/datastream/dev/uzebox-master/demos/Barbarian.
Read docs/amiga-roll-timing.md, then preceding checkpoints. Forward/back roll
now take35 ticks in five7-tick phases. Forward steps1/4/2/4/1; backward
-1/-5/-2/-2/0. Poses11/12/13/14/16 and16/14/13/12/11. Three forward contact
pulses7/14/21 and roll sound14. Held rows prevent repeating events. Existing
crossing resolver and attack handoffs retained. Internal forward state remains
32/34 through the rising phase; end resolver runs at35. No renderer changes.

Static SRAM3634 (32 saved); SPI130614 reserved/458 free (312 saved), runtime11948.
Timeline maximum104 bytes (actor limits79/104). Flash61348 full/58716 public,
92/2724 free. Canonical state133 /snapshot139 unchanged. No interrupts masking,
UART/renderer/audio regression, reference or edited PNG replacement.

Deploy ONLY the single padded UZE, retaining filename. Both325293 bytes with
all assets embedded using PackRom dependency support:
BARBCENS.UZE SHA256 7fcaa65d80e90a9aa9bd9d80e18f762f07c51ef6f379257299b17e2f7327a1c9
BARBARIN.UZE SHA256 cf2ec1e477a3ceff36dd74172966943d9031b28fabc288726ecf978801ee724f

Final evidence: build/amiga-roll-fix/verified, build.log, editions.json. Parent
logs/native-rolls include intermediate builds; cite final verified hashes.
New FS-UAE captures forward/back:112 verified single-field intervals. Backward
16->6 confirms unconstrained -10. Forward10 starts too near opponent; later
travel is collision-constrained. Unconstrained +12 comes from table/oldertrace.
Owned FS-UAE/Xvfb:94 stopped. No hardware tests performed.

Final validation: ALL PASS host/native/combat/integration; extra targeted
native trip/recovery probe passes both hashes.288 independent roll states across
both actors/facings,232 recovery states,496 noncombat states,68 score contacts;
2,642,784 full logic comparisons. Packaged AVR per edition192 noncombat/roll
states plus36 targeted trip states,274 attack states,8 hit awards,16 combat and
32 corpse/censorship fixtures. Resident assets byte exact. Music1200fields each,
128 exact parameter frames,zero SD reads/underruns,observed stack clearance169
full/190 public.19,831 UART/3,640timer phase cases,18/17SPI spacing,5 matched
private-room checksums includingpause/sync. All native JSON hashes verified.

Remaining: original roll profiles9/11 vs airborne selector56 award100/remove1;
port still treats all rolls as harmless trips. Ground trips0damage/0points match.
Full target/profile matrix, normalized reach, crossing behavior and AI remain
pending. Do not claim complete collision equivalence or change raw distances
before normalizing sprite/body origins. All12 original profiles exclude hurt
and knockdown selectors, confirming preceding invulnerability correction.

---

# Gameplay fixes and continued original-ROM audit — 22 November 2026

Current authoritative root: /home/datastream/dev/uzebox-master/demos/Barbarian.
Read docs/amiga-rom-gameplay.md. This implements the pending gameplay fixes in
next checkpoint, plus hurt/knockdown protection and phase corrections. Frozen
reference and edited PNG inputs preserved. No hardware verification performed.

Corrections: reaction-only scores125/100/100/100/125/200/5000/125; jump28ticks,
29tickrepeat, first-release completes/repeat-release cancels; crouch/rise7;
highguard retreat2/settle14; middleguard7entry/7exit, fatal-decap protection
only when held. Ordinary recovery44/43/0 at0/7/14, releases21, recoil2+2;
knockdown45/46/47/59 at0/7/14/21, releases28, recoil2+3. Hurt/falling pictures
reject fresh contacts. Existing fall sound and headbutt suppression retained;
its exact original sample mapping/timing remains pending.

No canonical-state expansion:133 bytes, pause snapshot139; SRAM3666. Reuse
spriteavance5 for jump completion and protegeD2 for middle-guard exit. ROM
flash61348 full (92 free),58716 public (2724 free). SPI130926 reserved/146 free;
runtime12260. Program padding uses proven rounded/clamped read end, not an
unnecessary full cache. Renderer/audio/UART ownership and IRQ behavior retained.

Both packaged ROMs are325605 bytes, padded60KiB code plus embedded dependency.
Deploy ONLY default/BARBARIN.UZE or default/BARBCENS.UZE, retain filename.
BARBCENS.UZE SHA256 e64e1b9dd2a9ab6c79a8b2892bd78bd6450b2c8476845fbd3207fe4aa12efc54
BARBARIN.UZE SHA256 14951766c3243c0a8ae07294b5e52e73e315a5fd830734cf60acbde7e72bd9db

Evidence: build/amiga-gameplay-fix/verified/ is the final frozen-build run;
build-final.log and verified/editions.json identify it. Earlier logs in the
parent directory refer to intermediate binaries: do not cite them as final.
Original first/repeated release traces jfirst/jrepeat, highguard screenshots
under guardpic, and original reaction tables under build/amiga-other/.
Owned FS-UAE and Xvfb:94 stopped; no shared displays touched.

Final validation: all four verified/run.py groups PASS (host, native, combat,
integration). Independent232 recovery/contact cases,496 noncombat states,
68 scoring cases;2,642,784 compression-equivalence passes and2,365,440 movement
cases. Actual AVR each edition:120 noncombat/recovery states,274 attack states,
all8 contact awards,16 combat and32 corpse/censorship fixtures. Native music:
1200fields/128exact parameter frames each,zero pf_read/pf_lseek/LoadBG andzero
underruns; observed stack clearance114 full/117 public. Byte-exact resident
assets. Both timer deadlines19831 UART/3640phase cases; SPI18/17 clocks.
Two-console private room:5 settled checksums matched, pause/sync passed.
Strengthened recovery test also proves late standing phase accepts hits.
All final native JSON hashes match the two hashes above. No hardware results.

Remaining: roll travel distribution (totals12/-10 match), normalized contact
reach, full guard matrix, crossing/collision and AI. Do not adjust raw attack
ranges before normalizing original/port image/body anchors. Knockdown lastpose
uses existing port hold art; pixel equivalence and original sound mapping pending.

---

# Further gameplay audit — 22 November 2026

Read docs/amiga-gameplay-audit.md. Comparison ONLY; production code/UZEs remain
at next checkpoint.11 new original-ROM traces/1176 verified one-field intervals,
including40field release windows, guards away from boundary and real-input
middle-hit near/far setups. Evidence build/amiga-other/; original-tables.json,
summary.json, port-other.csv, native-hits/results.json, evidence.json andlogs.

Definite remaining differences: jump repeats29 original fields vs47 portticks;
crouch/rise about7–8 fields pertransition vs12; highguard retreats2cells vs1,
settles about14 vs6; middleguard has an explicit one-phase exit, portimmediate.
Port retains jump untilfinish afterrelease; repeated originaljump mayexit early,
first-jump release needs separateaudit. Rolls total travel match(+12/-10),
ordinaryhit knockback4 and knockdown5 match. Roll timing distributions differ;
firstroll recovery roughly36vs37ticks fromfirstpicture. Ordinaryhitstun21both,
knockdown nominal28originalvs26port. Health12 and oneunitordinarydamage match.

Scoring against ordinary stand, original vs packaged AVR port:
neck125/250, middle100/250, knee100/100, eachwebprofile100/100, kick125/250,
headbutt200/250, decap5000/500, front125/100. Port contact+fatal adds250+250;
do NOT report250 as complete decapaward. Actual original decaptrace5000 and
newmiddlehit100+health12->11 recorded. Actual AVR all8contact/reaction scores
confirmed. Original reaction lastbyte is BLOODINDEX, not damage amount.

Rawcontact rule difference: originalmiddlemiss atx14/18 and16/18, hits17/18;
portfixturehits12/16. Normalize original facing/imageanchors againstportboxes
before directrangechanges. Fullblockingmatrix, invulnerability, crossing andAI
remain unaudited; scores/jump/guardtransitions are clearest nextcorrections.

New audittools tools/audit_other_gameplay.py and audit_port_hits_native.py.
Consoleprobe supportsrelease/setup/maxuntilX. Originaloldprobe kept in evidence.
Disk/savestate unchanged; owned FS-UAE/Xvfb stopped. No hardwaretests or rebuild.

---

# Original-ROM attack/walk timelines adopted — 22 November 2026

Read docs/amiga-rom-timelines.md. Both editions now use individual original-disk
7tick phases: held neck/middle/knee/overhead36ticks, web/kick/walk29, headbutt22,
decap50. Global50Hz, round450unitclock, audio buffering and UART kernel unchanged.
ROM selectors/aliases/attack profiles/sound commands captured in
 data/amiga-rom-attack-timing.json. Override tools/amiga_rom_attacks.py runs after
frozen remake restoration, before compression. Keep references and PNG edits.

Collision checks are single phase-entry pulses: neck/mid/knee/front14,
web7+21, foot/head7, decap28. Keep recovery aliases disarmed. Decap poses
37/38/39/19/20/20/19 at0/7/14/21/28/35/42; movement2cells at0, then1 at7/14/21/42,
mirrored consistently. Headbutt no world-X nudge. Sword whooshes on damage entry;
decap neck-swing7, whoosh28; neck grunt7. Corrected player-B middle windup's
missing exit. Display smoothing12/16 matches new29tickwalk; noncanonical.
Spatial guard/collision/damage rules mostly retain source semantics; NOT full
original combat/AI equivalence or incidental Kick3/A1200 OS stalls.

Both packaged AVR ROMs pass8attacks/274logicalstates each. Independent host/SPI
1096phase/pulse/soundstates each/all4actor-facings; logic2642784, movement2365440,
render21046, packedstartup65536, residentassets, nativeaudio1200fields/both with
128exactparams/noSD/underruns and139/140stackclearance, combat16+corpse32each,
sync910/1820+68/136/774, UART19831/timer3640, SPI18/17, mixer240/258, framesetup pass.
Two-console5checksums plus forcedflowpause/resume, pause/Back/Quit, cancel/disconnect
and sync pass: build/network-room/20261122-054404. No hardware tested.
Obsolete check_uart_timing.py expects removed UART symbols; use passed
check_sync_slots.py for current linked service. No new interrupt masking.

Evidence/rollback build/amiga-timing-fix/: before/source.tar+oldUZEs, current
source-manifest/verification/roms JSON, native-final traces, music/gameplay logs,
portphase/held CSVs, room-results. Prior build/amiga-attacks CSVs restored so
its historical evidence remains meaningful. Generated metadata marks overrides.

Both self-contained padded PackRom dependency UZEs325638bytes, embedded data:
- BARBARIN.UZE SHA3ab22521feb81298f55c7557e19d4f31a6c46e78631ade2cf5566452479a3349, flash61352/88free
- BARBCENS.UZE SHA4335e381f4b3eeb7502773b75a9d156a6ec98e78c6d55cc3615ef6e8b58acbb3, flash58756/2684free
StaticSRAM3666 unchanged; SPI130959/113free, runtime12293 (-27). Default/elf is
original; both debug sets under default/editions. No upload/publication.

---

# Original-disk attack/animation audit — 21 November 2026

Read docs/amiga-attack-timing.md. Verification only; no production code or ROM
changes. Captured all8 fire+direction attacks plus forwardwalk from the actual
ADF, not the2012 remake.12 accepted RAM traces/962 one-field TOD intervals.
Corrected sampler now aligns to PAL line100/101 (313line configuration); failed
fixed312 fire-up-right run excluded, replaced by aligned-headbutt. Kept original
save state/disk intact. Separate fighters through actual walk input, no RAM patch.

Repeated first-phase cadence, original fields vs held-input production A-pass
host ticks: neck36/38 vs47; middle36 vs47; knee36 vs47; web28/29 vs26;
kick29 vs52; headbutt22 vs39; decapfirst separatedcycle50 vs60; overhead36 vs47;
walk29 vs38. These are measured cadence differences, not ready-to-apply constants.
Host excludes full match/render work; original OS/main-loop stalls vary. Selector
aliases/opcodes/hitboxes/sounds, mirrored/release/interruption paths remain to map.
Do NOT globally rescale50Hz or use the round timer as an animation oracle.

New tools: tools/amiga_console_probe.py, tools/audit_attack_timing.py.
Evidence build/amiga-attacks/: aligned*/trace.json, RAM/screenshots/console logs,
attack-summary.json, port-phases.csv, port-held.csv, evidence.json. Original
interpreter PC2d576, ordinary selector write2d7d0, table A4+1637 rows41bytes;
actor current/previous selector+12/+13, script index+14, state+15 (mask7f).
State bit7 completion does not immediately clear selector/state. Separate decap
moves x5->11 and secondcycle defeatsopponent; exclude victory from recoveryfit.
Production UZE hashes unchanged from next checkpoint; no build needed or run.
No Amiga/Uzebox hardware tested. Owned emulator/Xvfb stopped after audit.

---

# Amiga-derived round clock adopted — 21 November 2026

Read docs/amiga-round-clock.md. Both editions now start the round counter at45
whole units plus0 fractions, matching the disk's450 internal units. One unit
is consumed every7 simulation ticks; the zero whole-unit tail must finish
before timeout. Nominal full round3150 ticks/63s at50Hz. All six round resets
and startup reset the fraction; freeze/rollback includes it. This does not
change global simulation, attack/animation deadlines, rendering or audio.

BarbarianState is133 AVRbytes; pause hash133, snapshot139. Additional SRAM is
absorbed by alignment (static3666 unchanged). Packed startup now omits/clears
its trailing zero scores/fraction directly, avoiding a whole-pose SPI-bank
spill. Runtime12320 bytes (-6), SPI130986 reserved/86free. Both padded PackRom
UZEs are325665 bytes, embedded assets; no runtime DAT deployment.

Independent host22057 clockstates/seven wrapepochs, finalzero fraction/paused
calls; BOTH actual AVR local rounds timeout exactly3150 ticks and release both
fighters. General logic2642784 passes with explicit ROM timer reset override
(the frozen remake source remains unchanged); source/reset256 and packedstartup
256+65536 pass. Native assets, audio1200fields/both128exactparams/zeroSD/underruns,
public/original16combat+32corpseeach and910/1820sync,68/136/774lows pass.
Pause13312/CRC1024/snapshot512, linkedUART19831 andtimer3640,SPI15518/17,mixer864240/258
pass. Five settled two-console checksums plus pause/Back/Quit/flow pause/resume;
room report build/network-room/20261121-232617.

Reference is supplied1988ADF onA1200/Kick3/PAL. Four short samples show7field
intervals, but original OS event delivery can stall: tail222->0 took1633 fields
versus steady1554. We match counter and nominal cadence, NOT incidental OS
stalls. No A500/Kick1.3 hardware accuracy or all-game fidelity claim. The port's
nominal63s may stretch under render stalls;3150 logicalticks is verified.
Remaining original-ROM audit: movement/attacks/AI/hit/defeat cue timelines.
Hardware not tested. No publication/upload. Budgets/hashes:
- BARBARIN.UZE: flash61330 (110free), SHA256 351b365f0d80d857b620b56d60ee944b499e705eda928625a121eb58dff96af4
- BARBCENS.UZE: flash58736 (2704free), SHA256 cc9c06199a4ba67dbf4f8520f9ba0a29983ea2d8417da40c9174db35f6abc38e

Evidence/rollback:build/amiga-round-clock/ (before/source.tar and oldeditions,
clock/logic/reset/startup/native/full-round/gameplay/sync/SPI/mixer/pause/network
results, original-tail-start/end,roms.json,source manifest). Native full-round
harness uses100-field batches to stay within debug API wait limits.

---

# Original game boots with supplied Kickstart — 21 November 2026

Supersedes the AROS loader block below. User provided resources/Kickstart v3.0
r39.106 (1992-09)(Commodore)(A1200)[!].rom. Valid512KiB checksum ffffffff;
SHA256 293beea59d7de4caab3e07223d66e844ad5268eb06a04f405b523a0a1543d64c.
FS-UAE3.1.66 A1200/68020/PAL now boots game. Kick3 startup stops at nonexecutable
.info; at DOS prompt execute shylock then main.new, bypassing intros/.info
without altering disk. F1 one-player, F2 two-player confirmed; demonstration
fight runs. Isolated Xvfb:94, config build/amiga-rom-audit/kick30.fs-uae.
Mouse on port0, keyboard joystick port1 (arrows/rightCtrl). Console debugger
enabled, Alt+D. Save State1 under runtime-kick30/Save States/kick30/ auto-loads
a two-player gameplay baseline. FS console can run from tools exec tty.
All emulator processes stopped after audit.

First independent discrepancy: original two-player timer initializes450 at
PC2c78c, displayed45 (decimal formatter buffer+2 renders two digits).
Port initializes60 at Barbarian.c726/1094; ticks when temps>chrono+50.
Original saved-run A4base26e80, counter27008; decrementPC2c6f6 on event400000.
Watch trace values300..296 have CIA-A TOD1dff,1e06,1e0d,1e14,1e1b:
four consecutive7-field intervals. Thus this setup displays a decrement per
70PALfields, inferred1.4s; NOT an A500/Kick1.3 timing result or a complete-round
measurement. Do NOT simply change60->45: displayed values and internal tick
units differ, and total real-time round lengths could be close. No game code
changed. More movement/attack/AI/hit/cue/round testing still needed.

Evidence build/amiga-rom-audit/: results.json, kickstart.json, game-ram.bin
(2MiB), saved state, timer-watch.txt, timer-reset-watch.txt, timer-disassembly.txt,
kick30 screenshots (including demo/combat/two-player45), config/logs. RAM addresses
specific to saved run; disassembler effective-address comments from later ROM
CPU context must not be mistaken for the game's A4base. Timer step trace is
conclusive for this configuration; broad original-ROM equivalence is unverified.
ADF and both production UZE hashes unchanged.

---

# Original Amiga disk audit started — 21 November 2026

User supplied resources/Barbarian - The Ultimate Warrior (1988)(Palace)[cr BS1 - TKT - INA][a].adf.
SHA256 0666ee45d6be858a939e499d248173e53f6aa6d26196449e7685a983c3c6eaaf.
901120-byte DOS0/OFS disk. New tools/audit_amiga_disk.py verifies bootblock,
root/file/directory/data checksums and extracts55 files under build/amiga-rom-audit/.
208 directories include a crack-group nested directory chain. Startup runs
.info,LB,bar,shylock,main.new. This is independent of the FL2012 remake source.
Existing check_logic.py --spi rerun:2642784 passes, but only proves agreement
with its remake-derived reference, NOT the1988 ROM.

Locally extracted Ubuntu FS-UAE3.1.66 and Xvfb under build/amiga-rom-audit/emulator/;
no global emulator installation. Isolated display:94, A50068000PAL, internal
AROS. Both crack intros boot and exit on held left mouse; then main.new stays
at The game is loading. No gameplay timings/logic comparisons completed.
Need an A500-era Kickstart ROM path for next boot attempt (asked user). Do not
claim AROS proves original timing or that gameplay matches. Config/log/screenshots,
disk.json/results.json and extracted files saved under build/amiga-rom-audit/.
ADF hash unchanged; both production UZE files untouched. No asset imports.
Comparison scope once running: movement/pose cadence, all attacks and reach,
guard/collision/damage, defeat/decap/laugh/cleanup cues, countdown/round/AI pacing.
Match logical PAL frames to the port's50Hz simulation, not its60Hz scanout fields.

---

# Game EEPROM code removed — 13 November 2026

The private AVR kernel no longer reads the EEPROM signature or formats EEPROM
on startup. Removed its byte routines, block/format API, structs, constants
and private linker declarations. The shared bootloader and historical reference
sources were not changed. No gameplay setting depended on EEPROM.

Both editions rebuilt: 156 flash bytes saved per ROM (194 original / 2,790
censored free), static SRAM 3,666, SPI RAM 80 free. Each remains a single
325,671-byte PackRom UZE; the appended payload is byte-identical.

Both linked images have no EEPROM code symbols, EEPROM data, or direct EEPROM
register access. Both booted for 600 fields in isolated CUzeBox instances with
an invalid EEPROM signature: all 2,048 bytes unchanged and no register
watchpoint hits. Startup/menu/eight scene loads, both editions' combat, linked
UART timing, mixer and SPI checks passed. Hardware not tested.

Evidence and rollback: build/no-eeprom/. Updated ROM hashes:
- BARBARIN.UZE: ae6d75cefa25e82ad828108812e6101af8e5a1de01181a39526ea80dffb43819
- BARBCENS.UZE: 96976acd10659cf3e5d73c08957ecf12cc6b15644a6cea06fe2ea57511d6983c

---

# UzeNet UART flow ownership — 12 November 2026

Read [docs/uart-flow-ownership.md](docs/uart-flow-ownership.md). Active UART
READY and PA7 are video-owned. Foreground publishes barbUartPause, clears it
during cancel reply, disables UART before abort. SDK active fault publishes
phase only. Non-nested post-sync slot checks the earlier Timer1 compare
without waiting. Callback exit skips the slot and preserves I. The scanout
TX mask uses the verified single-page ring and leaves SPI/pixels/sync exact.
No added interrupt mask; cancel reuses its fully encoded request buffer.

Linked 19831 UART cases and 3640 timer phases pass; UART tail at most158 clocks
plus15 epilogue, admitted with at least256 clocks. SPI155 (18/17), mixer864
(240/258), both framebuffers/all28 cameras pass. Native startup/menu/eight
loads, both editions' combat, and two-console online sync have only 910/1820
intervals and 68/136/774 lows. Five matching network checkpoints, forced
PA7/READY pause/resume and cancel/disconnect through synchronized Quit pass.
Hardware not tested. Evidence: build/uart-owner/ and build/network-room/20261112-120628.

Each default UZE is 325671 bytes and contains the byte-identical PackRom
dependency payload. Static SRAM3666, SPI80free, flash38/2634free.
- BARBARIN.UZE 482f2b00ba2579ab1bbcfb40725e416164dd22f4799104a283146f9b55f73a12
- BARBCENS.UZE c937bfca6ca1b98cc05bf7c440c8b9ddec218d390d649f37d824ab537b169f4b

No upload/publication. Historical measurements below refer to their recorded ROMs.

---

# Edition filenames adopted — 7 November 2026

The user's deployable targets now both live directly in default/:
- default/BARBARIN.UZE: original full blood and decapitation.
- default/BARBCENS.UZE: censored/public display edition.

Run `env UZENET_DIR=/home/datastream/dev/uzenet-master/custom-firmware make -C default editions`.
Both can coexist on the SD root; retain filenames. Each alone is a complete padded
325671-byte UZE with concatenated packrom dependency assets; no runtime DAT files.
`make BARB_PUBLIC=1` now writes BARBCENS.UZE without overwriting BARBARIN.UZE.
The edition builder still keeps debug artifacts under default/editions/original
and public, with the corresponding UZE filenames. Its last compile remains
original, so default/Barbarian.{elf,sym,lss,map} describe BARBARIN.UZE.

Runtime pf_open and generated FAT 8.3 matching are edition-specific. Native
fixtures/profile helpers preserve the proper name; historical public archives
named BARBARIN.UZE remain supported. The obsolete generated
editions/public/BARBARIN.UZE is removed by the builder to avoid ambiguity.
README.md and docs/public-display.md now document these deployment paths.

Only ROM differences versus preceding checkpoint are filename strings (public)
and regenerated four-byte source-derived network compatibility tags (both).
Compared all61440 program bytes with only those expected replacements; assets
are byte-identical. Budgets unchanged: original61430/61440(10free),public58836
(2604free),staticSRAM3665,SPI130992reserved/80free. New hashes:
- BARBARIN.UZE f6232e4e503574c9ac767076ea1cb31d4f7a7eab353440ceb04566aeb193a4fa
- BARBCENS.UZE 3f8a011972f0dbea439b34fb6d329fbcea071be49a335e126d37e58f7e339d1d

Evidence/rollback:build/edition-names-20261107/ (before/,roms.json,native/,
build.log,source/rollback manifests). Both filenames pass native boot/data loading
and1200-field combat:128 exact parameterframes,score unchanged,zero music/SFX
underruns andzero combatSD calls;stack142/143 observed. Same counters as before.
No upload/publication or physical hardware testing.

---

# Shallow idle music producer adopted — 7 November 2026

Read [docs/sid-prepare.md](docs/sid-prepare.md). Authoritative source remains
`/home/datastream/dev/uzebox-master/demos/Barbarian`. Supersedes hashes/budgets below.
SidPrepare AVR now lives in platform/audio_refill.s; C retained for host oracle.
Early enabled/busy/fault/full exits touch no stack. Work preserves only byte
count r16 across ABI-clobbering helpers (three fewer saves). Keep busy set before
helpers, scratch only in shallow mainwait, room bounded by128queue/end, wait
beforeSPI ownership, publish head afterwrite, releasebusy evenzerooutput. No
interrupt masking, added storage, rules, cue, graphics or packaging changes.
SidGenerate is noinline/used for assembly alias in audio.c; queue constants come
from generated layout in tools/build_sfa.py. Generator/fullrefill algorithm stays.

Linked18531 cases: all16384 queuepairs,nonboolean flags,all0..16byte outputs at
room1..127,6259 recursivehelperattempts. Whole staticmemory/ABI/arguments/order exact,
head-last, no individual slowdown, idle no stack. Full exit41->25 cycles including
RET; active saves11(nonzero)/12(zero). This is idle poll overhead, not gameFPS.
All3 full-song PCM exact staged/starved/reentry/wrap/scratch/switch. Native both
1200fields:128 exactparams,score unchanged,zeroSD/underruns,998/1000light renders,
stack142/143 observed. Polls~1.37m->1.56m/20sec; playback8002frames/16556flushes/
49275writes/2139rateupdates unchanged. New alias initially broke name-based
native profiler; changed call lookup to linked address and rerunbothPASS.
SPI15518/17,mixer864240body/258wrapper/192FIFO/90auxstates/noISR SPI,LUTpass.
Heavy6x24:144 exactsubmissions,HUD exact,zero underruns,stack113 observed (bottom64
untouched,notexhaustive). Matched mean/maxms:
moving18.258->18.260/27.971->27.971; wound15.171->15.169/20.122->20.122;
camera18.577->18.570/31.482->31.467; poses25.153->25.130/32.141->31.823;
blood18.305->18.344/27.921->27.812; decap14.577->14.480/26.617->17.369.
Mixed means/phase-dependent timing; no whole-game FPS/exhaustive worst-case claim.

Flash original61430/61440 (10free),public58836 (2604free),saves8bytes.
StaticSRAM3665,SPI130992reserved/80free unchanged. Each single325671byte padded
packrom dependency UZE; assets identical aa656e048c79d9c7a10c7d813467e7c542592cb59af3b9f6305d205317edbf3e.
Defaultoriginal;deploy onlyselected BARBARIN.UZE.No upload/publication;hardwareuntested.
Hashes:
- Original e3cd78952c39e5d3145306aacac32eb238a338d3fec33b853b9365aaf4643047
- Public 627c0c654593d2f165bf55ee0ba3a8d2ef336a9e5248deda6f30a70a408002a4

Evidence/rollback:build/prepare-gate-20261107/ (before/,prepare.json,music.json,
native/,final-profile/,linked logs/JSON,budgets/results/source/rollbackmanifests).
New tests/check_sid_prepare.py; native checker modified for address-basedcalls.

---

# Exact SID packing shortcut adopted — 7 November 2026

Read [docs/sid-packing.md](docs/sid-packing.md). Authoritative source remains
`/home/datastream/dev/uzebox-master/demos/Barbarian`. Supersedes hashes/budgets
below. Only platform/sid_pulse.s changes runtime code. Envelope width trials
were REJECTED (flash overflow); resident_envelope.c is byte-identical to before.

SidRender uses ZL for voice one's pulse threshold and r0 for waveform/MUL
scratch, leaving callee-saved r14 untouched. Removes one push/pop: 4 cycles and
one transient stack byte per call. Sum -45..45 +64 gives 19..109; bits3..6 equal
8+floor(sum/8). Low nibble shifts down; high nibble shifts left and masks,
saving2 cycles per completed byte. Exact saving4+2*floor((n+half)/2) per batch
(36 for32samples), no waveform dependence. Preserve pulse threshold through MUL,
zero register, phase/half/low state, SREG/T and interrupt-enabled foreground.

Linked10982 cases/252186 samples: exact whole memory/ABI, no individual slowdown,
all waveform masks,500 splits,91 signed sums/both half states,1600 states per
song. Aggregate13427477->13133863 CPUcycles (2.19%, synth only), catalog2.36%.
Native both1200fields:128 exact parameter frames, score unchanged, zero combat
SD/underruns,998/1000 light renders. Observed stack142/143. Envelope flush16556,
writes49275/rate updates2139/frames8002 unchanged. SPI15518/17, mixer864240body/
258wrapper/192FIFO/90auxstates/noISR SPI and active/fallback LUT checks pass.
Heavy6 modes24each:144 exact fighter submissions,HUD correct,no underruns;
observed stack134,bottom64 untouched (not exhaustive). Matched mean/maxms:
moving18.367->18.258/29.029->27.971; wound15.030->15.171/29.248->20.122;
camera21.281->18.577/31.383->31.482; poses25.589->25.153/32.786->32.141;
blood18.410->18.305/27.983->27.921; decap14.015->14.577/17.395->26.617.
Timing mixed despite sampled peak improvement. No whole-game FPS/worst-case claim.

Original flash61438/61440 (2free), public58844 (2596free); staticSRAM3665,
SPI130992 reserved/80free unchanged. Each single325671-byte padded dependency
UZE, assets identical aa656e048c79d9c7a10c7d813467e7c542592cb59af3b9f6305d205317edbf3e.
Default original. Deploy only selected BARBARIN.UZE. No upload/publication;
physical hardware testing remains. Hashes:
- Original 966969fd07baa30d9ad3af7cd5602e5e1eeb782cd4ea52d315a389a1f9771c5d
- Public cb2a1aa7c84aa52da2a1f32abe0771622cd0edf5d468f5b383f5d3867529cae5

Evidence/rollback:build/envelope-width-20261107/ (before/,kernel.json,native/,
final-profile/,budgets/results/source-manifest). Name reflects rejected24bittrial:
6SRAMbytes saved but36flashbytes overflow (20 with32bit updaterate local).
Do not adopt those prototypes. tests/check_sid_kernel.py now includes signed
packing boundaries, per-case no-slowdown and current baseline ROM filename.

---

# Span tail shortcut adopted — 7 November 2026

Read [docs/span-tail.md](docs/span-tail.md). Source remains
`/home/datastream/dev/uzebox-master/demos/Barbarian`. Supersedes hashes/budgets
below. Only platform/compositor.s changed in production; pair kernel/audio/assets,
all cues, rules, both editions and networking remain unchanged.

Leading single pixels leave lo even. After pairs, an even exclusive right edge
has no final single pixel, so skip lo/source-phase reconstruction and go to the
existing blade overlay. Those scratch values have no remaining consumer before
next actor. Zero-pair rows use LSR carry through BREQ to choose the single painter
or overlay, preserving their original timing. Reversed tail displacement uses
NEG+ADD instead of SUB+jump, saving one instruction/cycle. Keep SREG/T contract.

Savings: paired-even rows7/8 cycles forward/reverse; reverse paired-odd1 cycle;
other paths unchanged. Linked4800 span cases: exact whole memory, SPI transactions,
ABI, independent source pixels, no individual slowdown. Aggregate1680342->1673773
cycles (0.39%); NOT overall render/FPS. Row preparation1800 cases unchanged
memory/cycles;2400 ranges/blood bounds/pair builds pass. Both editions native1200
fields:128 exact music frames, score unchanged, zero SD calls/audio underruns,
light renders998/1000 (~50Hz). Native stack140/137 observed. Heavy all6 modes
zero underruns, exactHUD/all144 actor submissions, observed stack95 bytes,
bottom64 untouched (not exhaustive bound). Retained/invalidation/online paths,
immutable game state/HUD convergence and six final viewports exact. SPI15518/17,
mixer864240body/258wrapper/192FIFOwrap/90auxstates/noISR SPI, LUT checks pass.

Matched heavy mean/max ms: moving18.386->18.367/29.082->29.029;
wound15.436->15.030/29.287->29.248; camera21.286->21.281/31.398->31.383;
poses25.253->25.589/32.661->32.786; blood19.084->18.410/28.874->27.983;
decap14.011->14.015/17.398->17.395. Highest sampled32.661->32.786 is slightly worse.
Do not claim overall FPS gain or improved exhaustive worst-case rendering; raster
phase affects these samples. Baseline12-frame profile only located hotspots.

Original flash61440/61440 (0free), public58846 (2594free), costs2 bytes. Static
SRAM3665 (431 for stack), SPI130992 reserved/80free unchanged. Both single325671-byte
padded packrom dependency UZEs; appended assets byte-identical. Default original;
deploy only chosen BARBARIN.UZE. No upload/publication; physical hardware testing
remains. Hashes:
- Original f7efc3a51088ba3a354099904f688dc1039c4c70bba05dfd2a37d63c5c572561
- Public c605dceb47d9833c6d49348ae899f5f9371a8d58aeced83617e2ae4dcf5eeaf1

Evidence/rollback:build/span-paint-20261107/ (before/,compositor.json,final-profile/,
native/,retained/,model logs/JSON,results/source-manifest). Initial unconditional
blend trial was REJECTED: actual pose opaque100414 vs partial12388 predicts101724
extra cycles over sampled phases. Production blit_pairs.s byte-identical to old.
rejected-unconditional.s is a prototype, not production. No threshold changes.

---

# Exact fast pitch conversion adopted — 7 November 2026

Read [docs/pitch-conversion.md](docs/pitch-conversion.md). Authoritative source is
`/home/datastream/dev/uzebox-master/demos/Barbarian`. Supersedes prior hashes and
budgets. Envelope span semantics, songs/cues, graphics, rules and networking stay.

`platform/resident_envelope.c` replaces the pitch division with an upper-half
multiply, one-bit shift and exact signed-residual correction. 10263/40480 reduces
to933/3680. Initial candidate uses33231/131072; residual range is -1839..1886 over
all65536 inputs, so low-word products are exact. Preserve ties-to-even and the
upper-half extraction (direct >>17 generated an expensive AVR shift loop).

Shared noinline finish_span barriers offset code size; its active path tail-jumps
to flush_span. Removed redundant init stores: real ScoreInit writes volume first;
ResidentMusicFrame resets private at/wrote before use. Keep those contracts.
No additional static SRAM, SPI storage, lookup tables or output approximation.

New tests/check_sid_pitch.py: all65536 inputs exact in host AND linked AVR, all18
ties,428 exact corrections, ABI/zero register intact, noIO or interrupt masking.
Actual linked helper70..73cycles (mean70.99) vs separately compiled old standalone
formula620..660cycles (310 samples,mean641.18). ~89% fewer cycles for pitch only;
not all music/gameplay. Baseline timing has a standalone calling context, not
identical old inlined code. Normal native/render code retains raster interrupts.

All3 full-song PCM still exact staged/starved/recursive/wrap/scratch/reset.
Frozen envelope200000 states/5000000 writes/4096 amplitudes plus zero-time faster
rate and sustain-boundary cases pass. Native both editions1200 fields, first128
parameters exact, score unchanged, zero SD calls/audio underruns. Full span
advances16556/writes49275/rate updates2139 unchanged. Native stack136/143 observed;
light renders998/1000 (~50Hz). Heavy six modes zero underruns/exactHUD/144 exact
fighter submissions, stack93 bytes (bottom64 untouched; not an exhaustive proof).
Retained/invalidation/online paths, immutable game state and six final viewports
exact. SPI155 (18/17), mixer864 (240body/258wrapper,192FIFOwrap,90auxstates,noISR SPI),
active/fallback LUT checks pass.

Matched heavy means/max ms: moving18.40->18.39/29.32->29.08;
wound15.92->15.44/29.50->29.29; camera20.79->21.29/31.84->31.40;
poses26.53->25.25/32.25->32.66; blood17.51->19.08/18.74->28.87;
decap14.68->14.01/17.69->17.40. Overall sampled peak32.25->32.66, a regression.
Do not claim universal frame speedup, improved worst-case rendering or whole-match
FPS from the math speedup. Raster/music phase affects per-render composition cost.

Original flash61438/61440 (2 free), public58844 (2596 free); saves2 bytes overall.
Static SRAM3665 (431 for stack), SPI130992 reserved/80 free unchanged. Both single
325671-byte padded packrom dependency UZEs; byte-identical appended asset payload.
Default original. Deploy only chosen BARBARIN.UZE. No upload/publication; physical
hardware validation remains. Hashes:
- Original c8c9cbab875cdfba3d2a796d777245754c0310708238fb1d8dc67438425325d3
- Public bb9cba6acd793dce811c17c1b63bc5059acf1581c987c2dbd669c43639fadfac

Evidence/rollback:build/pitch-fast-20261107/ (before/,native/,profile/,retained/,
pitch.json,pcm.json,model logs/JSON,results/source-manifest). Early C variants were
over flash; only final fitting ROM hashes above are validated/deployed locally.

---

# Exact envelope spans adopted — 7 November 2026

Read [docs/music-spans.md](docs/music-spans.md). Authoritative source remains
`/home/datastream/dev/uzebox-master/demos/Barbarian`. This supersedes prior hashes
and budgets. Idle PCM buffering, all songs/cues, art, rules and networking remain.

UzeSID-inspired event spans: accumulate clock-only time until the earliest rate
crossing across all three voices. spanLimit is capped at 255 SID clocks; this only
forces an early check. Flush pending clocks before real gate/AD/SR changes, then
invalidate the deadline; flush every music-frame tail. Logical envelope clock is
stored clock+spanClocks. Preserve overdue zero-time writes and sustain's overshoot
reset at the original boundary; /30 decay and all ordered write offsets remain
exact. No approximate UzeSID envelope or lost write spacing was copied. Register
voice decoding uses comparisons instead of division/remainder by seven.

Both native editions: over 1200 fields, 8002 music frames/49275 ScoreEmit calls
unchanged; full advances57277 ->16556 (71.1% fewer, NOT 71% fewer music cycles).
Compiler folds advance into flush_span in the shipped ELF. update_rate2139 calls
unchanged. Isolated linked ScoreEmit probes: empty/quiet35-58% cheaper; individual
forced/overdue advances15-18% costlier due to deadline tracking. Only that disposable
probe masks IRQs. Production/render/combat all retain raster interrupts.

Matched heavy24 samples per mode: camera mean20.76->20.79 ms/max32.56->31.84;
poses27.98->26.53/max34.01->32.25; blood19.23->17.51/max29.75->18.74;
wound16.69->15.92/max31.15->29.50; moving18.47->18.40/max29.17->29.32;
decap14.24->14.68/max19.09->17.69. Highest sampled34.01->32.25 (~5.2%).
Not a universal FPS improvement or exhaustive worst-case bound. All144 fighter
submissions exact; changing HUD/both looping effects native stress zero underruns.

All3 full-song PCM exact staged/starved/reset/recursive/wrap. Frozen-envelope
200000 states/5000000 writes/4096 amplitudes plus explicit faster zero-time rate
and sustain reset cases pass, accounting for pending clocks without test flushes.
Native first128 parameters exact, score unchanged, zero SD calls/audio underruns;
stack observed111 original/139 public. Light renders998/1000 across20s (~50Hz).
Heavy stack130 bytes, bottom64 untouched (observations, not exhaustive proof).
Both-edition retained/invalidated/online paths, immutable game state, HUD convergence
and six final viewports exact. Mixer864 (240body/258wrapper,192FIFO wrap,90auxstates,
noISR SPI), SPI155 (18/17clocks), active/fallback LUT checks pass.

Original flash61440/61440 (0 free); public58846 (2594 free), +190 bytes each.
Static SRAM3665 (+3,431 for stack); SPI130992 reserved/80free unchanged. Both single
325671-byte padded packrom dependency UZEs; appended asset payload byte-identical.
Default original. Deploy only chosen BARBARIN.UZE. No upload/publication; physical
hardware validation remains. Hashes:
- Original 200945882b542d9db518e755bb4c7f66b771ca8ac7a1e0a2ff8a37cf1f441ee6
- Public bcd028561a649df5ba75b871188bd7484729181cced716afd6900401cc7523dd

Evidence/rollback:build/music-spans-20261107/. Current reports:final-*,event-envelope,
event-pcm,event-build,calls.json,baseline-native,results/source-manifest. Intermediate
zero-span-trial/ has a much smaller optimization (only144 native skips), not release.
First16-bit deadline trial exceeded flash by26 bytes; final8-bit deadline fits exactly.

---

# Envelope arithmetic optimization adopted — 7 November 2026

Read [docs/envelope-optimization.md](docs/envelope-optimization.md). Authoritative
source is `/home/datastream/dev/uzebox-master/demos/Barbarian`. This supersedes
ROM hashes/budgets below; idle buffering architecture is unchanged.

`platform/resident_envelope.c` retains each voice clock locally through its
advance loop; update_rate only reads level/stage/ADSR. Exact bounded amplitude
arithmetic replaces division by 255. No envelope steps or native write timings
change. No added SRAM/SPI storage, no game/art/cue/network changes.

Matched 24-evaluation heavy runs, looping both effects and changing HUD:
camera mean22.96->20.76 ms, poses28.82->27.98; highest sampled34.98->34.01.
Mixed result: movement mean17.93->18.47 and peak21.29->29.17; blood mean17.81->19.23
and peak19.30->29.75. Wound mean16.51->16.69, peak32.08->31.15; decap mean14.39->14.24,
peak18.98->19.09. Do not imply universal speedup, exhaustive worst-case bounds or
whole-match FPS from render timings. Preliminary12-frame profiles have different
phase/sequence; final full results and qualifications are in the document.

All3 full-song PCM exact against independent old oracle, staged/starved + resets.
New frozen-envelope check:200000 random states,5000000 timed writes,4096 amplitude
combinations, exact clocks/rates/stages/levels/parameters/cadence. Both-edition
native128 frames exact,1200 combat fields,zero SD calls/audio underruns, resident
score unchanged. Render998 original/999 public in20s; light combat still~50Hz.
Native observed stack116/115; heavy six-mode97bytes, bottom64 untouched; zero
underruns, exact HUD and all144 fighter submissions unchanged. Six final viewport
comparisons, retained/invalidation/online paths, immutable game state pass.
SPI155 (18/17clocks), mixer864 (240body/258wrapper, exact192FIFO wrap,90auxstates,
noISR SPI), active/fallback LUT checks pass. Physical hardware testing remains.

Original flash61250/61440 (190free); public58656 (2784free), each148bytes smaller.
Static SRAM3662 and SPI130992 reserved/80free unchanged. Both single325671-byte
padded packrom dependency UZEs, byte-identical appended asset payload; default
original. Deploy only chosen BARBARIN.UZE. No upload/publication. Hashes:
- Original 2cd50418152ac781166d48f21129b918305ad2e00bca5adf97dee57bde040bde
- Public b07111e400ac2a77915e5dd694fabff90bb1275d35653734483911c48318abfd

Rollback:build/opt-20261107/before/; final-profile,native,retained,PCM/model logs,
results.json and source-manifest.json record this change. Synced network emulator
needed chmod+x before profiling; first SPI command had a stale script name and
was rerun with tests/check_spi_transfers.py. Neither was a firmware failure.

---

# Idle music preparation adopted — 7 November 2026

Read [docs/music-ahead.md](docs/music-ahead.md). Source remains
`/home/datastream/dev/uzebox-master/demos/Barbarian`. This section supersedes
older ROM hashes, budgets and statements that no ahead queue is implemented.

Main's VSYNC wait now prepares one <=32-sample piece per SidPrepare call, after
checking that no field is pending. Completed PCM goes into a 128-byte SPI queue
at 65408..65535 (old gap); rollback, graphics, score and effect regions remain
intact. Normal refill copies queued bytes straight into the existing SRAM FIFO,
then falls back to the exact shared generator when staging empties. Only idle
preparation may use the graphics line buffer. Do NOT call SidPrepare from a
renderer/helper/ISR; that would clobber live graphics scratch. Full songs match
old PCM byte-for-byte in idle and starved modes, including queued-song resets.

Keep SRAM FIFO192 (191 usable) + SPI128 (127 usable), total~42 ms prepared audio.
The ISR itself still has ~25 ms; foreground copies remain necessary. A 224-byte
SRAM trial left just 67 observed stack bytes and was rejected. Do not deploy
224-trial/native/after-profile artifacts; final-* reports describe the release.
No exclusive sixth-field scheduler or big batch adopted. Existing 100 ms batch
counterexamples and heavy-render catch-up limitations remain applicable.

Final native: both editions1,200 fields, zero SD calls/audio underruns, 128
parameter frames exact, resident score unchanged, stage full at end. Explicit
idle generates98.46% original /98.62% public synthesis chunks in that light
combat run; normal refill handles the rest. Observed stack154/136 bytes; heavy
six-workload changing-HUD + both-effects stress98 bytes, zero underruns. These
are observations, not exhaustive bounds. All372 poses pass with nonzero audio
in the former prefetch pad. Boot assets, mixer864 paths (tail/wrap exact,
240/258-cycle contract), SPI155 paths (18/17 clocks), HUD checks and both-edition
retained-slot/immutable-state/six exact final viewport comparisons pass.

Matched saturated render cases are mixed: moving max31.48->21.29 ms, blood
28.80->19.30, decap30.48->18.98; camera33.35->34.67, poses34.00->34.98, wound
31.97->32.08. Heaviest calls begin with stage empty because there is no idle time.
Do not claim universal speedup or attribute all phase-dependent differences to
staging. Full means/peaks and scope are in the document.

Original flash61,398 /61,440 (42 free), public58,804 (2,636 free).
StaticSRAM3,662 (434 for stack), SPI130,992 reserved (80 free). Hashes:
- Original 36df3d30f47a39aac30b6fa73e43efabaf2803b4ec4e162c5744c4ccfecac563
- Public 02c1f4f9913c20e7c8ef121bec6ec49fc16bbe8408d2b69368278635efb10d11

Both single325,671-byte padded BARBARIN.UZE files, unchanged concatenated
packrom dependency payload. Deploy only the chosen UZE. Default original;
all three songs/cues and both gore editions preserved, no art/game-rule changes.
Nothing uploaded/published; physical hardware testing remains. Rollback/evidence:
build/music-ahead-20261107/before/ and final-* reports. The initial retained-slot
run was superseded by final-retained-slots after adapting its baseline entry.

---

# Explicit retained no-tick slot — 7 November 2026

Read [docs/retained-audio-slot.md](docs/retained-audio-slot.md). This supersedes
production hashes/budgets below. Source is still
`/home/datastream/dev/uzebox-master/demos/Barbarian`.

Main now calls BarbarianDisplayFrame. Offline, unchanged canonical frame plus
valid display/initialized HUD bypasses blood, sprite preparation and composition.
It retains the completed front picture, services pending health and audio.
Changed ticks, scene invalidation, HUD/pause repair and online play force full
rendering. Game clock/input semantics and all art are unchanged. Smoothing uses
50 Hz game ticks, not 60 Hz interpolation. No new music scheduler/buffer adopted.

Native repeated-time wound workload improves from 6.343 ms mean / 15.552 ms max
to 0.016 / 0.017 ms. Both editions: exact six final viewport comparisons,
immutable canonical game state, HUD convergence and forced invalidation/online
exceptions pass; retained steady HUD has no graphics reads/writes. 20-second
combat per edition passes with zero SD/audio underruns, 128 synth parameters
exact, score unchanged; original1194 display/997 render, public1196/998.
Stack observed140/124 bytes; both-effects pose/blood/decap stress119 bytes and
zero underruns. Linked HUD/fatal/movement/SPI/mixer and 50 Hz clock checks pass.

Important feasibility result: ISOLATED timing probe (not production) finds a
100 ms / 40-tick music batch needs up to 30.90 ms with PCM, or 27.30 ms for
sequencer/envelopes alone, with raster and SPI guards active. It cannot fit a
16.67 ms sixth field unchanged. Output staging and SFX refill are not included,
so a bigger queue alone cannot fix this. These are sampled counterexamples,
not exhaustive worst-case bounds. Existing 192-byte FIFO covers only ~25 ms.
Heavy rendering can also fold the skipped clock phase into catch-up, leaving
no dedicated no-tick iteration. See the document for all timing/queue limits.

Original flash61,142 (298 free), public58,548 (2,892 free); staticSRAM3,660,
SPIfree208 unchanged. ROM hashes:
- Original 67ba7ca7af35ad13b87151670b836a01c4e4625db09d46be22f3c041b13b2103
- Public f656fae4b350bcb684cb1deae893ad5da8d48c11b92d681c257f5c9df2522767

Both single 325,671-byte padded UZEs with identical appended packrom dependency
payload; deploy only the selected UZE. Default remains original. Nothing
published; hardware testing outstanding. Rollback/evidence under
build/retained-slot-20261107/. Do NOT deploy its music-probe ROM. Offline reuse
of rollback space for staging is only a proposal, not implemented or approved
as a networking removal. Keep both editions and all three tunes/cues.

---

# HUD work deferred and reduced — 7 November 2026

This supersedes earlier production hashes/budgets below. Read
[docs/hud-budget.md](docs/hud-budget.md). Authoritative source remains
`/home/datastream/dev/uzebox-master/demos/Barbarian`.

HUD follows composition/presentation. A pending VSYNC field defers an eligible
changed gauge without updating its shown value or doing SPI/audio work. The
same gauge retries with current health; after two skips it must commit, even
under continuous load. A stable pair catches up within eight render calls.
Initialization and zero-gauge changes bypass deferral; immediate fatal callback
priority is preserved. Paint only the changed gauge segment: a one-point change
writes 12 rather than 144 bytes, still identically to both three-row buffers.

Original flash 61,062 / 61,440 (378 free), public 58,442 (2,998 free).
Static SRAM 3,660 (436 for stack); SPI unchanged, 208 total free. Hashes:
- Original d9aa18e6ef84f58118f0327540bbdd90bf9ec1e76d94ba37c41a6082bfff451e
- Public c652c909bec1b8516150240f472929b7474463c699b275722a72654c2e5c9f2b

Both remain single 325,671-byte padded BARBARIN.UZE files with concatenated
packrom dependency data. Appended payload unchanged. Default original; nothing
published. Rollback: build/hud-budget-20261107/before/. No art/game rules changed.

Final linked HUD: 114,920 ordinary + 76 overloaded/urgent/retry cases, exact
pixels/bounded catch-up. Fatal: 4,096 hits + 24 heavy urgent updates. Movement:
21,046 immutable-state renders. Native music: both editions 1,200 combat fields,
zero SD calls/audio underruns, first 128 parameter frames exact, unchanged score.
Observed stack clearance original125/public128; changing-HUD pose/blood/decap
stress with both effects looping has zero underruns and 123-byte clearance.
SPI/mixer cadence remains valid.

Matched changing-health stress: 24 measured renders per each of six workloads;
all 156 renders including warm-up have exact shared-buffer HUDs and zero audio
underruns; all 144 measured fighter submissions unchanged. Highest sampled
render 34.65 -> 33.79 ms; camera mean 22.77 -> 20.42 ms. Not all workloads improve:
pose/blood/decapitation means and blood/decapitation peaks regress (see full table).
These are samples, not an exhaustive worst-case guarantee. Physical hardware
validation remains outstanding. Do not hide per-workload regressions.

---

# Native resident music adopted — 6 November 2026

This section supersedes the prototype/streaming status below. Read
[docs/resident-music-native.md](docs/resident-music-native.md) for implementation,
verification, performance and reproduction. The authoritative source is
`/home/datastream/dev/uzebox-master/demos/Barbarian`, not the old environment
checkout without `/dev/`.

Both production editions now play all three songs from 5,074 resident SPI bytes.
No combat music SD reads; LoadBG still reads at scene changes. Laugh immediately
on defeat and neck-swing are retained. All 107 editable PNGs and source gameplay
are preserved. Lossless pose compression and mechanically verified straight-line
logic outlining provide the storage/flash fit. World-wide framebuffers and clean
background stay raw. Original retains blood/decapitation; public uses KO.

| Edition | Flash / 61,440 | Free | SHA-256 |
| --- | ---: | ---: | --- |
| Original | 60,976 | 464 | 5f981847d905080d6711d40f1db1d7c02325de539e00be0fc36a5b0e2bea9fa3 |
| Public | 58,344 | 3,096 | 78bf38796925c708b2cfe43016b7782eff922fc47bc7b5d133fe54684d9a7433 |

Static SRAM 3,659 / 4,096; SPI 130,864 / 131,072 (208 total free).
Each edition is ONE 325,671-byte padded BARBARIN.UZE with packrom dependency
payload appended. Deploy only the chosen UZE. Default remains original.
Old streaming archive/337-byte sector padding are intentionally gone.
Nothing published/uploaded. Rollback checkpoint:
`build/timed-score-20261106/production-before/` (source, all data, ROMs, hashes).

Final emulator checks: both editions 1,200 video fields, zero pf_read/pf_lseek,
zero music/SFX underruns, first 128 native synth parameter frames exact;
20 native sound fixtures pass. All 156 final viewport frames exact. Heavy
render + both looping effects has zero underruns and observed 107-byte stack
clearance. Linked SPI/mixer/synth and boot resident-asset checks pass. Full-song
FIFO PCM is byte-exact for all three songs against the former stream catalog.
Complete pattern/return-state closure plus 193 pitch entries replaces unsafe
single-loop sampled coverage; 32 simulated days per song pass strict host reads.
The earlier sampled map missed bytes $9e2d..$9e2e only reached hours later.

This removes SD spikes, not all CPU/render costs: native synthesis/pose decoding
slow some lighter workloads. See the matched performance table in the current
document. Five simulation steps per six video fields are preserved. Hardware
validation on the display unit remains outstanding; emulator measurements are
not a claim of an exhaustive worst-case or a real-hardware test.

---

# Native sequencer implemented in isolation — 6 November 2026

Read docs/native-score-player.md and build/native-score-20261106/results.json.
Production original/public ROM hashes below remain unchanged; music STILL streams
in the game. New direct native-C driver matches all three complete reference
captures byte for byte (including cycle offsets), but is much too large.
Structured resident sequencer now matches every SID register/value/order and
loop across all 451572 captured calls using ONLY the 4972-byte packed archive.
It has 158 bytes static state, 2182 bytes unlinked AVR text with production
flags; score IO adds 426 text including 216 mapping bytes. Actual target mapping
and batched SPI API pass host full-song comparisons and 9890 mapping checks.
Observed worst per-call SPI traffic: 73 transactions / 448 bus bytes. These are
host counts, NOT measured AVR latency or final fit. Compact core's precise SID
write offsets, ADSR/PCM producer integration, final flash/stack fit and native
no-SD/worst-case checks remain unfinished. No production source/ROM promotion.
Keep the current renderer and one padded .uze packaging. See the document for
reproduction, state/stack qualifications and the explicit next implementation.

# Compact score path and adopted timeline sharing — 6 November 2026

Read docs/resident-score-implementation.md first. Production now shares identical
animation programs within each actor bank: 337 SPI bytes recovered, no runtime
decoder. Native both-edition cues/combat and linked graphics/SPI/mixer/scanout
checks pass; all 107 PNGs and laugh/neckswing preserved. Original current SHA
176444690b61a3977176eb54492837139adff89557e9b9f883aaf40c1d0503d7
(61,310 flash; 130 free), public SHA
cb6ee2156727cf94424ae026674047204de3776d05726cdccb9fe0b1eae500e0
(58,678 flash; 2,762 free). Static SRAM 3,603; SPI 130,649, 423 free.
Both 1,582,905 bytes, single padded BARBARIN.UZE with embedded dependency data.
Nothing published. Music STILL streams; no native player implemented.
The build MUST keep 337 embedded zero padding bytes before the SID archive,
preserving its old absolute file offset 324769. The unpadded trial caused a
camera maximum of ~76 ms versus ~66 ms. Padding restores a matched camera-only
maximum (~65.715 before / ~65.707 after), keeps the SPI saving and preserves
old .uze length. tools/build_sfa.py computes and asserts the packed offset.
Do not remove this padding while combat SD streaming still exists.

The isolated combined sprite + timeline candidate is now
build/resident-score-20261106/work/Barbarian/ (original SHA 82e85cd8...,
61,398 flash, 42 free). Both original world framebuffers/background stay raw.
All 76 poses / 372 cache cases, 2,642,784 full logic passes, native cues/combat,
resident boot and 156 exact native frame comparisons pass. It provides 5,144
CONTIGUOUS score bytes once the old music ring is replaced (5,282 total free,
including gaps elsewhere). score-audit/BARB-SCORE.DAT packs 4,972 immutable bytes
in 54 ranges with exact full-trace coverage for all three songs, leaving 172
contiguous bytes. Native relocation/player metadata/code/state/timing remain
UNPROVEN. The 6,144-byte window is unnecessary if data is properly relocated.

Narrow framebuffers are implemented/tested but REJECTED: production world-wide
buffers avoid background redraw on camera moves; narrowing requires it. Corrected
viewport code matches 156 native frames, but camera mean rises ~16 to ~49 ms
with music explicitly disabled, ~26 to ~55 ms with streaming. See
build/viewport-20261106/results.json. Earlier pre-invalidation timings had wrong
pixels and must not be used. Background RLE/two-run experiments remain unadopted.
Next: implement the resident score/instrument player on the combined candidate,
keeping the production renderer. CIA capture cadence is ~400 Hz (2464 C64 clocks),
NOT 50 Hz. Full driver executed bytes extend through 0xb54f, including 224 bytes
above 0x9d80; do not assume the convenient window is pure data. No combat SD reads
have been removed yet; LoadBG scene reads remain a separate requirement.

# Resident music candidates — 6 November 2026

Continued implementation in an ISOLATED workspace; production ROM/source is
unchanged. Read docs/resident-music-candidate.md and
build/resident-music-20261106/progress.json before continuing. A verified
pose-only candidate recovers 3,835 SPI bytes; both editions fit (original
61,398 flash, 42 free), with all 76 poses, native cues/combat, SPI/mixer/scanout
checks passing. It is archived under pose-v2/. Its frame timings have some
regressions, so it was NOT promoted. Independent background row RLE recovers
2,638 but is REJECTED for latency. Current isolated workspace tries two-run
background spans (1,675 saved); all 4,480 linked row cases pass, but it too is REJECTED for latency
(moving/pose composed means ~28/32 ms versus ~18/21 production). Original
flash/player fit remains unresolved. Current default/ is a public
background experiment; default/editions remains pose-only: do not mix artifacts.
No resident music player exists yet and combat SD reads remain. Production
original is still d57e4d33ed770399e2644a625eb2bd6d9885a405d4a2203a0ba7926f1e6836df.
A possible next alternative is viewport-width raw scanout buffers (potential
6,912-byte saving) to avoid costly background decoding; it is NOT implemented.
All 107 PNGs and restored laugh/neckswing remain intact. All deployment remains
a single padded BARBARIN.UZE with packrom dependency data.

# Combat SD elimination plan — 6 November 2026

The user asks how to eliminate midgame SD reads. No runtime changes in this
investigation. Read [docs/resident-music-plan.md](docs/resident-music-plan.md)
and build/no-sd-feasibility-20261106/. Lossless per-pose LZSS round-trips all 76
poses and estimates 3,059 SPI bytes saved after metadata; per-row RLE of the
clean background, keeping mutable floor rows raw, round-trips all backgrounds
and saves at least 2,638 bytes. Together with the replaceable 1,024-byte music
ring and existing 86-byte gaps, this estimates 6,807 bytes for a 6,144-byte
original-score table window while retaining both restored sounds. This is a
feasible storage direction, NOT a completed decoder/player or proven final
flash/layout/timing fit. Original still has 132 flash bytes free. Keep raw
scanout framebuffers and check worst-case CPU cost. Music is the continuous
combat SD consumer; LoadBG still reads on scene transitions. A strict boot-only
SD requirement would also need all-scene asset caching and is not solved here.
The restored-cue ROMs below remain current; no new ROM was built in this audit.

# Latest continuation — restored audio cues, 6 November 2026

The user clarified that laughter belongs immediately at defeat, NOT on goblin
arrival. Both editions now use neck-swing sample 18 at the existing attack cue
and laugh sample 16 once on a recent new defeat, with rollback cancellation.
There is no goblin-arrival trigger. Important source qualification: the checked-in
reference is a 2012 Amiga remake, not original commercial Amiga source. Its
attack/death sound names are distinct (translation bug fixed), but it contains
only goblin laugh flags and no laugh playback handler. Immediate defeat timing
is the user's requested policy, not claimed verified original-game behavior.

See [docs/restored-audio-cues.md](docs/restored-audio-cues.md), tests and archived
evidence in `build/restore-cues-20261106/`. The music audit's proposed removal of
laugh/neckswing is WITHDRAWN: both samples are now used and stay resident. The
music-delay problem remains unfinished; find space elsewhere for resident music.
A behavior-preserving goblin-flow compaction made room for cues, with host and
linked AVR state comparisons. Canonical state, snapshots and allocations match.

Current original SHA-256: `d57e4d33ed770399e2644a625eb2bd6d9885a405d4a2203a0ba7926f1e6836df`
(61,308 flash bytes, 132 free). Public SHA-256:
`8e02c439511bd63912e274178f037fecfe265fb758420c7ce73f9358c1e1105f`
(58,678 flash bytes, 2,762 free). Both remain single padded 1,582,905-byte
`BARBARIN.UZE` files with all data embedded. `make -C default editions` builds
`default/editions/{original,public}/BARBARIN.UZE` and leaves default/ as original.
All 107 edited PNGs, the SID data and sound assets are unchanged. Only two sample
IDs changed in the embedded timeline pool. Nothing was published. Historical
checkpoints below refer to their own ROMs; do not apply their obsolete budgets.

# Music latency investigation — 6 November 2026

The user wants to address music delay and asked about compression/resident SPI
patterns. No runtime change yet. See [docs/music-residency.md](docs/music-residency.md)
and `build/music-residency-20261106/`. All three music entries are used. Generic
stream compression still needs ~67–69 KB per track (LZMA), whereas complete
6502 score-memory traces find 4,972 shared immutable bytes across all three songs;
a convenient original table window is 6,144 bytes. All trace captures exactly
match the existing complete captures. Active gameplay/animation calls do not
use `laugh`/`neckswing` (sample IDs 16/18), potentially reclaiming 12,795 SPI
bytes without removing a called sound; these samples have NOT been removed.
The promising next step is a resident score/instrument sequencer using that
space, retaining all three music cues and existing PCM synthesis/mixer where
practical. AVR player flash fit and output fidelity remain unproven. Original
still has only 18 flash bytes free. Do not claim a runtime latency improvement
or completed resident player from this audit. Edition ROMs below remain current.

# Latest continuation — two editions, 6 November 2026

The user's public-display edition removes blood and decapitation. Original
blood/decapitation remains the default. `make -C default editions` builds both
under `default/editions/{original,public}/BARBARIN.UZE`, leaving `default/` as
original. Deploy only the chosen `BARBARIN.UZE`, retaining that filename; both
use packrom padding and `dependency=` with all data embedded. No blood code.
See [docs/public-display.md](docs/public-display.md) for exact behavior, build
commands, budgets, evidence and limitations.

Original SHA-256: `7728007321b94c28ad74f1c35a5426aa75d354b8d1de0a77ba768d30683d3527`
(61,422 flash bytes, 18 free). Public SHA-256:
`448f62d51b8ceef54574a2766270fbedffe775293272e0f1f6ddabb498ed6d51`
(58,786 flash bytes, 2,654 free). Both: 1,582,905-byte ROM, 3,603 static SRAM,
130,986 reserved SPI RAM. Fatal public strikes still zero health and award 250
points, but enter normal knockout/cleanup states. Bell scheduling and rollback
cancellation are retained. Edition choice is part of online compatibility.
The edited PNGs and embedded asset payload remain unchanged. Timing checks and
native combat/render fixtures pass for both; see `build/public-display-20261106/`.
Nothing was published. Worst-case latency optimization remains unfinished.
All older continuation hashes below are historical checkpoints.

# Latest continuation — cached rows, 2 November 2026

Current verified local `default/BARBARIN.UZE`: SHA-256
`c55681b398ceae844e747ec890d79c2757885c6c9ae78f78ad7a3ef50cc379a0`, 61,418 application flash bytes
(22 free). See [docs/optimization-20261102-rows.md](docs/optimization-20261102-rows.md)
for the row-layout optimization, preserved baseline and passing evidence. The
18-clock SPI write spacing / 17-clock read sampling policy, assets, gameplay,
SRAM layout and mixer alignment are unchanged. Nothing was published. Earlier
continuation and transfer records below are historical checkpoints.

# Latest continuation — pair loop, 2 November 2026

The current verified local `default/BARBARIN.UZE` has SHA-256
`af3f0e69374628deda89ffb95005195fba72b04088fa4b7337f22cdc91c695a3` and uses 61,418 application
flash bytes (22 free). See [docs/optimization-20261102-pairs.md](docs/optimization-20261102-pairs.md)
for the exact change, preserved baseline and passing evidence. Artwork, gameplay,
SRAM layout and appended SD assets are unchanged. Nothing was published.
Earlier continuation and transfer records below are historical checkpoints.

# Continuation — 2 November 2026

The verified Linux optimization pass now produces `default/BARBARIN.UZE` with
SHA-256 `51f3fd38daa5252ab2875252e26e2845245060464828eecae3c2d74f3b6fe3c3` and 61,426 application flash bytes
(14 free). Artwork and appended SD assets match the original baseline. See
[docs/optimization-20261102.md](docs/optimization-20261102.md) for the exact
change, Linux launcher updates, native evidence and remaining work. Nothing was
published. The original 1 November handoff and its hash snapshot below remain
historical records of the transferred baseline.

# Barbarian handoff — 1 November 2026

This is the continuation point for the agent on the user's faster Linux machine.
The Windows working directory was `C:/uzebox-master/demos/Barbarian`.
There is no Git repository in this game directory. Transfer the current working
tree, rather than using an older published source archive as the latest source.

## Exact current state

Current ROM: `default/BARBARIN.UZE`, including all appended SD assets.

```text
SHA-256: fa71bf1cf04032f015b8bf729df8c4b270a1e5f5219092e6cfe4a9963c284bc0
Size:    1,582,905 bytes
Flash:   61,432 / 61,440 bytes (8 free)
SRAM:    3,603 / 4,096 static bytes (493 total stack headroom)
SPI RAM: 130,986 / 131,072 reserved bytes (86 free)
```

It was copied to `D:/BARBARIN.UZE` and hash-verified on 31 October.
No emulator/test processes were intentionally left running.
`HANDOFF_STATE.json` records the current source/assets, toolchain and evidence.
Run `python3 tools/verify_handoff.py` after transfer, before making changes.
That verifies the transferred baseline; after intentional edits it will report
differences and should not be treated as a permanent no-change test.

Last publication performed in this conversation: **development build 21**, on
30 October. Its ROM SHA-256 is
`e234e6b298a0453bc88c973f854e9c75b38b0641ca23d1faacbe8398f999485f`.
The **current local ROM is newer and has not been published**. Build 21 does
not contain the bell-pause fix or the subsequent cleanup/assembly saving.
The recorded publication is in `build/publication-20261030-build21/`.
Check the live catalog before selecting a new build number; older publication
scripts hardcode release numbers, expected predecessors and Windows paths.

The backend is SFA2-style packed 4bpp SPI scanout: a 160x128 viewport into
214-pixel stages, two full-world framebuffers and a clean background in SPI RAM.
Fighter poses are resident in SPI RAM split across its banks. Sound uses two
resident ADPCM2 effect lanes plus simplified SID synthesis into PCM4; gains are
32/88/88 with saturation. A 1 KiB SPI ring streams the SID control data from SD.
Normal/attract music uses entry 2, boss entry 3, completion entry 1. The original
Amiga game had no music; the SID arrangement is an addition with approximate
voices/envelopes and no SID filters. UzeNet uses SFA2-style prediction/repair,
not the desktop GGPO library. See README and the detailed audio/network docs.

## Preserve these decisions and inputs

- The user manually edited fighters, Marianna, endings and other graphics.
  **Do not overwrite those PNGs or re-rip/reimport original artwork.** All
  107 editable resource/data PNGs remained unchanged in the latest work.
  `make` packs the current files. `make media`, explicit import/generate flags
  and some original-resource scripts can overwrite them.
- `reference/amiga-remake/barbarian.c` is the preserved supplied behavior
  reference. Root `Barbarian.c` plus the `barbarian_*.inc` files are the refined
  port/source-derived rules. Preserve ordering, original timing and hitboxes.
  `tools/prepare_sfa.py` extracts the portions used by the current platform.
- B and Y are ordinary action buttons. Start opens Back/Quit. Start+Select on
  controller 1 joins/leaves UzeNet. Both controllers read eight physical bits.
  Boss/instant-decapitation test shortcuts are **removed**.
- Attract mode starts after **1,500 idle simulation ticks**, about 30 seconds.
  Either controller's input resets/exits it and is consumed on return.
  The retained title wait was originally 200 ticks; the user requested 30 seconds.
- Decapitation immediately zeros the victim's health, forces that victim's
  next HUD slot, and gives the attacker's blade a fully bloody edge. The leaf
  is `platform/blade_hit.s`; keep its build-checked packed-state offsets.
- Pause freezes gameplay and the pending death-bell schedule. The current bell
  may finish its tail; music keeps playing. Resume continues the remaining
  delay/ring count. Quit cancels the cue. There are eight scheduled chimes.

## What was just completed

1. Reproduced the published ROM's pause bug: in a 120-field pause, seven fields
   until the next bell/five remaining rings became 59 fields/three rings.
   A main-loop pause gate fixed it, initially filling all 61,440 flash bytes.
2. Moved that gate into assembly `AudioAdvance` in `platform/audio.c`, after
   its zero-countdown early exit. Shortened the valid 1..8-ring interval
   selection; `LDI` preserves the comparison flags used for 77/83/86 fields.
   The non-AVR C reference checks the same `barbPauseState[0]`.
3. Shortened two helpers in `platform/compositor.s`: `BarbRowRange` returns its
   register pair with `MOVW`; the signed upper clamp compares directly to 214.
   Together these fit the pre-mixer area and recover **eight total flash bytes**.
   Mixer LUT addresses stay fixed. This is a small helper saving, not a claim
   of materially improved frame rate.
4. Removed 295 generated/cache targets and byte-identical verification download
   copies. Preserved artwork, original references, release archives and useful
   test results. Most historical captures were already filesystem-compressed.
5. Added `make clean` / `tools/clean_generated.py`. It preserves the current
   ROM/ELF/symbols/assets/evidence. Normal builds now discard stale object-file
   indices after source-list or networking/music option changes.
6. Shortened the root README; the previous notes are retained in
   `docs/development-history.md`. Older budgets and test-shortcut statements in
   that history apply to their named checkpoints, not the current ROM.

Latest exact-ROM evidence: `build/cleanup-20261031/continued-validation.json`
and its `evidence/` directory. `make clean` followed by a full rebuild produced
the **identical current ROM**. Previous complete pause-fix evidence remains in
`build/pause-bell-summary.json` / `build/pause-bell-evidence/`.

## Linux build setup and files to bring

Keep the `uzebox-master/demos/Barbarian` directory layout. The game also needs:

- `uzebox-master/bin/packrom`, or its sources in `uzebox-master/tools/packrom/`.
  The existing binary is Linux x86-64 ELF. On another host architecture rebuild
  it: `make -C /path/to/uzebox-master/tools/packrom release
  DEST_DIR=/path/to/uzebox-master/bin` (one shell command).
- The sibling `uzenet-master/custom-firmware/client` and `include` trees.
  Use the same source revision initially; their hashes are in the state file.
- AVR GCC/binutils/libc, GNU make, host C/C++ compiler, Python and Pillow.
  The verified build used **avr-gcc 5.4.0**, AVR binutils **2.26.20160125**,
  Python **3.10.12**, Pillow **12.1.1**, GNU make **4.3**. The host C compiler
  was Ubuntu GCC 11.4. A different AVR toolchain can change size/call relaxation;
  with eight bytes free, establish a baseline before upgrading it.

```sh
export UZENET_DIR=/path/to/uzenet-master/custom-firmware
cd /path/to/uzebox-master/demos/Barbarian
python3 tools/verify_handoff.py
make -C default
sha256sum default/BARBARIN.UZE
```

`UZENET_DIR` currently defaults to the old `/mnt/c/uzenet-master/custom-firmware`
path, so set it explicitly. `BARB_NET=0` and `BARB_SID=0` select optional builds;
the tested/release configuration has both enabled.

Preserve byte contents, filename case and executable permissions during transfer.
`prepare_sfa.py` hashes raw source/data bytes into the four-byte network
compatibility token: even line-ending-only edits can change the ROM hash/token.
The Windows/WSL filesystem was case-insensitive; a native case-sensitive checkout
has not yet been audited. `Barbarian.c` / `Barbarian.h` have uppercase B.

Normal builds use the eight cached palette-reference GIFs under
`reference/amiga-assets/spritesB/spritesB0..7/debout.gif`. Bring them. If absent,
`tools/build_enemy_colors.py` falls back to a Windows Desktop path and fails
on Linux. The old Desktop Amiga project is not needed for normal builds when
the preserved references and current assets are present.

Bring `build/` too if convenient. The most useful minimum subset is:

- `build/cleanup-20261031/` (latest exact evidence and assembly-before baseline);
- `build/pause-bell-before/`, `pause-bell-evidence/`, `pause-bell-summary.json`;
- `build/attract-30-summary.json`;
- `build/hsync-before/` (the scanout auditor's current historical baseline);
- `build/audio-check/` (24 independent decoded `.raw` effect references);
- `build/network-emulator/` and `build/network-emulator-src/`;
- `build/publication-20261030-build21/` and any earlier baselines needed by a
  particular historical comparison script.

Many one-off `build/*.py` helpers have fixed Windows paths and dated assertions.
Read them before using them. Frozen JSON paths may contain backslashes; normalize
those when consuming old reports on Linux. Do not delete baselines a checker uses.

## Emulator and test migration

Current model/source checks work from the game directory:

```sh
python3 tests/check_release_audio_controls.py
python3 tests/check_spi_transfers.py
python3 tools/audit_spi_scanout.py
python3 tests/check_prepare_history.py \
  --baseline-dir build/cleanup-20261031/assembly-before/default \
  --baseline-cursors pointer --baseline-packed-phase
python3 tests/check_sfa_audio.py
```

The latest checks passed 5,376 active + 43,008 paused bell cases, 38,912
sequential row-preparation comparisons, all 24 effects / 202,436 decoded samples,
155 foreground SPI cases, and 36 raster cases. Native pause exercised both
owners, release gates, goblin resume, bell-tail completion, music and Quit.
Two consoles passed three settled checks over 192 simulation steps, synchronized
Back/Quit and clean sync captures, with zero music underruns.

The Windows native launchers (`tests/check_pause_native.py`,
`check_attract_native.py`, `check_startup.py`, `check_scene_resume.py`,
`check_resident_assets.py`, `tools/capture_sync.py`, `tools/profile_render.py`)
still use `subprocess.STARTUPINFO` and `../SFA2/default/cuzebox.exe`.
An early Linux task is to add an emulator argument/platform-conditional startup
handling. They have **not** already been ported by this handoff.
Some optional preview/C64-reference scripts also use Windows font or VICE paths;
those are separate from the normal asset-packing build.

`build/network-emulator/cuzebox` is an API-enabled Linux x86-64 build. Its patched
source is in `build/network-emulator-src/`; see its `documentation/building.md`
and `_obj_/build-config.txt`. API, debugger, SPI RAM, UART/ESP and UzeNet support
are required. It links SDL2, ALSA, OpenSSL 3 and libcurl; install the appropriate
host libraries or rebuild. Generic older CUzeBox versions can miss the SPI bug.
`../SFA2/tools/emulator_api.py` supplies the API client used by native tests.

For the local two-console test also bring
`../FrogFeast/build/test-support/tools/{uzenet_local.py,test_uzenet_room.py}`
and the `uzenet-master` server sources (`uzenet-api/schema.sql`, `uzenet-room`,
`uzenet-identity`, `uzenet-audit`). The helper builds private loopback services;
it does not need production accounts or live-site credentials. Host requirements
include cc, OpenSSL headers/libs, sqlite3 library, and `openssl`/`stdbuf` tools.

```sh
python3 tests/check_network_room.py \
  --emulator build/network-emulator/cuzebox \
  --firmware /path/to/uzenet-master \
  --support ../FrogFeast/build/test-support/tools \
  --api-tools ../SFA2/tools \
  --checks 3 --pause --stack-watermark --sync
```

**RAM-size test caveat discovered while writing this handoff:** native pause and
similar standalone fixtures explicitly use `SpiRamPagesMode=3` (128 KiB).
The external `uzenet_local.py` helper currently writes `SpiRamPagesMode=8`
(4 MiB), and `check_network_room.py` does not override it. The recorded latest
online pass establishes protocol/menu/sync behavior, but is not a 128 KiB online
capacity test. Set/append mode 3 in each generated config before launching for
future hardware-sized online tests. Keep this distinction in later claims.

## Hardware timing: preserve these fixes

At CPU/2 SPI, use at least **18 elapsed CPU cycles between SPDR writes** and
**17 before sampling the received byte**. These are access-to-access times,
not counts of idle NOPs. Audit command/address bytes, first/last iterations,
payloads, all short branches and final CS release in linked disassembly.
Linker relaxation can remove a cycle from CALL/JMP. Slower SPI dividers need
longer waits or polling. Keep completed reads in the proven ordering.

Hardware diagnosis showed polling/polling and stock/stock transfers passing,
and custom assembly combinations failing, both before and after SD init.
Replacing the 17-cycle custom write cadence with stock transfers and widening
scanout headers to 18 produced a working game on the user's board. The exact
electrical failure/minimum was not isolated with a logic analyzer. The 18/17
rules are the working compatibility policy, not a universal measured threshold.
Current models enforce 17-cycle read readiness and 18-cycle OUT spacing
**separately**. See `docs/hardware-white-screen.md`.

Initialize the RAM mode explicitly with WRMR `0x01`, value `0x40` (sequential).
Single-byte presence tests can pass in the wrong addressing mode. Keep SD
deselected while accessing RAM and preserve bus exclusion with scanout/audio.

Do not reintroduce foreground CLI/atomic sections as a timing fix. The user
specifically wanted HSYNC/VSYNC interrupts to remain enabled. `BarbSyncSafe`
checks both enabled Timer1 compare deadlines and reserves 192 clocks; SPI
ownership guards prevent raster collisions. Normal interrupt-entry protection,
startup and compiler stack-pointer sequences still exist.

The linked HSYNC wrapper is **258 clocks including RET**, not the mixer's
240-clock body. Full lines are 1820 clocks, half lines 910; expected low widths
are 136/68/774. Entry/exit waits and the COMPB-entry NOP fix boundary skew.
`LoadBG` blanks drawing, continues interrupts/audio, and restores drawing in
VSYNC. Do not remove that wait or the old return-to-title glitch returns.
See `docs/hsync-timing.md` and `docs/release-optimization-pass.md`.

## Next work and remaining limits

1. Verify the transferred baseline and edited-asset hashes. Adapt Linux paths
   and native test launchers; correct the online helper's emulated RAM size.
2. Establish the same build/test baseline with the known AVR compiler before
   changing compilers, dependencies or game code.
3. Continue targeted assembly/render optimization toward a consistent **20 ms
   fresh draw**. Simulation is nominally 50 Hz; every-frame 50 Hz rendering is
   **not achieved**. Separate cached swaps/retained images from composed frames.
   The faster host shortens experiments; emulated AVR cycle counts remain the
   performance measure. Last wider profiles and limits are in
   `docs/release-optimization-pass.md`; latest small helper changes were not
   given a new whole-render performance claim.
4. Preserve independent C/model comparisons, ABI/stack limits, mixer alignment,
   SPI timing and sync boundaries. Only eight flash bytes remain; pre-mixer
   layout changes can add 512 bytes of alignment padding. Some apparently
   unused C helpers/variables remain as references or assembler aliases.
5. Normal hardware playtesting of the current ROM, long matches/campaigns,
   complete source fidelity and real Internet loss/jitter remain incomplete.
   Intermittent pre-match connection-ticket timeouts were not proved resolved.
   Ordinary sword-hit persistent floor splats remain an unimplemented idea;
   a predicted permanent splat must account for rollback removal.
6. If the user requests publication, stage the current source/assets and a new
   release using actual current checks. Do not reuse old reports as if they
   tested a new ROM. Public download: https://uzenet.us/api/roms/29/download .

The user prefers autonomous progress with concise updates and dislikes repeated
permission questions. Preserve their graphics and original behavior. No task
was left running; no additional feature change was requested with this handoff.
