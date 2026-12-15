# Stale tests: kept for reference, not part of the active suite

The active simulator suite is `tests/scenarios/*.x0x` minus the names in
`tests/scenarios/stale.list`, run by `tests/run_scenarios.sh` (which reports
any stale-listed file it excluded). Everything below is historical: it tests
the BREAK part / sample slots / break upload, which were removed from the
firmware in 0.2.19 (BREAK's lane became Synth 3; there are no samples and no
upload). None of it is run by `tests/run_tests.sh` or
`tests/run_scenarios.sh`. Do not "fix" these to pass, and do not delete them
without a reason recorded here; to revive one on purpose, adapt it to the
current firmware and remove it from this list (and from `stale.list`).

| Item | State in this tree | Why stale |
| --- | --- | --- |
| `tests/scenarios/brkfilter.x0x` | absent (listed in `stale.list`) | BREAK filter scenario; BREAK removed in 0.2.19 |
| `tests/scenarios/slices.x0x` | absent (listed in `stale.list`) | BREAK slice playback; no samples in the firmware |
| `tests/scenarios/upload.x0x` | absent (listed in `stale.list`) | break-loop upload; no upload path in the firmware |
| `tests/host/emu_slots_test.mjs` | present, header says STALE | tested the BREAK sample slots (`web_slot_*`); `tools/camelxox_release_check.sh` notes it is not run |
| `tests/host/run_breaks.sh` | present, header says STALE | builds `firmware/src/dsp/breaks.c` and `tests/host/breaks_test.c`, both absent |
| `tests/host/make_test_loops.py` | present, docstring says STALE | made the synthetic loops for the upload scenario / `emu_slots_test.mjs`; still invoked by `tools/camelxox_release_check.sh`, which generates loops nothing then consumes (outside `tests/`; harmless, flagged for whoever next edits that script) |
| `tests/.run_host_stage_temp.sh` | present, header says STALE | a November host-stage temp script referencing breaks/upload/emu-slots; nothing runs it |
| `tests/scenarios/perf.x0x.*.bak` | present | pre-fix backups of `perf.x0x`; the runner only takes `*.x0x`, so they never run |

Not stale, despite the names: `tests/scenarios/old-project.x0x` (a BREAK-era
0.2.18 project/backup must still open, BREAK lane dropped) and the "BREAK"
section wording in `tests/scenarios/section-edits-save.x0x` (the jam
break/ending section) are active migration/section coverage. Likewise
`tests/host/midi_sync_test.mjs` is active but standalone
(`node tests/host/midi_sync_test.mjs`); it is simply not wired into
`tests/run_tests.sh`.

Counts at the 0.2.51 check (2026-12-15): 84 scenario files in this tree
(the three stale BREAK scenarios above are already gone, which is why an
external count of 87 does not match this tree), 55 passing / 29 failing
before the JAM-boot adaptation, all 29 failures from scenarios assuming the
pre-0.2.51 boot screen (the 808 page) instead of the JAM page.
