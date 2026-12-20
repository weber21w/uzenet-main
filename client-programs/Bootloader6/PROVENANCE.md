# Bootloader 6 (UzeNet game loader)

Source snapshot of `uzebox-master/demos/BootloaderUzenet`, 2026-12-18, without
its build outputs and hardware logs. It is Bootloader5 extended for UzeNet
(see README.txt and DESIGN.txt) and reports version 6000 at 0xF006, keeping
Bootloader5's fixed SD/FAT/SPM entry points.

`default/Bootloader5.hex` is the V6 image BootJacker installs
(`client-programs/BootJacker`). It rebuilds byte-for-byte with:

```sh
make -C default Bootloader5.hex UZEBOX_ROOT=<uzebox tree>
```

`UZEBOX_ROOT` defaults to UNTool's release inputs (`UNTool/build/uzebox`,
from `UNTool/tools/fetch_release_inputs.py`); it supplies `kernel/bootlib.s`,
the 5x7 font and `packrom`. The existing source copyright and GPL notices apply.
