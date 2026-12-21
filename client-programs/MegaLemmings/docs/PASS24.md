# Pass 24 - 94-level conservative solo pack

Pass 24 changes the SD dependency, pack-generation tooling, and validation only.
The gameplay/link/video architecture remains Pass 23, including the 60-lemming
SPI-backed state pool and 14 assignable skills.

## Curation result

The same 874 tutorial/single-player source candidates are scanned with the v7
conservative policy. With the Pass 23 skill/hazard/group support in place, 94
solo levels now pass without population reduction, extra downscaling, timer
removal, torus adaptation, missing gadgets/assets, or unsupported triggered
traps.

The pack order is deliberately not a fresh 1:1 curation order:

- entries 1-25: the original Pass 23 solo levels, same order and stream bytes
- entries 26-94: 69 newly compatible levels, appended in stable sourceIndex order
- entry 95: hidden link-only Invertislands, still 30+30

This preserves the visible numbering of every previously shipped level and its
EEPROM completion sourceIndex.

## New solo entries, 26-94

26. Jumpers
27. Death Slide
28. Throw the Switch
29. Cellar Dwellers
30. Clam's Missing Cubes
31. Hanabi
32. Just as You'd Expect
33. Steady Supply
34. Suspicious Looks
35. Hot Fries
36. Man in the Middle
37. Minimalism *
38. One Direction
39. Pommes Schranke
40. Tight is Right
41. A Real-World Application
42. Bring It On
43. Diode (Part 1)
44. Diode (Part 2)
45. Diode (Part 3)
46. Donkey Maneuver
47. First in Line
48. Ledge
49. Long-range Artillery
50. Long-range Catapult
51. Not Quite a Diode
52. Stay Back!
53. Yet Another Diode
54. Circular Saw Conundrum
55. Buy One Get One Free (Part 1)
56. Don't Look Back
57. Snowjump
58. Tapestry
59. The Runaround
60. Well OK Then
61. Buy One Get One Free (Part 2)
62. Segmentation Fault
63. Panic Attack
64. Beneath the Lab
65. Blocked by a Snowball
66. Minimalism
67. Time to Change the Road
68. Another Lix in the Wall
69. Forest of Fears
70. Impetus
71. Logging Your Progress
72. Slaughterhouse
73. The Pit
74. The Razor's Edge
75. 100% Built by Lixes
76. All Aboard the Pain Train
77. Bumper Cave
78. Hanabi
79. Pommes Schranke
80. Wrong Way
81. Bridges
82. Deadly Cells
83. Diodes
84. Ifo Island
85. In the Cubicle
86. Rock on the Block
87. Sending a Postcard
88. Tailor Made for... Somebody
89. Path to the Underground
90. Keep Everybody Happy
91. Marshmallow Fort
92. One Last Obstacle
93. I'll go on ahead.  Wait here!
94. The Armory

Repeated titles are distinct source levels/sourceIndex values.

## RAM / runtime impact

No level catalog is copied into AVR SRAM. The selector reads one directory entry
and preview at a time from the SD dependency, and full level state is reconstructed
into SPI RAM only after selection. Therefore the 69 extra solo levels add no new
persistent AVR arrays. `music_data.h` changes only because the UZMU tail begins at
a later absolute byte offset.

Pass 23 hardware measurement supplied by the target build was 50060 bytes Program
and 3906 bytes Data. Pass 24 intentionally avoids adding runtime state; the target
build should be checked again, but Data is not expected to grow from level count.

## Dependency layout

- UZLP v7 entries: 95
- solo entries: 94
- hidden link entries: 1
- UZLP bytes before music: 897149
- UZMU songs: 19
- UZMU stream payload bytes: 40788
- final `MEGALEMM.DAT`: 938181 bytes

`tools/expand_level_pack.py` performs the stable merge and strips the previous
music tail. `tools/build_music_pack.py` then regenerates the UZMU directory at the
new offset.

## Validation

- fresh conservative scan: 94 accepted / 780 rejected / 874 total
- original Pass 23 solo entries 1-25: compressed streams byte-identical
- hidden Invertislands streams: byte-identical
- all 19 music metadata/stream payloads: byte-identical apart from absolute offsets
- all 95 v7 entries / 380 compressed level streams: full decode passes
- at least one packed solo level uses each of Walker/Jumper/Runner/Platformer/Batter/Cuber
- host gameplay/skill/link regression suite: passes with every packed entry loaded
- Pass 19 video timing invariants: pass
