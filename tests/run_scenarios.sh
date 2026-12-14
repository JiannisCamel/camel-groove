#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Run the independent host simulator scenarios (tests/scenarios/*.x0x) in
# parallel. The scenario count grows over time; it is reported, not assumed.
# X0X_TEST_JOBS sets the worker count (default 2).
set -u
cd "$(dirname "$0")/.."
JOBS="${X0X_TEST_JOBS:-2}"
case "$JOBS" in ''|*[!0-9]*) echo "X0X_TEST_JOBS must be a positive integer" >&2; exit 2 ;; esac
[ "$JOBS" -gt 0 ] || { echo "X0X_TEST_JOBS must be > 0" >&2; exit 2; }
[ -x build/host/x0x_host ] || { echo "host simulator is not built; run host/build_host.sh first" >&2; exit 2; }
mkdir -p build/host build/scenarios
COUNT=$(find tests/scenarios -maxdepth 1 -name '*.x0x' | wc -l)
echo "  scenarios: $COUNT (workers: $JOBS)"
find tests/scenarios -maxdepth 1 -name '*.x0x' -print0 |
    xargs -0 -r -n 1 -P "$JOBS" sh -c '
        f="$1"
        n=$(basename "$f" .x0x)
        mkdir -p "build/scenarios/$n"
        if build/host/x0x_host "$f" "build/scenarios/$n" > "build/host/scenario-$n.log" 2>&1; then
            echo "  ok   scenario-$n"
        else
            echo "  FAIL scenario-$n (see build/host/scenario-$n.log)"
            tail -25 "build/host/scenario-$n.log" | sed "s/^/       /"
            exit 1
        fi
    ' sh
rc=$?
[ "$rc" -eq 0 ] || exit "$rc"
echo "  scenarios: $COUNT/$COUNT passed"
