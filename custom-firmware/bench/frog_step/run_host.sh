#!/bin/sh
# Build the bytecode and compare it with native C.
# usage: run_host.sh [ROUNDS [FIRST_ROUND]]
# Compiled objects are kept in build/, so ranges of rounds can run in parallel.
set -e
cd "$(dirname "$0")"; FW=../..
mkdir -p build
if [ ! -x build/host_test ] || [ -n "$(find . $FW/src $FW/include -newer build/host_test \( -name '*.[ch]' -o -name '*.py' \) -not -path './build/*' | head -1)" ]; then
    python3 extract.py build/frog_step.inc
    python3 $FW/tools/vmcc/vmcc.py frog_vm.c -I $FW/tools/vmcc/include -I . -I build \
        --stack 256 --prefix FROG_VM -o build/frog_vm --list
    cc -std=gnu99 -O1 -I $FW/include -c $FW/src/uzenet_coproc.c -o build/coproc.o & a=$!
    cc -std=gnu99 -O1 -I $FW/include -c $FW/src/uzenet_coproc_cpu.c -o build/coproc_cpu.o & b=$!
    cc -std=gnu99 -O1 -fwrapv -Wall -Wno-misleading-indentation -Wno-parentheses -I $FW/include -I build -I . \
        -c host_test.c -o build/host_test.o
    wait $a; wait $b
    cc build/host_test.o build/coproc.o build/coproc_cpu.o -o build/host_test
fi
build/host_test build/frog_vm.code.bin build/frog_vm.data.bin "${1:-20}" "${2:-1}"
