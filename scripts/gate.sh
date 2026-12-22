#!/bin/sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
BUILD_DIR="\${BUILD_DIR:-$ROOT/build}"
cd "$ROOT"
printf '%s\n' '== CiderMem Python layout tests =='
python3 -m unittest discover -s tests -v
printf '%s\n' '== CiderMem configuration JSON =='
python3 -m json.tool config/cidermem.json >/dev/null
printf '%s\n' '== CiderMem C11 configure =='
cmake -S . -B "$BUILD_DIR" -DCMAKE_BUILD_TYPE=Debug
printf '%s\n' '== CiderMem C11 build =='
cmake --build "$BUILD_DIR" --parallel
printf '%s\n' '== CiderMem C11 tests =='
ctest --test-dir "$BUILD_DIR" --output-on-failure
printf '%s\n' 'GATE PASS: all commands above completed successfully.'
