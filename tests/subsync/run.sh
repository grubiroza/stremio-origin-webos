#!/bin/bash
# tests/subsync/run.sh : builds and runs Auto-sync's tests (domar 0086). The fake headers stand in for the platform
# layer and for threads; subsync.c is built inside the test (its own functions are tested too)
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"; mkdir -p "$ROOT/build"
${CC:-cc} -std=c11 -D_GNU_SOURCE -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers -O1 -g ${SB_ASAN:+-fsanitize=address} -I"$ROOT/tests/subsync/fake" -I"$ROOT/src" -I"$ROOT/third_party/cjson" "$ROOT/tests/subsync/subsync_test.c" "$ROOT/third_party/cjson/cJSON.c" -lm -o "$ROOT/build/subsync_test"
"$ROOT/build/subsync_test"
