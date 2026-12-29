#!/usr/bin/env bash
# Builds AutoIndicators.asi with Zig (https://ziglang.org, tested with 0.17.1) and tests it.
# ZIG=/path/to/zig.exe bash build-tequila.sh [LoronsoDev's original AutoIndicators.asi]
# With the original it also shows that it stops in the layout of Tequila's native engine.
set -eo pipefail
cd "$(dirname "$0")"
ZIG="${ZIG:-zig}"; T=tequila_test; B=build/tequila; mkdir -p $B
F="-target x86_64-windows-gnu -std=c++20 -O2 -DNOMINMAX -DWIN32_LEAN_AND_MEAN -Iinclude"
"$ZIG" c++ $F -Wall -Wextra -Wno-missing-field-initializers -shared -s -o $B/AutoIndicators.asi AutoIndicators/AutoIndicators.cpp -luser32 -lpsapi
"$ZIG" c++ $F -IAutoIndicators -o $B/test_ai.exe AutoIndicators/test.cpp -luser32 -lpsapi
"$ZIG" c++ $F -o $B/host.exe $T/host.cpp
"$ZIG" cc -target x86_64-windows-gnu -shared -o $B/larp-image-decoy.dll $T/decoy.c
if [ -n "$1" ]; then cp "$1" $B/original.asi; fi
cd $B; rm -f ./*.lib ./*.pdb
./test_ai.exe > test_ai.txt || { grep FAIL test_ai.txt; exit 1; }; echo "test_ai: $(grep -c ^PASS test_ai.txt) passed"
if [ -f original.asi ]; then
  if ./host.exe original.asi native larp-image-decoy.dll > original.txt; then echo "unexpected: the original works here"; exit 1; fi
  echo "original: $(tail -1 original.txt)"
fi
for m in native late nomgr wrongbuild unmap notice nosub; do ./host.exe AutoIndicators.asi $m larp-image-decoy.dll | tail -1; done
echo "ALL OK"
