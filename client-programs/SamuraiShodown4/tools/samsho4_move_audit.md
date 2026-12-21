# Samurai Shodown IV move audit (December 2026)

Method: MAME ran the arcade program for each of the 13 fighters through 187
inputs: 17 ground motions with A, B, C, D, A+B, C+D and B+C; 7 air motions;
running; Rage; rapid presses; a charged D; pressing buttons while being hit;
and Issen. For every input it logged player one's action IDs, the damage the
opponent took and every helper actor alive (projectiles and effects, by their
8-byte tags; `SAMSHO4_ACTOR_TAGS=1` in capture_samsho4_combat.lua). A second
pass pressed 623, 236, 214 and 421 with A, B, C and A+B at full Rage gauge, and
a third repeated some of them out of Rage with the same input step, to show the
gauge was the cause. Each arcade special action was then matched with the
port's exported moves (their arcade action IDs), and the damage compared.

## Already matching (action and damage)

Every special the sweep reached, for all 13 fighters, including Gaira's three
Tsukamuzo grabs, Hanzo's Mozuotoshi grabs, Bakuenryu and Reppu Shuriken,
Amakusa's two Oumagatoki teleports, Shireijin, Nyumetsuseyo and Shokidan, and
Kyoshiro's Kaenkyokubu fire, frog, lion and wave. Common moves for all 13:
throws, dodge and roll, overhead, C+D, running and dash attacks, Rage
Explosion and Issen. Rage specials, Hanzo's clone and substitutions and
Haohmaru's running rising slash are covered by the earlier art captures.

## Found missing, now added

1. A+B on a special motion plays the C version (Sogetsu's 214 and Gaira's
   421 take B). The port played the B version.
2. Ten specials play another version at full Rage gauge: Haohmaru's, Genjuro's
   and Shizumaru's rising slashes gain a phase on contact; Jubei's Nikkakuratou
   (12 hits), Kazuki's Daibakusatsu, Kyoshiro's Kaenkyokubu (10 hits),
   Charlotte's Tri-Slash, Hanzo's Bakuenryu, Amakusa's Shireijin (7 hits) and
   Zankuro's Break Down Slash change for every button.
3. Amakusa's Tenshohouohjin orb holds the opponent, lifts it and drops it about
   190 fields later; the port struck at once.
4. Effect drawings far below a caster high in the air (Hanzo, Shizumaru) were
   dropped: their offsets did not fit a signed byte.

## Not a move

Pressing A+C, B+D or C+D while being hit only shows the arcade's Counter
display on the hit that interrupts it; actions 0xc8 and 0xca are hit reactions.

## Remaining differences

- Some helper actors have no actor of their own; their pictures are part of
  the move's effect drawings: Genjuro's cards, Ukyo's apples, Hanzo's other
  shuriken and substitution log, four of Amakusa's effects, Kyoshiro's smoke and
  tongue, Shizumaru's charged-D umbrella, Charlotte's Rage shot.
- Effect drawings more than 128 half-pixels to the side still drop: four of
  Genjuro's and fifteen of Amakusa's (the orb at the C distance).
- Kazuki's 214 D plays a second phase (0x302) the port's saien does not.
- Several fighters' effects are sampled every 4 to 8 fields to fit SPI RAM.
