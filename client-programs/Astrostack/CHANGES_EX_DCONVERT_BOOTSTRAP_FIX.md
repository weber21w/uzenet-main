# EX dconvert bootstrap fix

The EX resource configuration uses dconvert's `-1` output offset, which means
"append at the current end of the output file."  Unlike Tower of Rubble,
Astrostack has no earlier graphics-resource dconvert pass that creates the DAT
first.  Calling dconvert on a missing `ASTROEX.DAT` therefore failed before any
EX source was compiled.

This pass:

- creates a zero-filled 512-byte sector 0 before dconvert runs;
- leaves `sd-resource-gen.cfg` using `-1`, so dconvert appends transformed audio
  after sector 0 and writes its resource offsets into that directory sector;
- validates the four little-endian sector entries after dconvert finishes;
- verifies each resource range is large enough for title, gameplay, and score
  ADPCM payloads;
- rejects a DAT whose end-marker lies outside the generated file.

This preserves the runtime directory format expected by `AstroExReadDirectory()`
without inventing fixed sector offsets in C.
