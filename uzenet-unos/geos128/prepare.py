"""Apply reproducible GPL frontend hooks to an isolated, pinned VICE checkout."""
from pathlib import Path
import json,shutil,subprocess,sys
PIN='46b1bc4393251f838ce3dadd241c1f567d9371d1'
root=Path(sys.argv[1]).resolve()
revision=(json.loads((root/'UNOS-SOURCE.json').read_text())['upstream'] if (root/'UNOS-SOURCE.json').exists()
    else subprocess.check_output(['git','-C',str(root),'rev-parse','HEAD'],text=True).strip())
assert revision==PIN,'Unexpected VICE revision'
target=root/'vice/src/arch/headless'
for name in ('headless.c','headless.h'):shutil.copyfile(Path(__file__).with_name(name),target/('unos_'+name))
def patch(name,old,new):
    p=target/name;s=p.read_text()
    if new in s:return
    assert s.count(old)==1,(name,old)
    p.write_text(s.replace(old,new))
patch('vsyncarch.c','#include "joystick.h"','#include "joystick.h"\n#include "unos_headless.c"')
patch('vsyncarch.c','void vsyncarch_postsync(void)\n{','void vsyncarch_postsync(void)\n{\n    unos_headless_tick();')
patch('mousedrv.c','#include "mousedrv.h"','#include "mousedrv.h"\n#include "unos_headless.h"')
patch('mousedrv.c','int mousedrv_resources_init(const mouse_func_t *funcs)\n{','int mousedrv_resources_init(const mouse_func_t *funcs)\n{\n    unos_headless_mouse(funcs);')
patch('../../vdc/vdc.c','#include "vdc.h"','#include "vdc.h"\n#ifdef USE_HEADLESSUI\n#include "unos_headless.h"\n#endif')
patch('../../vdc/vdc.c','    /* actually draw the current raster line */','''#ifdef USE_HEADLESSUI
    /* Track the actual first active line; border_height is a legacy constant
       and does not follow GEOS changing VDC timing from PAL to NTSC. */
    if (vdc.draw_active && vdc.display_enable && !vdc.vsync) {
        unos_headless_vdc_origin(vdc.raster.current_line, vdc.frame_counter);
    }
#endif
    /* actually draw the current raster line */''')
print('Applied UNOS capture/input frontend hooks to VICE',PIN)
