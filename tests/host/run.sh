#!/bin/bash
# Host verification: builds the 12 application modules against fake HAL stubs
# (tests/host/mock_inc) and runs host_test.c on the PC. No board needed.
# Needs gcc. Run from any folder: ./tests/host/run.sh
set -e
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
OUT="$ROOT/build/host_test"
mkdir -p "$ROOT/build"

MODULES="scheduler software_timer button traffic_light lcd dht20 global \
fsm_mode fsm_automatic fsm_manual fsm_tuning display"
SRC=""
for m in $MODULES; do SRC="$SRC $ROOT/Core/Src/$m.c"; done

gcc -std=gnu11 -Wall -Wextra \
    -I"$ROOT/tests/host/mock_inc" -I"$ROOT/Core/Inc" \
    $SRC "$ROOT/tests/host/host_test.c" -o "$OUT"
"$OUT"
