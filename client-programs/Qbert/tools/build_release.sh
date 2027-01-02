#!/usr/bin/env bash
set -euo pipefail
project_root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
if [[ -f "$project_root/vendor/uzebox/kernel/uzebox.h" ]]; then
    mkdir -p "$project_root/build/tools"
    "${CXX:-g++}" -O2 -DLINUX "$project_root/vendor/uzebox/tools/packrom/packrom.cpp" -o "$project_root/build/tools/packrom"
    exec make -C "$project_root/mode74" UZEBOX_ROOT="$project_root/vendor/uzebox" PACKROM="$project_root/build/tools/packrom" "$@"
fi
exec make -C "$project_root/mode74" "$@"
