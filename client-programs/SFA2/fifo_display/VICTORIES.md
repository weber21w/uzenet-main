The original C1:E809-E993 selector and its ROM tables determine the recovered
victory scripts. Valid choice indices were controlled in the capture fixture
to cover every script, while the original CPU, PPU and DSP executed them.
The resources retain the actual animation entries, loops, transparent frames,
pixels, anchors and voice timing. There are 42 retained cases, including
perfect-win and Akuma facing corrections; some cases share artwork or sound.

Presentation uses eight directory entries per fighter: intro plus up to seven
victory cases. The existing deterministic random byte selects ordinary wins.
Chun-Li's perfect pose, Dan's rare perfect pose and Sagat-match finish, and
Akuma's facing correction follow the original branches. No new live state is
allocated. Looped holds use silent copies after the initial vocal pass.

Solo campaign order reserves each original final-dialogue opponent for the
last match. The existing intervening roster progression is retained. Gen,
Rose, Sodom and Rolento remain excluded. Akuma's original final is Gen; his
implemented original Ryu rivalry is the explicit fallback for this roster.
