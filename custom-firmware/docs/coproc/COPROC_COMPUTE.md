# UzeNet Coprocessor — 3D Math, Physics, AI & Compression

Even games that render 100% natively on the ATmega644 (Mode 3, Mode 13, custom scanline modes) can offload heavy per-frame math, 3D projection, collision detection, pathfinding, procedural generation, hashing, and decompression to the 80 MHz ESP8266 over a single UART packet.

---

## 1. 3D Geometry, Sorting & Raycasting

| Opcode | Command | Reply | Description |
|---:|---|---|---|
| `0x05` | `WALK_TREE` | `LEAF_LIST (0x84)` | Front-to-back / back-to-front BSP / binary plane-tree traversal from `PLANE_TREE` slot (`coproc_plane_node_t`) |
| `0x06` | `XFORM_PROJECT` | `DRAW_LIST (0x83)` | 3D matrix transform, near-plane clipping, perspective projection & backface culling of `VERTS_3D` + `PRIMS_3D` → ready-to-draw `coproc_draw_tri_t[]` |
| `0x07` | `SORT_INDEX` | `DRAW_LIST (0x83)` | Fast painter's algorithm depth sort of `coproc_sort_entry_t[]` |
| `0x08` | `RAY_BATCH` | `RAY_RESULTS (0x85)` | Batched 2D ray-vs-segment intersection queries against `SEGMENTS_2D` (`coproc_seg2d_t[]` → `coproc_ray_hit_t[]`) |
| `0x0F` | `SPAN_WALLS` | `SPAN_LIST (0x8C)` | Projects visible 2.5D wall spans for native AVR vertical-stripe renderers |

---

## 2. Collision, Math & Physics Batches

### `COPROC_CMD_COLLIDE_BATCH (0x09)` → `COLLIDE_PAIRS (0x86)`
Broadphase + narrowphase AABB overlap detection across an array of `coproc_aabb_t` boxes, returning colliding index pairs `coproc_collide_pair_t[]`.

### `COPROC_CMD_MATH_BATCH (0x0A)` → `MATH_RESULTS (0x87)`
Evaluates batches of fixed-point math operations in one round-trip (`coproc_cmd_math_batch_t` + `coproc_math_in_t[]`):
- `COPROC_MATH_ATAN2 (0x01)`: Integer 2D angle
- `COPROC_MATH_HYPOT (0x02)`: Integer Euclidean distance `sqrt(x² + y²)`
- `COPROC_MATH_SINCOS (0x03)`: Packed `(sin_q14 << 16) | (cos_q14 & 0xFFFF)`
- `COPROC_MATH_NOISE2D (0x04)`: 2D value/gradient noise (`x, y` in `Q8.8` → `0..65535`)

### `COPROC_CMD_PHYS_BATCH (0x18)` → `PHYS_RESULT (0x8E)`
Batched 2D/3D rigid-body / circle / ball integration, restitution, friction, and wall/entity bounce solver (used for high-precision multi-ball physics without burning AVR cycles).

---

## 3. Grid AI: Pathfinding, Flow Fields, FOV & Procedural Generation

All grid commands operate directly on a `COPROC_BUF_NAV_GRID` arena slot (upload your tile walkability/opacity grid once, query every frame):

| Opcode | Command | Reply | Description |
|---:|---|---|---|
| `0x0C` | `PATHFIND` | `PATH_RESULT (0x89)` | Fast A* shortest path on `NAV_GRID` (returns packed waypoint list + total cost) |
| `0x12` | `FLOW_FIELD` | `GRID_RESULT (0x8D)` | Multi-agent Dijkstra/BFS flow field toward a target cell (lets dozens of enemies steer around obstacles in O(1) on AVR) |
| `0x13` | `GRID_FOV` | `GRID_RESULT (0x8D)` | Shadowcast / line-of-sight visibility bitmask from an observer tile (roguelikes, stealth, fog-of-war) |
| `0x19` | `PROC_GEN` | `GRID_RESULT (0x8D)` | Deterministic seeded dungeon / cave / cellular-automata / noise map generation |
| `0x1A` | `LIGHTMAP` | `LIGHTMAP (0x8F)` | Dynamic 2D point-light / falloff grid solver with wall occlusion |

---

## 4. Hashing, Hardware TRNG & Decompression

### `COPROC_CMD_STATE_HASH (0x0D)` → `HASH_TRNG (0x8A)`
```c
typedef struct {
    uint32_t fnv1a_hash; /* FNV-1a 32-bit hash of arena slot slice (desync detection!) */
    uint32_t hw_trng;    /* Hardware ESP8266 true random 32-bit seed */
} coproc_rsp_hash_trng_t;
```
Ideal for lockstep netplay desync detection (hash your game state in 1 packet) and seeding PRNGs with true hardware entropy.

### Decompression Engines (Save AVR Flash & SD Bandwidth)

| Opcode | Command | Format | Destination |
|---:|---|---|---|
| `0x0E` | `DECOMPRESS` | **LZ4** raw block | Arena `dst_slot`, or `0xFF` → `COPROC_RSP_DATA_BLOB (0x8B)` |
| `0x17` | `INFLATE` | **Deflate / zlib** | Arena `dst_slot`, or `0xFF` → `COPROC_RSP_DATA_BLOB (0x8B)` |
| `0x5B` | `INFLATE_STREAM` | **Deflate / zlib / gzip**, any length, a packet at a time | The replies (`COPROC_RSP_INFLATE 0x97`), or an arena slot |
| `0x1B` | `RLE_DECODE` | **PackBits** byte-RLE | Arena `dst_slot`, `0xFF` → `DATA_BLOB`, or `0xFE` → directly into Framebuffer |

> [!TIP]
> Combining `COPROC_CMD_FLASH_SLOT` + `DECOMPRESS` lets a 60 KiB AVR ROM unpack compressed level packs, audio banks, or tile sheets at ESP8266 speed without linking any decompressor into AVR flash.

#### Streaming inflate (`0x5B`)

`BEGIN` once, then `FEED` compressed bytes. Each reply says how many it `consumed` and how much output there is `total_out`:

- `NEED`: send the next piece.
- `MORE`: the output is full. `FEED` again from the first byte not consumed.
- `DONE`: finished, with the length and checksum checked (`FLAG_CHECKED`).
- `0x80` and up: an error, and the stream is over.

| Sink | Where the output goes | Arena |
|---|---|---|
| `HOST` | Into the replies, ready to use | A window slot of `2^window_bits`, 32 KiB for any file |
| `SLOT` | Into an arena slot, which is also the window | The output's size |
| `OPS` | Into the replies, as literals and "copy n bytes from d back" | None: the host applies the copies to what it already holds, for example in SPI RAM. It must check the checksum itself. |

The decoder takes about 1.7 KiB of heap until `END`. It needs feature level 1; older firmware and the 1 MiB build answer `COPROC_ERR_BAD_OPCODE` to `BEGIN`. `INFLATE (0x17)` uses the same decoder on every build.
