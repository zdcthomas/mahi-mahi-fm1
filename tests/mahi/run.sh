#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Mahi Mahi's tests: the C model, pictures and sound against the prototype (needs node), and random hands on the panel.
set -e
cd "$(dirname "$0")/../.."
O=build/rt; rm -rf $O; mkdir -p $O; exec 3>&1; { 
CC="${CC:-cc} -O2 -g -Wall -Wextra -Wno-unused-function -Wno-unused-variable -fsanitize=undefined,address -fno-sanitize=shift -Ifirmware/src"
$CC -o $O/model tests/mahi/model.c & $CC -DNV=16 -o $O/song tests/mahi/song.c & $CC -o $O/team tests/mahi/team.c & $CC -o $O/tut tests/mahi/tut.c & wait
for i in 0 1 2 3; do
    a=$((i * 2001)); b=$((a + 2001))
    (node tests/mahi/model.js $a $b > $O/mj$i; $O/model $a $b > $O/mc$i; cmp $O/mj$i $O/mc$i && echo "ok model $a..$b" || echo "FAIL model $a..$b") &
    (node tests/mahi/song.js $((i + 1)) 700 $O/ops$i > $O/sj$i; $O/song $O/ops$i > $O/sc$i; cmp $O/sj$i $O/sc$i && echo "ok song $i" || echo "FAIL song $i") &
done
wait
for i in 0 1 2 3 4 5; do ($O/tut $((i * 12)) $((i * 12 + 12)) || echo "FAIL tutorial $i") & done
for i in 1 2 3 4 5 6 7 8 9 10 11 12; do ($O/team $i 10000 || echo "FAIL team $i") & done; wait
} 2>&1 | tee $O/log >&3
! grep -q FAIL $O/log
