#!/usr/bin/env python3
"""Install the built profile in an isolated, already overlaid ESP-AT checkout.
Does not build, flash, or change SDK/TLS/network configuration.
"""
import argparse,shutil
from pathlib import Path
from make_native_core import generate
ROOT=Path(__file__).resolve().parents[1]
def main():
 p=argparse.ArgumentParser();p.add_argument('--checkout',type=Path,required=True);p.add_argument('--build',type=Path,required=True);a=p.parse_args();tree=a.checkout.resolve();build=a.build.resolve()
 inc=tree/'main/interface/uart/un_coproc.inc';cmake=tree/'main/CMakeLists.txt';un=tree/'main/un'
 if not inc.exists() or not (un/'uzenet_coproc.h').exists():p.error('Requires an isolated ESP-AT checkout with the compatible Uzenet UART-v4 overlay installed.')
 if not (build/'libnhl94_native.a').exists():p.error('Run build.py and build_native_profile.py first.')
 shutil.copyfile(ROOT/'vendor/coproc/include/uzenet_coproc.h',un/'uzenet_coproc.h')
 (un/'uzenet_coproc.c').write_text(generate((ROOT/'vendor/coproc/src/uzenet_coproc.c').read_text()))
 shutil.copyfile(ROOT/'firmware/nhl94_native.h',un/'nhl94_native.h')
 s=inc.read_text()
 if 'plat.native_model_fn = nhl94_native_step;' not in s:
  marker='    plat.trng_fn =';assert s.count(marker)==1
  s='#include "nhl94_native.h"\n'+s;s=s.replace(marker,'    plat.native_model_fn = nhl94_native_step;\n'+marker);inc.write_text(s)
 comp=tree/'components/nhl94_native';comp.mkdir(exist_ok=True);shutil.copyfile(build/'libnhl94_native.a',comp/'libnhl94_native.a')
 (comp/'CMakeLists.txt').write_text('idf_component_register()\ntarget_link_libraries(${COMPONENT_LIB} INTERFACE "${CMAKE_CURRENT_LIST_DIR}/libnhl94_native.a")\n')
 s=cmake.read_text();tag='# NHL94 compiled gameplay profile'
 if tag not in s:
  s+='\n'+tag+'\nset_source_files_properties(un/uzenet_coproc.c PROPERTIES COMPILE_OPTIONS "-Wno-unused-function;-Wno-unused-variable")\n';cmake.write_text(s)
 print('Installed compiled profile in',tree,'; SDK, TLS, network config and hardware untouched.')
if __name__=='__main__':main()
