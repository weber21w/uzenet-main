# The pitching and batting close-up

The field view has to show nine fielders, so the batter is 13 pixels tall there
and a pitch is a dot moving 36 pixels down the screen. That leaves room for one
decision (when to press a button). The duel gets its own view, with a strike
zone large enough to make height, side and timing all matter.

## What the genre does

Classic console and handheld baseball games mostly converge on these ideas. We
use the ideas only; layout, art, numbers and names here are our own.

| Idea | Used here |
| --- | --- |
| A close camera behind the plate or the mound for the duel, and a cut to a field view once the ball is hit | Yes, from behind the plate |
| A batter who can shift in the box | Yes, the batter moves with the bat mark |
| Pitch choice, then aiming, sometimes with a late nudge in flight | Yes; only the curve can be nudged |
| A meter that trades speed against accuracy | Yes, hold and release on the pitch button |
| Timing decides pull or opposite field | Yes |
| Height of contact decides grounder, line drive or fly | Yes |
| Safe, aggressive and bunt swings | Yes |
| Holding up a swing | Yes, with A |

## Camera and layout (136x80, four colours)

Colour 1 is set per row, so the sky, wall, grass and infield dirt cost no pixels:

    rows  0-8    crowd; also the message strip
    rows  9-13   outfield wall
    rows 14-49   outfield grass, infield dirt, pitcher on the mound
    rows 50-79   dirt, plate and batter's boxes

The pitcher is about 20 pixels tall and the batter about 50, to the left of the
plate, or mirrored to the right when left-handed. The strike zone is 25x25 pixels. Rules work in plate units: the zone is
-8..8 both ways and the aim reaches -14..14. One unit is 1.5 pixels. The ball
grows through five sizes on a perspective path, with a shadow on the ground.

## Pitching

1. D-pad moves the target, in and out and up and down.
2. Hold B (fastball), X (curve) or Y (changeup) to wind up. The meter fills.
3. Release to throw. A short wind-up is slow but goes where it is aimed. The
   marked band is the fastest. Past it the pitch goes wild, more the longer it
   is held, and it is thrown automatically after one second.
4. A curve starts high and outside its target and breaks late. Left/Right
   during the first part of its flight bends it up to four more units.
   A changeup looks like a fastball at release, then arrives late and sinks.

Every pitch tires the arm, harder ones more. Each quarter of strength lost makes
every pitch one tick slower and lowers the top of the marked band by one, so the
same wind-up starts to go wild. Strength scales with the length of the game. A
reliever starts fresh. The computer changes a tired pitcher too.

A runner's lead is drawn on a small diamond. Runners advance two units of 256 a
tick during the duel and six once the ball is live, so a steal is decided by the
jump, the pitch and the catcher's throw together.

The target is drawn only for the pitcher: on their own console in solo, cable
and online games. Two players sharing one screen do not see it. The pitch letter
in the HUD stays blank until the pitch is over.

## Batting

- D-pad moves the bat mark; the batter steps with it.
- B swings, X swings for power. The bat arrives three ticks later, so a swing
  has to start before the ball does. Power has a smaller mark and less time.
- A during those ticks holds the swing up. It then counts as a take.
- Y squares to bunt. The bat stays out until the pitch arrives; A pulls it back.
  Left/Right at contact pushes the bunt to that side.

Contact uses three errors:

| Error | Effect |
| --- | --- |
| Timing | Early pulls to left field, late goes to right (reversed for left-handers); too much is foul |
| Ball above or below the mark | Above: fly ball. Level: line drive. Below: grounder. At the limit: foul tip |
| Ball inside or outside the mark | Weaker contact |

## Computer team

It uses the same controls as a player: the same wind-up, the same mark moving one
unit per tick, the same three-tick swing. It never reads a human's buttons.

- Pitching: NORMAL aims mostly inside the zone with uneven wind-ups. HARD works
  the edges, winds up near the band and throws three ticks faster.
- Batting: each pitch it decides once whether to swing, a timing error and a
  placement error. Off-speed pitches and edges widen both. HARD is more patient
  and has smaller errors. It bunts now and then with a runner on first.
- NORMAL solo games show the batter where the pitch is going, halfway in.

## Cut to the field

The close-up stays for five ticks after contact so the hit is visible, while the
play is already live underneath. Then the existing field view, fielding, running
and camera take over unchanged. Fouls, strikeouts and walks stay in the close-up.

## Two players, cable and online

All duel state advances only from the confirmed inputs every console already
shares, and all randomness comes from the existing confirmed-input generator.
Nothing new is sent. What each console draws (the target, the hint) never feeds
back into the rules. The rules changed, so the compatibility hash changes and old
builds cannot join. In four-player games the seats keep their existing roles.

## Memory budget

| | Build 1 | Build 2, the close-up | Build 3 |
| --- | --- | --- | --- |
| Flash | 45,444 of 61,440 | 57,094 | 55,506 |
| Static RAM | 3,779 | 3,789 | 3,800 |
| Lowest stack margin seen | 207 | 195 | 191 (the checks require 128) |

Build 3 stores the close-up figures as runs of colour and lets the linker shorten
calls, which paid for its new features.

There is no new buffer: the backdrop unpacks straight into the frame buffer, and
figures are drawn from flash. The close-up replaces the field tiles and field
overview while it is shown, so it also has to fit the same painting interval.
