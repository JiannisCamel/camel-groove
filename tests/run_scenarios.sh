#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Run the active host simulator scenarios (tests/scenarios/*.x0x minus the
# stale names in tests/scenarios/stale.list; see tests/STALE.md) in
# parallel. The scenario count grows over time; it is reported, not assumed.
# A stale-listed file that is present is reported as excluded, never
# silently skipped. X0X_TEST_JOBS sets the worker count (default 2).
set -u
cd "$(dirname "$0")/.."
JOBS="${X0X_TEST_JOBS:-2}"
case "$JOBS" in ''|*[!0-9]*) echo "X0X_TEST_JOBS must be a positive integer" >&2; exit 2 ;; esac
[ "$JOBS" -gt 0 ] || { echo "X0X_TEST_JOBS must be > 0" >&2; exit 2; }
[ -x build/host/x0x_host ] || { echo "host simulator is not built; run host/build_host.sh first" >&2; exit 2; }
mkdir -p build/host build/scenarios
STALE=" "
if [ -f tests/scenarios/stale.list ]; then
    while read -r name _; do
        case "$name" in ''|'#'*) continue ;; esac
        case "$name" in *[!a-zA-Z0-9_-]*)
            echo "tests/scenarios/stale.list: bad scenario name '$name'" >&2; exit 2 ;;
        esac
        STALE="$STALE$name "
    done < tests/scenarios/stale.list
fi
LIST=$(mktemp "${TMPDIR:-/tmp}/x0x-scenarios.XXXXXX") || exit 2
trap 'rm -f "$LIST"' EXIT INT TERM
COUNT=0
EXCLUDED=""
for f in tests/scenarios/*.x0x; do
    [ -e "$f" ] || continue
    n=$(basename "$f" .x0x)
    case "$STALE" in
        *" $n "*) EXCLUDED="$EXCLUDED $n" ;;
        *) echo "$f" >> "$LIST"; COUNT=$((COUNT + 1)) ;;
    esac
done
echo "  scenarios: $COUNT active (workers: $JOBS)"
[ -z "$EXCLUDED" ] || echo "  stale excluded:$EXCLUDED (tests/STALE.md)"
tr '\n' '\0' < "$LIST" | xargs -0 -r -n 1 -P "$JOBS" sh -c '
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
