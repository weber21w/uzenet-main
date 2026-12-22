# Iteration 176: title skill selector and high-score dismissal

Local build 47, not published. Public build 46 remains selected on uzenet.us.

The 7800 disassembly includes Beginner, Intermediate, Advanced and Expert.
Keep all four; replace the LEFT RIGHT LEVEL hint and separate label with a
centered selector such as < INTERMEDIATE >. Both arrows are white flash font
tiles. They use no RAM tiles or sprite commands. Keep LEFT/RIGHT cycling.

The HIGH SCORE page renders only its heading and stored seven-digit score.
All eight mapped buttons on either pad return to the title, including A and
START in network-capable builds. Idle attract/demo behavior is unchanged.
Remove its online leaderboard entry; retain background submission and the
existing online implementation for a future access point. Update its private
submission fixture to test the new dismissal rather than the removed entry.

Two new glyphs fill the background's flash page. Move the 63-byte scenery/title
metadata to ordinary flash when the alignment gap is too small, avoiding an
otherwise wasted 256-byte page. Keep the gap assertion and shared kernel intact.
Program is 57,212 bytes (14 more than build 46), leaving 4,228 application bytes.
Fixed SRAM remains 2,286 bytes: 49 RAM tiles and 242 stack bytes, reserve 240.

Verification: check_joust_menu.py covers all four centered labels, cycling,
removed prompts, and both pads in local/network-capable binaries. Actual ROM
checks verify title arrow tiles and all 16 pad/button dismissals. Both screens
were visually inspected. All 13 DAC/source-pixel scenes have zero mismatches,
bad sync frames or compositor overruns at 60 Hz video / 30 Hz composition.
A fresh public-browser emulator profile loads the unchanged appended samples
successfully using default settings. All 47 kernel files remain unchanged.

The older check_joust_network.py is stale before reaching menus: its transport
fixture passes a workspace to the now argumentless JoustNet_Start. This pass
uses the dedicated current menu fixtures; it does not claim that legacy suite
or hardware tests passed. Exact artifacts: default/native/iteration176-verification.json.
