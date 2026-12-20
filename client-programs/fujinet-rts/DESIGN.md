# Common-roster medieval RTS demake

The direction is an Age of Empires style skirmish built around villagers,
gathering, housing, recruitment, military counters and destroying the enemy hall.
There is one common roster rather than separate civilizations. It is an original
tile-based implementation and original art, not a conversion of commercial assets.
The 48K Atari 800 remains the graphics, input and bandwidth baseline.

## Implemented roster and initial balance

Two server ticks equal one second. Range and movement use whole world cells;
attack distance is Manhattan distance. Prices and combat values are provisional.

| Unit | Wood | Food | Train seconds | HP | Move ticks/cell | Range | Role |
|---|---:|---:|---:|---:|---:|---|---|
| Villager | 0 | 50 | 3 | 12 | 2 | No military attacks | Chop, farm and build houses |
| Pikeman | 25 | 35 | 4 | 20 | 2 | 1 | Cheap anti-cavalry; 12 damage to scouts/knights, 3 otherwise |
| Archer | 45 | 25 | 5 | 14 | 2 | 1–4 | General ranged infantry; line of sight required |
| Knight | 40 | 100 | 8 | 32 | 1 | 1 | Expensive armored cavalry; 9 damage to archers/skirmishers, 5 otherwise |
| Siege ram | 100 | 50 | 10 | 60 | 3 | 1 | 15 building damage; resists ranged fire; weak against troops |
| Skirmisher | 35 | 15 | 3 | 16 | 2 | 2–3 | Cheap anti-archer; 9 damage to archers, 2 otherwise; line of sight required |
| Scout | 30 | 45 | 3 | 22 | 1 | 1 | Cheap fast cavalry; 3 damage, little protection from arrows |
| Trebuchet | 140 | 80 | 14 | 35 | 4 | 4–9 | Indirect siege; 20 building damage, slow six-tick reload, vulnerable at close range |

Normal attacks reload in two ticks; rams in four and trebuchets in six.
Knights reduce incoming ranged damage by two and rams by three, to a minimum of
one. Rams and trebuchets inflict only one damage on units. Trebuchets currently
carry no packed/deployed toggle or splash damage. Counter tests include duels
with either side getting the first attack, not merely comparing table entries.

## Economy and production

Each player starts with a villager, pikeman, archer, knight and ram, a hall,
a house, 200 wood and 100 food. Starting funds support an initial producer and
recruitment. There are eight unit slots and seven building records per player.

| Building | Wood | Work seconds | HP | Footprint | Trains / purpose |
|---|---:|---:|---:|---|---|
| Town hall | Starting only | — | 50 | 3x2 | Villagers; five population; losing it ends the match |
| House | 40 | 2 | 24 | 2x2 | Adds two population, up to eight per team |
| Barracks | 80 | 4 | 40 | 2x2 | Pikemen |
| Archery range | 80 | 4 | 40 | 2x2 | Archers and skirmishers |
| Stable | 100 | 5 | 40 | 2x2 | Scouts and knights |
| Siege workshop | 140 | 6 | 40 | 2x2 | Rams and trebuchets |

Times exclude walking. Build jobs charge only when successfully completed;
stopping a job or losing its site does not spend wood. Y with a selected villager
opens the bordered build menu at the cursor; Build+A does the same. The menu
shows prices, health, work time and a footprint preview. Roof badges distinguish
the factories without extra terrain IDs: B barracks, R range, S stable, W workshop.

Start opens all unit types with their required producer. Clicking an owned
producer in Move mode filters its train list. There are two active lanes per
player, each attached to a different building. Training deducts costs once and
reserves a free owned unit slot. Reservations count against housing; dead slots
can be recruited again. Completion waits if all exits are blocked or housing is
insufficient. X cancels an unfinished unit with a full refund. Producer destruction
also refunds unfinished training. A spawned unit cannot be refunded.

Five construction records are reserved for each player, requiring choices between factories,
docks and extra housing. The opponent cannot monopolize them. A destroyed starting
house can be rebuilt in its own reserved record. Houses may be rebuilt elsewhere;
housing loss blocks new recruitment without killing existing units.

Chopping gives ten wood after four work ticks. A villager beside a planted field
gives ten food every eight work ticks until stopped. Farms remain renewable map
resources: mining, farm construction/reseeding and carrying resources remain
future work. Basic deterministic bots gather, save for required producers, build
housing/factories, recruit and attack. They are not a full strategic AI.
Destroying the enemy hall wins; losing all military alone does not end the game.

## What still separates this from a full demake

The map is 128x128, streamed through a 32x32 cache, but bases still occupy the
original northwest demo area. A balanced scenario with separated bases and
contested resources remains to be designed. New camera windows currently load
behind an overlay; seamless prefetch remains future work.

Further development needs army paging beyond sixteen units, rally points and group orders, gold/stone gathering,
defenses, technologies/ages, fog and exploration, better
economic/military AI, and the full Atari FujiNet frontend. Each shared capacity
or format change must pass the native Atari tests. Separate civs are intentionally
out of scope. Physical FujiNet/SIO timing has not been verified; the current
native tests establish codec and graphics feasibility, not hardware cross-play.


## Naval play (build 5)

Build a **dock** on dry shoreline using a villager's Build menu. The sea is east
of the starter area (x40..75, y8..39); x38,y12 is an example legal dock site.
Select the dock for its four ship types, or scroll past Trebuchet in the global
Train menu. Ships share the existing population and eight slots per player.

| Ship | Wood / food | HP | Training | Role |
| --- | --- | --- | --- | --- |
| Fishing ship | 60 / 0 | 24 | 4s | FISH command: +10 food every4s; no attack |
| Galley | 90 / 30 | 36 | 6s | Range5, damage6 (3 against fire ships) |
| Fire ship | 80 / 40 | 44 | 7s | Range1, damage12 against ships |
| Cannon galley | 160 / 80 | 40 | 15s | Range3..8, building damage22, slow reload |

Fishing ships use X to cycle MOVE/FISH/STOP; Y selects FISH. Choose a water
square beside the ship to begin fishing. B stops it. Combat ships use normal
move/attack controls; cannon galleys need line of sight and room to back off.
Ships cannot cross land or bridges; villagers and armies cannot cross water.
Dock cancellation/destruction refunds unfinished ships. If water exits are
blocked, a ready ship waits in its queue. Fishing does not deplete water.
The bot currently builds a land army; naval strategy, transports, bridge
clearance, technology research and balanced naval starting positions remain.
