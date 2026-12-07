# AST development workstreams

Baseline: AST83, imported in PR #1. Read [AGENTS.md](../../AGENTS.md) and the [verification guide](../../tests/ast/README.md) before editing. The integration branch is `master`. Keep work units bounded and record ownership in an issue when enabled, or a draft PR otherwise. All tracks use one shared snesrev engine and the original-ROM differential reference.

| Track | Initial work unit | Primary ownership |
| --- | --- | --- |
| A — World | Complete overworld construction and first outdoor frame from `$82:852B` | overworld, map data, world transitions |
| B — Gameplay | Original inventory layout, item usage, combat and dungeon traversal | player, sprites, ancilla, dungeon |
| C — Broadcast | Clock, packet/event schedules, episode progression and audio sync | broadcast logic, clock, SPC/SoundLink |
| D — Platform | Campaign selection, independent reset/boot, save persistence and desktop host | main/config, cart, host integration |
| E — Verification | Reusable probe build/test suite, rapid gates and private regression verification | tests, build, test evidence |

## A — World
Continue AST83 at original `$82:852B`. Recover outdoor map data with explicitly documented supplemental provenance where necessary, reuse shared tilemap/VRAM routines, and extend the 28 natural room-exit fixtures to outdoor logical frames and controller-driven movement. Coordinate SPC with C, and dispatcher/NMI changes with other tracks. Do not substitute restored executable logic for original code.

## B — Gameplay
Audit AST inventory layout and semantic item accesses; implement bounded item-use and combat paths, prioritizing a controller-driven dungeon scenario and the actors encountered there. Coordinate player movement and room-transition changes with A and reset/save semantics with D. Preserve ALTTP defaults and guard unverified branches.

## C — Broadcast
Audit original packet, clock and timed-event behaviour, including the event schedule and episode transition. Establish reproducible native comparisons first; separately investigate SPC upload and recovered SoundLink timing. Keep audio and corpus inputs out of Git. Coordinate changes to NMI with A/E and audio interfaces with D.

## D — Platform
Connect original ROM and explicitly selected supplemental data to the existing desktop host. Establish independent reset-to-first-frame tests, campaign selection, disk save/load and error handling. Preserve the default ALTTP startup. Use headless and ordinary compile checks in the agent environment; platform-specific physical tests are supplementary.

## E — Verification
Consolidate historical probes, share compiled objects, support test selection and deterministic first-divergence reports. Do not spend work on hosted GitHub CI; original inputs stay in private agent environments. Rebuild pristine upstream controls for new release gates rather than relying solely on retained hashes. Do not broaden memory masks to pass a test.

## Integration rules
- Branch from current `master`; one PR per coherent change. Specify ownership and intended shared-file changes before editing.
- Run track-specific reference comparisons plus the focused AST83 gate (or a documented equivalent preserving its coverage) before integration. Base ALTTP compatibility is mandatory, including native and differential traces and direct routine comparisons. Do not merge if the gate fails or has not run. Give exact commands, counts, reference addresses, compared regions, and limitations. Never claim full-frame or physical/audio parity from routine-only tests.
- A shared-file change is not forbidden, but coordinate it before modifying dispatch, WRAM mapping, shared headers, NMI, save format or asset contracts.
- No ROMs, extracted game assets, audio, private paths or generated ROM-derived datasets in public GitHub. Keep detailed private evidence in the project corpus/library.
- Hosted GitHub CI is not planned; private original-ROM verification is the merge gate. A failed or missing test must be reported; the user's PC is not the routine verification gate.

The initial focused command is:
```sh
python3 tests/ast/run_overworld_compare.py /path/to/private/corpus /path/to/private/results
```
