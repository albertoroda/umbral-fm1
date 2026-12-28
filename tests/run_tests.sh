#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
# Every test in app/tests, in the host simulator, four at a time. Silent: the sound is written to app/build/tests/.
#   tests/run_tests.sh
cd "$(dirname "$0")/.." || exit 1
./build.sh --host > /dev/null || exit 1
rm -rf app/build/tests; mkdir -p app/build/tests
ls app/tests/*.txt | xargs -P 4 -I{} sh -c '
    n=$(basename "$1" .txt); o=app/build/tests/$n; mkdir -p "$o"
    if app/build/host/umbral_host "$1" "$o" > "$o/log.txt" 2>&1; then echo "  ok   $n"
    else echo "  FAIL $n"; tail -15 "$o/log.txt"; touch app/build/tests/failed; fi' _ {}
if [ -e app/build/tests/failed ]; then echo "tests: some failed"; exit 1; fi
echo "tests: all $(ls app/tests/*.txt | wc -l | tr -d ' ') passed"
