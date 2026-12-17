# Original disk references

This directory temporarily keeps the user's original Oregon Trail disk images in the development tree so that extracted graphics and data can be checked against the source material while the Uzebox port is being built.

## Disk images

| File | Size | SHA-256 |
| --- | ---: | --- |
| `disks/Oregon_Trail_Disk_1_of_2.dsk` | 143360 | `eafcda20e184757c2395aaf7d39636bd5f649664631cc37487e55e4b062a22de` |
| `disks/Oregon_Trail_Disk_2_of_2.dsk` | 143360 | `5accf6325b1c8de8b1db4639582fff596636cebcbecbdedebe050bedc18fd86b` |

Both are standard 35-track, 16-sector, 256-byte DOS 3.3 images.

## Extraction

`tools/apple2_dos33_extract.py` is a small deterministic extractor. DOS 3.3 binary (`B`) files are written without their four-byte load-address/length wrapper, which gives the actual payload used by the original program.

```sh
python tools/apple2_dos33_extract.py reference/disks/Oregon_Trail_Disk_1_of_2.dsk
python tools/apple2_dos33_extract.py reference/disks/Oregon_Trail_Disk_1_of_2.dsk --out reference/extracted/side1 --binary-only
python tools/apple2_dos33_extract.py reference/disks/Oregon_Trail_Disk_2_of_2.dsk --out reference/extracted/side2 --binary-only
```

The checked-in `reference/extracted/` copies are development conveniences. They can be regenerated from the disks.

Validation performed during this pass:

- extracted Side 1 `L0.PCK` is byte-identical to the previously preserved `disk/GFX/L0.PCK#062000` payload;
- extracted Side 1 `PRAIRIE.IMA` is byte-identical to the previously reconstructed copy;
- this confirms the DOS catalog/T/S-list extraction path is reading the original files correctly.

The `.dsk` files are reference/build inputs only. The Uzebox runtime uses the
converted payload appended inside the single padded `OREGON85.UZE`, with no
separate runtime data files on the SD card.

The supplied `adelikat-oregontrail.bk2` input movie is indexed by
`tools/index_reference_tas.py`. See `docs/TAS_REFERENCE.md` for identity,
verified original-core replay, matching disk/firmware identities and the input
timeline. `docs/TAS_ACCURACY.md` records actual port matches and differences.
