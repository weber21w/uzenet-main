#!/bin/sh
set -eu
cd "$(dirname "$0")"
cc -std=c99 -O2 -Wall -Wextra -Iinclude d64_boot_regression.c -o d64_boot_regression
./d64_boot_regression
rm -f d64_boot_regression
