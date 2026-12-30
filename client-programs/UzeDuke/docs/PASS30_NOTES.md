# Pass 30 — readable flattened Build ramps

- Runtime remains completely slope-free.
- Host-side Build conversion evaluates each floor slope over its sector vertices and flattens it at the midpoint of the original vertical range rather than the first-wall pivot height.
- E1L1 start-courtyard ramp sectors 234 and 235 now flatten to compact floor Z 76 instead of 75; surrounding sector 309 remains 73.
- Build blocking walls are encoded with the existing solid-neighbour sentinel, freeing wall bit 30 for a front-sector `was floor slope` marker.
- If a former sloped floor becomes coplanar with its neighbour after quantization, the renderer still draws its floor boundary.
- Wall records remain 4 bytes and the Pass 29 static E1L1 payload remains 10,349 bytes.
- Bots remain disabled by default and the Pass 29 SE7 silent transporter/parallax-sky behavior is unchanged.
