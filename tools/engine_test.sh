#!/bin/sh
# The engine on its own, on this computer (no FM-1, no toolchain): tools/engine_test.c
set -eu
cd "$(dirname "$0")/.."
[ -f base/include/fastmath.h ] || git submodule update --init --recursive
mkdir -p build/engine_test
cc -std=gnu99 -O2 -ffp-contract=off -DPLAT_HOST -Wall -Wextra -Wno-unused-parameter \
   -Ibase/include -Iapp/dsp tools/engine_test.c app/dsp/seb_engine.c app/dsp/seb_params.c app/dsp/seb_presets.c \
   -lm -o build/engine_test/engine_test
build/engine_test/engine_test build/engine_test
