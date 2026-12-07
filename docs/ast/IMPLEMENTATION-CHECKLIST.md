# AST31 — Engine difference audit and implementation checklist

Baseline: upstream snesrev/zelda3 45a149d8b4bb8098f53d1009f76e76e7d8b79bbf. Reference: four original AST dumps and four September 2020 restored episodes. No ALTTP-DX, no leaked code. This is a living backlog, not a claim that every difference is known. Evidence is from AST00–27 checkpoint reports and the AST28 dispatcher census. No gameplay code changed in AST28–29.

## Status legend
- [V] bounded native/reference comparison passed; production integration and full trajectories remain open.
- [P] partially investigated/implemented; remaining boundary explicitly stated.
- [O] open audit or implementation question; not a confirmed difference unless marked as such.

## A. Audit infrastructure (first, blocking new implementation batches)
- [ ] AUD-01: pin all ROM revisions and patch provenance; carry forward the 21 unexplained restoration bytes (AST05); retain 2015/2011 references separately.
- [ ] AUD-02: enumerate reset, IRQ/NMI, main dispatch, all submodule tables, player states, sprite/ancilla IDs, room tags, items, dialogue commands and other indirect dispatch roots; record target per week and restoration stage. AST28 main table census complete; AST29 resolves reset/NMI/IRQ trampolines, 12 bounded major tables and 268 JP dispatch candidates. Other dispatch forms, full call graph and reachability remain open.
- [ ] AUD-03: upgrade AST09 prefix matching to complete routine/control-flow and referenced-data matching; verify M/X widths, DBR/DPR, calls and jump tables; allow split/merged routines and multiple entry points. Every inherited label remains queued until adjudicated; deduplicate aliases before measuring function coverage.
- [ ] AUD-04: recover AST-only routines from reset/dispatch/call graph and runtime code/data traces. Record ambiguous bytes and inaccessible PSRAM as unknown, not absent code. Include unreferenced candidate executable regions with confidence levels.
- [ ] AUD-05: compare JP1.0, JP1.2, BS ALTTP, US and AST; attribute regional vs broadcast platform vs AST vs restoration changes. Full function equivalence requires data and side-effect review, not exact prefix.
- [ ] AUD-06: WRAM/SRAM/PPU/APU/BS-X register ledger; track fields, widths, aliases, reads/writes, ownership, reset, lifetime, save layout, hardware side effects. Correct DBR assumptions (AST15). Keep episode-dependent addresses.
- [ ] AUD-07: generate routine-level disposition manifest: source/target addresses, reachability, match confidence, delta provenance, native implementation, asset dependencies, caller/callee edges, tests, status, blockers; two independent axes for RE closure and native integration.
- [ ] AUD-08: instrument emulator for full independent trajectories, branch coverage and first divergence; capture original dumps under explicit reconstructed PSRAM assumptions and full restored reference. Record known missing broadcast inputs. Distinguish untested from unreachable.
- [ ] AUD-09: define production asset schema and build/test/CI baseline; desktop SDL2 dependency unresolved; keep baseline ALTTP running and unchanged in default mode.

## B. Boot, platform, campaign and save
- [ ] SYS-01 [O]: reset, memory clear/init, initial episode state and main dispatch (24 slots, 22 distinct targets per episode, AST28); remap module IDs and aliases, not ALTTP indices.
- [ ] SYS-02 [O]: NMI/IRQ (27 upload modes vs 25 JP), frame loop, input sampling, DMA, HDMA, lag behavior, platform register accesses; native host equivalents for BS-X memory and clock services. Do not copy developer/debug paths indiscriminately.
- [ ] SYS-03 [O]: four-episode selection, title/opening, hero selection, new/continue, initialization defaults, week-specific scripts, end/credits. Establish original vs restoration menus.
- [ ] SYS-04 [O]: persistent save state, checksum, carryover, missed items, deaths/restarts, episode transitions; verify save compatibility separately from native save format.
- [ ] SYS-05 [O]: broadcast clock, event scheduling, pause semantics, time expiry, score accounting, results/rank. Walkthrough RAM leads unverified (AST00 research notes).
- [ ] SYS-06 [O]: timed weather, enemy changes, supplies and other event effects; audit all four timelines, ordering, repeated events and restoration differences.
- [ ] SYS-07 [O]: SoundLink cue synchronization, music/speech/subtitles and restoration alternatives; document missing audio sources, test against transcripts and broadcast footage.

## C. Dungeon engine
- [ ] DNG-01 [V]: AST room header/metadata, static 32x32 grids and expanded tilemaps (AST05–08,17); native integration + production asset format outstanding.
- [ ] DNG-02 [V]: four-byte object streams; registration and restored drawing layer (AST13–15); unused handlers unverified; extracted patterns not yet general room editor or production compiler.
- [ ] DNG-03 [V]: door graphics offsets and Japanese one-way shutters (AST15); all later door interactions and special transitions still open.
- [ ] DNG-04 [V]: variable-length pushable-block and torch tables, load/draw (AST16); actual interactions open.
- [ ] DNG-05 [V]: complete native room construction including adjacent room persistence (AST17); standalone fixture only.
- [ ] DNG-06 [V]: real theme-specific attributes, basic and complex collision, chest suppression tags 41/42 (AST18); runtime re-generation after changes untested.
- [ ] DNG-07 [V]: ordinary entrance initialization (AST20), progression update, coordinates and camera; special entrances/exits open.
- [ ] DNG-08 [V]: camera follow and quadrant visited masks (AST25), restored W4 table delta; reason unknown.
- [ ] DNG-09 [P]: ordinary door transition initiation verified (AST26); destination reload, scroll, VRAM, state retention, final input unlock not verified.
- [ ] DNG-10 [O]: staircases, pits/falling, warp tiles, spiral stairs, exits, special door kinds and floor/room changes; restoration staircase exceptions tracked separately.
- [ ] DNG-11 [O]: chest opening and contents, pots/rupees, movable objects, torches, switches, shutter triggers, crystal switches, keys and persistent state writes.
- [ ] DNG-12 [O]: all 67 room tag handlers including AST slots 40–42, dungeon maps/compass, boss completion/tablets, entrance reset and return routes.

## D. Player, items and combat
- [ ] PLY-01 [V]: ordinary walking, selected collision, velocity, animation, player OAM and DMA selection (AST23–24); actual full state dispatcher and independent trajectories open.
- [ ] PLY-02 [V]: saved coordinate layout change at $3E–41; audit ALL readers and writers including overworld, knockback and special states.
- [ ] PLY-03 [P]: dash direction and animation verified (AST04/27); integrate charging, running, wall impact, transition, exit and deceleration.
- [ ] PLY-04 [O]: all 32 AST player state vectors (AST29 corrects AST02’s JP-sized 31-entry extraction), changed/replaced/unused states; medallion entries not adjudicated. Test state transitions and effects.
- [ ] PLY-05 [O]: sword, shield, damage, recoil, invulnerability, death, healing, armor/glove behavior; compare difficulty rules rather than assume differences.
- [ ] PLY-06 [O]: 21 Y-item actions vs 20 JP, item dispatch and inventory layout, pickups, ammunition, boots, bow, bombs, boomerang, hookshot, rods, bottles/bee, magic and other reachable items; AST-specific flute behavior and rental lifecycle are research leads.
- [ ] PLY-07 [O]: lifting, throwing, digging, swimming, pushing, pulling, environmental interactions, NPC interaction and help controls.

## E. Overworld and entities
- [ ] OW-01 [O]: map tables, tile/map decompression, area loading, entrances/exits, overlays, collision and scrolling; no complete overworld port yet.
- [ ] OW-02 [O]: map/area restrictions, transport/flute, transitions, special areas, weather-dependent access and event flags.
- [ ] OW-03 [O]: rental shops, Mole locations/logic (original vs restoration), NPC schedules/dialogue, secrets, collectibles and score triggers.
- [ ] ENT-01 [O]: sprite initialization and active tables (243 IDs each), 12 lifecycle slots, ID/state dispatch, spawn conditions, AI and drop tables; enumerate actual episode usage and validate reachable variants.
- [ ] ENT-02 [O]: bosses, attacks, projectiles, damage, special dungeon encounters and victory conditions; include restoration boss corrections.
- [ ] ENT-03 [O]: 74 ancilla slots (67 in JP ALTTP; AST adds IDs 44–4A), particles, interactives, cutscene actors, timed spawns, resource limits and object lifetimes.

## F. Presentation and content extraction
- [ ] GFX-01 [V]: dungeon graphics decompression, background palettes, initial animation and VRAM layout (AST19); 744 tested entrance configurations, shared PPU, not full gameplay frames.
- [ ] GFX-02 [V]: ordinary sprite graphics including restoration decompressor hook, both avatars and palette/bank selection (AST21–22); equipment and runtime sprite updates open.
- [ ] GFX-03 [O]: HUD timer, score, inventory, menus, text encoding/dialogue rendering, fonts, maps and pause behavior; avoid visual redesigns.
- [ ] GFX-04 [O]: lighting, translucency, layer priority, room effects, weather, fades, HDMA, animated tiles over time and cutscenes.
- [ ] GFX-05 [O]: overworld graphics/palettes and sprite/equipment graphics for all areas and states, audio bank extraction/playback and SFX.
- [ ] GFX-06 [O]: production extraction from supported local ROMs; data-only runtime bundles, separate original/restoration provenance; no ROMs or extracted assets distributed.

## G. Integration and release gates (after initial audit closure)
- [ ] INT-01: explicit AST campaign/profile and versioned data layout in upstream-derived engine; preserve default ALTTP behavior. Resolve SDL build or documented platform dependency. No ROM reads for gameplay code execution, no runtime 65816 fallback in native path.
- [ ] INT-02: real frame dispatcher, continuous independent reference and native runs, one connected dungeon route (input, transition, state, visuals).
- [ ] INT-03: complete Week 1 gameplay slice including overworld, dungeon, boss, scoring, timer and episode completion; not a substitute sandbox.
- [ ] INT-04: all four episodes and carryover; all mandatory progression paths, alternate avatars, timed events, death/save/restart; verify complete routes and targeted corner cases.
- [ ] INT-05: restoration fidelity review against playable reference and original footage, document deviations and unavailable original data; optional mods later, upstream aesthetics retained.
- [ ] INT-06: release packaging, input/audio/platform testing, asset validation, reproducible builds, regression tests for ALTTP and AST, credits/licences/provenance.

## Acceptance policy
A routine is not closed merely because its prefix matches, or because a fixture passed. Record logic classification and provenance, input/state assumptions, complete semantic comparison, data extraction, production implementation, differential tests and trajectory coverage separately. Unknown and unused are distinct: declare unreachable only with explicit evidence scoped to versions and paths; remaining uncertain paths require documented risk/decision. Count unique adjudicated routine bodies/dispatch targets (not labels, raw bytes or repeated fixture cases). A verified standalone component is still an open production checklist item. Do not pursue another isolated gameplay milestone until root/dispatch census and initial subsystem difference mapping are reviewed; exceptions for research instrumentation. This ordering is proposed, not a claim of complete AST differences.

## AST29 — execution-root census follow-up
- [ ] AUD-02a: adjudicate 134 JP callsite correspondences and 134 unresolved JP callsites in `dispatch-correspondence.csv`; projected table lengths are not confirmed.
- [ ] AUD-02b: inspect 71 unmatched raw inline helper-call signatures per ROM; distinguish new code, missed inherited matches and data false positives. Scan expansion banks with mapping-aware logic separately.
- [ ] AUD-02c: verify caller index ranges, labels, aliases and dependencies for the 12 structurally bounded major tables. Added slots in `extra-slots.csv` each need a disposition, including player state 1F (immediate RTS). Do not equate same index or table size with semantic identity.
- [ ] AUD-02d: recover the remaining dispatch forms (indirect DP, split byte tables, stack/RTS, bank changes, data-driven script dispatch). Compare actual JP, later JP/BS and US bodies; review native arrays individually (some US arrays have different bounds).
- [ ] AUD-03a: full-routine matching from resolved roots and bounded table targets; maintain M/X/DBR state, edges, data references, and unresolved indirect jumps. Prioritize 14 additional table slots, then candidates, then unmatched roots.

## AST30 — Local CFG census follow-up
- [ ] AUD-03b [P]: 18,900 address pairs, four hypothetical native M/X modes each. 132 unambiguous JP addresses locally close in all original AST episodes; 84 closed leaf candidates also match US. Review data references, callers, reachability and native equivalents in `reuse-shortlist.csv`. No routine closed on this evidence alone.
- [ ] AUD-03c [P]: resolve opaque call dependencies, return modes, PLP and indirect/inline dispatch. See `call-dependencies.csv`; use actual trace/annotation entry state. Later JP/BS comparison pending.
- [ ] GFX-07 [P]: new NMI modes 19/1A, both fixed 2 KiB DMA transfers, 8-bit entry established by dispatcher SEP. Mode 19 WRAM $7E:C980 -> VRAM word $6C00; mode 1A WRAM mirror $00:1000 -> VRAM word $63A0. Identify producers and verify integrated native timing.
- [ ] DNG-12a [P]: tag 40 threshold-two counter of high-bit flags in $0540..$055E; inspect puzzle semantics, writes and state transitions. Tags 41/42 still require dependency review.
- [ ] PLY-04a [P]: state 1F immediate RTS in all variants; identify caller and meaning.
- [ ] PLY-06a [P]: Y-action 15 inline table pointer relocation across episodes; table matches; full behavior remains open.
- [ ] AUD-05a [P]: 68 restoration version/address pairs flagged by local graph census, review separately from original code. Not exhaustive; call graph and expansion mapping open.


## AST31 checkpoint — bounded memory census
- [ ] AUD-06 [P]: 5,857 entry addresses across nine ROM versions (JP1.0 plus eight AST), 53,926 distinct version/instruction interpretations; 32,596 with a common interpretation in all four entry-width hypotheses from at least one sampled root. Explicit long WRAM bases separated from DP/DBR-relative candidates. Not a complete memory map. US/JP1.2/BS reference coverage, runtime contexts, indirect pointers, save/BS-X protocols remain open.
- [ ] AUD-02 [P]: bank 0A interface dispatcher indexed by $0200; 25 structurally bounded slots at $0A:BC29 (weeks 1–2) or $0A:BC27 (weeks 3–4). Runtime upper bound not established. Audit all caller paths and handlers.
- [ ] GFX-07 [P]: mode 19 and 1A producer paths found in bank 0A; $C595 fill and $CC55 indexed writes to $7E:C980 (weeks 1–2; subtract 2 for weeks 3–4), three mode 1A requests and one mode 19 request. Verify actual register/DP state, transfer timing and full interface rendering.
- [ ] UI-AST31 [P]: establish inventory/interface state machine, table of 25 candidate handlers, state $0200, selected item $0202, and buffer lifetimes. Preserve the original presentation and do not infer identity merely from ALTTP variable names.
- [ ] DNG-tag40 [P]: $0468, $068E, $0690 and $0540 array match ALTTP names for trapdoor state, door animation and manipulable tilemap position; handler uses bit 15 of 16 entries. Physical puzzle semantics still require trace/room evidence.
- [ ] SYS-04/SYS-05 [O]: no complete SRAM or clock layout yet. Expand discovery roots to boot, BS-X and campaign code; verify runtime effective addresses and lifetimes.

## AST32 — campaign clock and score
- [ ] SYS-05a [V]: original clock poll $80:F836, packet validation, countdown, synchronization and mirror-crossing minute increment verified against CPU under mocked MMIO (262,144 cases across original weeks). Full frame scheduling, original modem, restored poll and integrated native clock open.
- [ ] SYS-04a [V]: restored minute-save helper $80:F930 verified 2,048 isolated cases; Week 4 copy of $70:235A to $7E:F35A at threshold distinct. Full save/checksum/carryover, pause hooks and field meanings unresolved.
- [ ] SYS-05b [V]: score pointers $7E:F3F5/F3F8/F3FB/F3FE, episode index $02B2, award helper $8A:EB8E (weeks 3–4 -2), bonus $8A:EBBE (-2). 1,536 add and 3,968 bonus cases across eight variants. Three-byte slots but four-byte arithmetic; retain verified boundary effects. Full item award mapping, HUD, save and progression not integrated.
- [ ] SYS-06a [P]: 92 documented timed-event rows extracted from supplied walkthrough, source order preserved, Week 4 minute 48 before 46 flagged. Link each to actual ROM handler and compare transcripts, restoration changes, state gates and timing; do not use walkthrough as sole executable specification.
- [ ] SYS-04b [O]: original BS-X save layout, restoration SRAM layout and episode migration; investigate bank 0C, $B8:8180 and other restoration hooks. No complete save state validated.

## AST33a — scheduler discovery (restoration audit partial)
- [ ] SYS-06b [P]: bank 0C scheduler roots D63A/E4DE/E7F4/EE75; episode-indexed paired minute tables, 16 slots, state arrays $1E00/$1E20/$1E40. 240 original/restored minute pairs identical; entry signatures match. 81/92 walkthrough rows coincide with a table transition, not proof of handler identity. Resolve slot dispatch, flags, countdowns, caller modes, late triggers and other timed paths; no production implementation or scheduler CPU test yet.
- [ ] AUD-05b [P]: original/restored active scheduler table equality established for 0..59 only; no claim of full routine equivalence. Duplicate signatures in weeks 1/2 include stale candidate data; do not classify as reachable without callers.

## AST33b — paired scheduler dispatch census
- [ ] SYS-06c [P]: all 128 start/tick slot target pairs agree original/restored. Direct JSL signatures at $80:8AAC and $80:8AB9 in all eight ROMs. Minute phase consumes mask bits LSB-first while X descends from 30 to 0; tick phase decrements nonzero $1E20 counters for active $1E40 slots before dispatch. Twelve bounded entry spans identical; full handler bodies and caller reachability not verified. No native integration.

### AST33c scheduler verification
- RE: minute and continuous dispatch semantics verified with intercepted handlers across all eight reference variants; 245760 bounded cases. Individual effects and caller cadence unresolved.
- Implementation: standalone C state specification in scheduler_probe.c; not production code.
- Integration: pending; no upstream changes.
- Verification: pinned 65816 CPU differential passed; AST32 campaign regression passed; continuous gameplay and upstream gameplay regression not run.
- Next: execute individual handlers with explicit external call contracts and compare original/restored side effects; retain restoration provenance.

### AST33d — event leaf handlers and restoration divergence
- RE: 52 variant-specific leaf entry tests (seven families, two absent episode-specific entries); 1,078,272 cases across eight ROMs, all 48 slot words compared, no handler interception. Auxiliary nonzero causes retirement even when countdown is nonzero. Active increment wraps at 16 bits. Other handler effects remain unresolved.
- Restoration: 46/50 adjacent-entry intervals identical; four changed intervals correspond to the same relocated routine. Original reads $12:5412, restoration reads $70:2412; original writes $7E:F2E5, restoration calls $80:F980 instead. Helper semantics pending. Interval equality is not complete CFG equality.
- Implementation: bounded C reference only; production integration and independent gameplay verification pending. Prior campaign and scheduler fixtures reproduced. Next: execute changed handler and its helper, then complex event effects.

### AST33e — slot 2 external selection and restoration RNG
- RE [V, bounded]: slot 2 start handler in all eight variants executes with DBR=$8C; episode mask 0x10<<episode gates one-time selection via $7E:F2DB. Original reads $12:5412, reduces low byte modulo ten, then selects one of five values (equivalent to modulo five + 1 for tested table), shifts left five and ORs into $7E:F2E5. Restoration reads $70:2412 but replaces the final low-byte write with a random selection via $80:F980 and $8D:B9D7; upper byte preserved. RNG reads PPU register pairs under 16-bit accumulator, adds frame byte $1A and seed $0FA1. Mocked high register bytes zero. 262144 cases, 13798400 instructions; all episode indices, external bytes, low beam nibble and gate states. No interception. Initial DBR=$80 assumption failed; corrected to $8C, as required by local table lookup. Physical gameplay meaning (possibly mole location) not proven.
- Implementation: standalone C reference in hook_probe.c; production integration pending. Prior campaign/scheduler/leaf evidence regenerated byte-identically (six CSVs). No full upstream gameplay regression or continuous gameplay. Next: trace consumers of $F2E5 and prove event identity, then remaining complex handlers.

### AST33f — selection consumer tables
- RE [P]: both bank $9F consumers extract selection bits 5–7 and calculate index = 4 * episode word + choice - 1 (episode word = 2 * episode index). Both reference the same mode table and preceding 32-byte location table. 320 observations across eight ROMs, two consumers, four episode indices and five choices; all original/restored pairs agree. First consumer explicitly branches on zero selection; second requires caller/state gating investigation. Actor identity and full execution remain unresolved.
- Implementation/integration: unchanged; no production changes. Verification: static signature and table checks, eight ROM hashes; AST33e CPU regression reproduced byte-identically. Reproduce with `python consumer_audit.py <input-directory>`.

## AST33r — restoration scheduler provenance (parallel branch)
- [ ] AUD-05b [P]: all 183 previously flagged scheduler-region bytes and 41 additional changed bytes in resume helpers/callers have patch-chain provenance (224/224 reproduced). The off-week Week 1 delay regions in restored Weeks 2–4 contain executable resume/reset helpers introduced by upgrade_w2/3/4.ips. Week 1's tested resume wrapper instead originates in subtext_w1.ips. Six bit-13 changes per ROM are attributed to upgrade_wN.ips; behavioral review remains open and may overlap AST33e. No whole-ROM residual is eliminated by this audit.
- [ ] SYS-04c [V]: seven restored resume wrappers and three conditional clock-reset helpers, ten entries total, independently tested with 2,000 direct CPU cases (12,300 instructions). Resume wrappers conditionally restore the 16-bit saved clock and call the original routine (original callee stubbed). Reset helpers in Weeks 2–4 store $7E:F3C8 and, if zero, reset current/saved clock and SRAM to six. The 16-bit cross-boundary write to $7F:FFFF also writes the WRAM mirror $80:0000. Full caller context, original continuation, actual frame trajectory and other Week 1 resume paths remain open.
- [x] Additive branch merged into AST33g; original branch retained in AST33r/.

## AST33g — executable consumer index slices
- RE [V, bounded]: both consumer index slices execute on pinned CPU in 8-bit A/X mode, all 256 selection bytes and four episode indices (second consumer excludes zero selection). 15,360 cases, 229,376 instructions. First zero selection branches away; nonzero choices 1–7 index mode table with episode*8+choice-1. No claim of reachability of choices 6–7 or full actor execution.
- Implementation/integration: standalone fixture only. AST33e regression reproduced byte-identically; full gameplay not tested. Next: execute location comparison and actor-state branches.

### AST33h — Second consumer location gate
- RE: bounded executable verification, all eight ROM variants; mode zero compares $8A, nonzero compares $A0, mismatch clears sprite state $0DD0,X; match reaches activation entry.
- Reference model: location_probe.c; 10,485,760 cases, 218,587,136 instructions, 40,960 matches, 10,444,800 removals. Synthetic episode/choice/location combinations; fixed sprite slot 3. No production integration or independent gameplay verification.
- Next: execute activation body and first consumer flag gates; identify actor dispatch root.


### AST33i — replaced sprite ID 11 and actor initialization
- [ ] ENT-11 [V, bounded]: sprite ID $11 replaces inherited Hinox; verified AST initialization pointer $06:88A1 and active pointer $06:9E47 and their episode-specific JSL targets across all eight variants. First selection consumer, second active-state-0 gate/activation, full prep long entry: 433152 cases, 12650496 instructions; compares WRAM outside stack and return contract. State 7 ($F2DE) takes priority over state 3 ($F2DB); fixed episode area uses $F2D6 to select state 8 or delete. Second gate increments actor state and initializes x±16 bounds. Candidate Mole identity corroborated by historical five-location documentation, pending art/interaction confirmation. Production adaptation, full actor state dispatch, flag writers and rewards, zero selection with active bit, reachability and full native game trajectory remain open. Parent AST33h regression reproduced exactly. Next: state-specific behaviour and flag ownership; do not repeat bounded initialization work.

### AST33j — Actor dispatch and reward request
- [ ] ENT-11b [V, bounded]: nine state table offsets confirmed across eight ROMs; states 1–8 executed via actual long entry against native model, 288768 cases, 11346432 CPU instructions. State 0 covered by AST33i inner entry. State transitions, animation timer/index, movement-boundary selection, episode/area flags, and 39936 score requests verified with intercepted shared services. Full service contracts, actual movement/render/dialogue/reward effects and integrated gameplay remain open. Exact actor identity provisional. No new production code. Full second run timed out; first suite passed.

### AST34 — Broad sprite census
- [ ] ENT-12 [P]: all 243 IDs, 12 lifecycle slots, primary and two secondary dispatch tables mapped across eight AST and two ALTTP versions. Inventory in `sprite-audit/sprite-id-inventory.csv`; 103 priority IDs (at least one local graph difference or property delta); 18 bank 1F reroutes are replacement/modified-code candidates, not proven identities. 124 prep leaf candidates, 60 local differences, 58 open/call-dependent and one null; active 50 differences, 192 open/call-dependent and one null. JP/US regional control baseline included. Actual placement, dynamic spawn reachability, transitive dependencies, actor identity, and production integration remain open.
- [ ] ENT-13 [V, bounded]: eight 243-entry property arrays located through loader operands; all AST variants identical, 69 changed entries across 31 IDs relative to JP/US. Native C property mapping matches US table data. Full reset/property load and separate palette load tested against actual 65816 instructions, 311040 cases (248832 AST, 62208 ALTTP), 14385600 instructions, full WRAM excluding stack and return contract. No intercepted services. Two runs reproduced all ten generated CSVs exactly. Native asset extraction/production integration and downstream behaviour still outstanding.
- [ ] ENT-14 [O]: bank 1F replacement/relocation investigation (IDs 08,0A,0F,10,11,1A,25,36,75,78,B7,CE,D3,E7,E8,E9,EE,F2); verify identities and episode placement before replacing dispatch handlers. ID 11 bounded state model already covered AST33i/j. Other 17 must not be marked as replacements merely on routing.

## AST35 — Multi-version correspondence tooling (additive to AST34)

- [x] Benchmark 16-byte unique entry anchors and two-or-more contextual anchors across JP 1.0/1.2, US, two BS ALTTP variants, and eight AST original/restored versions (first 1 MiB only).
- [x] Preserve intermediate-version paths and refuse conflicting address candidates. AST Week 1: 1,642 contextual consensus addresses, three via bridges alone. These are location candidates, not function equivalence.
- [x] Propagate call-target proposals from independently context-matched parents with at least two distinct caller addresses and reciprocal uniqueness within observed edges. 60 additional candidates per original AST episode; 45 previously unmapped named JP addresses per episode. Four candidate pairs per episode have closed leaf CFGs under all four width hypotheses. Callers can overlap or share tails, so evidence is not fully independent.
- [x] Export candidate names, addresses, 16-byte-window SHA-256 digests and provenance for Ghidra import. Preserve annotation and runtime verification status separately.
- [ ] Install/pin Ghidra, 65816 processor, SNES loader, ghidriff and QBinDiff in a network-enabled environment. Run synthetic loader tests before importing AST.
- [ ] Test the provided Java importer in dry-run mode, with correct mapping and M/X/DBR/DP context. Verify hashes and review before applying labels. Do not force functions at arbitrary labels.
- [ ] Measure external correlators on unseeded or held-out reference addresses, with independent candidate discovery; export and compare call graphs and review disagreements. Evaluate graph matching without leaking reference names/slot correspondences into seeds.
- [ ] Audit data/control-flow dependencies, runtime reachability, dynamic dispatch, code beyond first 1 MiB, and split/merged routines. Continue AST34 sprite placement census independently if external tooling is blocked.

No new production code or runtime gameplay tests; this checkpoint extends the AST34 inventory and does not replace the verified native fixtures.


# AST36 checklist delta

Append these sections to the running backlog in `IMPLEMENTATION-CHECKLIST.md`. Status tags follow the existing convention: [V] bounded verification passed, [P] partial, [O] open.

## AST36 — Ghidra correlation baseline

- [x] AUD-04a toolchain pin: Ghidra 12.2 (build 20261016), Java 25.0.5, `ghidra-65816` v1.0.0 (SHA-256 `0ed7b2…`). The user's existing installation was reused, not replaced; runs use a workspace copy so the installation stays untouched and the extension sits in `Ghidra/Extensions` where its jar is actually classloaded.
- [x] AUD-04b: the supplied SNES loader rejects this whole corpus. `SnesCartridge.detect()` demands a ROM-only cartridge (cart type and SRAM bytes zero) and map mode `0x20`/`0x21`. ALTTP carries type `0x02`/SRAM `0x03`; the BS-X dumps carry `0x80`/`0xFF`/`0x30`. Headers were not repaired. `MapLoRom.java` supplies the LoROM mapping instead, using the checkpoint-wide canonical convention and touching no ROM byte.
- [x] AUD-04c: unseeded recovery measured, not assumed. Vectors-only analysis of JP 1.0 yields 15 functions and 996 instructions of 1 MiB. Indirect dispatch blocks progress; any external correlator run here must be seeded, and seeding imports bias.
- [x] AUD-04d [V, bounded]: all 33,165 digests in AST35's 13 `ghidra-seeds/*.tsv` files recompute exactly from the ROMs. `ImportAstCandidates.java` dry-run on imported JP 1.0 reports 4,573 valid, 0 failed, and applies nothing.
- [ ] AUD-04e [P]: Ghidra function inventories produced for JP 1.0, US and all eight AST variants. JP 1.0: 9,281 functions (8,300 unique canonical), 153,201 instructions, 4,343 of 4,516 `benchmark.csv` reference addresses resolved to function entries (96.2%). AST variants: 2,299–2,363 functions each. Bodies are not yet compared instruction by instruction.
- [ ] AUD-05c [P]: structural cross-check of AST35's consensus correspondences. Body size at the JP routine versus at the claimed target: 76.9–77.0% exact and 82.9–83.0% within ±25% across all eight variants (1,583–1,591 comparable pairs each). Independent JP/US control on same-name jpdasm/usdasm labels: 92.0% exact, 94.7% within ±25% (5,890 pairs). Bridge-only candidates confirm at 33.3% (8 of 24) against 77.0% for direct-path candidates. The 23% that do not confirm are unclassified and must not be read as matcher failures without decoding both bodies.
- [ ] AUD-05d [O]: ghidriff on the JP/US pair with symbols stripped, scored against the same-name control pairs. Not run. This is the first genuinely independent external-correlator measurement available and should precede any AST-side correlator claim.
- [ ] AUD-04f [O]: indirect dispatch resolution so unseeded recovery exceeds the 15-function floor. Without it, every AST-side Ghidra result remains seed-dependent.
- [ ] AUD-05e [O]: classify non-confirming candidates by decoding both function bodies and diffing instruction streams at fixed M/X context. Distinguishes genuine AST edits from mid-routine width artefacts and from misplaced candidates.
- [ ] AUD-07a [O]: emit a routine boundary manifest from the JP 1.0 inventory (entry, end, size, callers) as the addressable unit for the disposition ledger.

No production code changed. No gameplay verification. The eight AST inventories exist but are not evidence of behavioural equivalence.


# AST37 checklist delta
- [V] Audit AST36 canonical inventory for lower-window entries; 212 JP, 100 US, 31 W1, all one byte. Original export dedup may hide collisions; new alias-aware exporter prepared, not yet Ghidra-tested.
- [V] Re-run all 271 W1 body-size mismatches through AST30 local CFG (1084 mode trials); 58 locally closed under at least one hypothesis, including 28/104 of large discrepancies; not semantic equivalence.
- [V] Generate independent AST dispatch seed sets (534 roots per variant, 368 original / 369 restored outside AST35 consensus); generate anonymous direct-call seed sets for JP (2059) and US (2065).
- [P] Independent external correlator benchmark: seed files and procedure prepared, actual Ghidra run pending. Do not assume extent/labels establish identity or semantics.
- [O] Export per-alias instruction/CFG/context metadata, resolve remaining mismatches, validate dynamic dispatch and calling conventions; integrate no new gameplay code in this checkpoint.


# AST38 checklist delta

Append to the running backlog. Tags follow the existing convention: [V] bounded verification, [P] partial, [O] open.

## AST38 — Independent correlation run

- [x] AUD-04g [V]: `ExportRomEntries.java` compiled and executed. It accepts only ROM and alias blocks, rejects Work RAM, low-RAM mirrors and sub-$8000 entries, and keeps one row per alias. JP 2,687 rows / 2,160 canonical, US 2,693 / 2,169, Week 1 1,590 / 1,589.
- [x] AUD-04h [V]: the alias split is real, not cosmetic. 525 JP and 522 US canonical addresses were discovered through both the `$00` mirror and the `$80` payload block; for 109 in each, Ghidra reported a different body extent per alias (e.g. `00551B` 17 vs 66 bytes). Canonical-first export hides these. Adjudication still open.
- [x] AUD-04i: fresh independent projects built with the AST37 seed sets only. No AST35 correspondence entered any independent arm. Both programs carry `ROOT_<address>` labels, so no semantic name was available to the correlator.
- [x] AUD-05f [V, bounded]: Ghidra Version Tracking ran headless as the structural correlator, with the symbol correlator never instantiated. 6,110 match records, 2,063 distinct pairs.
- [x] AUD-05g [V]: scored against the independent same-name JP/US mapping (6,098 pairs, never fed to the correlator). 1,812 pairs had both entries discovered (29.7% coverage). Union precision 80.4%, recall 80.0%; best-per-source precision 95.5%, recall 76.8%; 353 false positives in the union, 65 after ranking; 269 ambiguous sources; 362 abstained pairs; 260 unjudged matches.
- [x] AUD-05h [V]: per-correlator precision measured. Exact function bytes, instructions and mnemonics each produced zero false positives in 2,606 judged matches (precision 100%, recall 32.2 / 55.9 / 55.7%). Duplicate function 77.2%, Function Reference 85.4%, Combined Function and Data Reference 80.1%.
- [ ] AUD-05i [P]: JP vs Week 1 structural correlation with the 534 independent dispatch roots. 86 roots matched (16.1%), 29 of them carried a prior AST35 claim, 4 agreed (13.8%). Consistency with an unverified prior is not accuracy; per-routine adjudication is required.
- [x] AUD-04j [V]: instruction metadata exported for JP (72,006 instructions), US (71,114) and Week 1 (42,045): address, canonical, function entry, mnemonic, length, flow type, call target, up to four data references and M/X context. Body ranges derived. No bytes, no operands.
- [ ] AUD-04k [P]: M/X context remains unknown for 26,954 of 72,006 JP instructions. Seeding at a dispatch target does not establish entry widths, and no per-routine width inference exists yet.
- [ ] AUD-05j [O]: combined-seed arm to quantify how much of the 29.7% coverage gap is seed discovery versus matching. Not run.
- [ ] AUD-05k [O]: adjudicate the 109 JP and 109 US alias extent disagreements before treating any canonical body size as authoritative.
- [ ] AUD-05l [O]: ghidriff, QBinDiff or BSim cross-check. ghidriff was not installable in this sandbox and would re-import unseeded in any case.

No production code changed. No gameplay verification. Correlation strength does not establish semantic equivalence.

## AST39 — VT reconciliation and M/X audit
- [x] AUD-05m [V, static]: all W1 matches deduplicated by canonical address pair. All-correlator destination agreement 236/272, exact-only 126/126; dispatch-only 4/29 correctly scoped. 230 exact pairs; 104 destinations new vs AST35 contextual consensus (103 pairs with neither endpoint mapped). No independent AST truth.
- [x] AUD-05n [V, control]: exact-first mutually unique residual policy, 1351 correct / 1 incorrect among 1352 judged canonical JP/US pairs; 74.56% conditional recall. 432 AST proposals (214 agreements, 211 neither endpoint mapped, 7 conflict), not semantic equivalence. Same control dataset; independent validation pending.
- [x] AUD-05o [P]: 403 alias-specific CFG pair reviews (1612 hypotheses). New exact destinations: 8 leaf, 8 call-dependent closed, 59 difference, 29 open using prioritised categories. Native C/data dependency validation outstanding.
- [x] AUD-04l [P]: compare instruction metadata with reference annotation boundaries; 3313 JP, 3285 US immediate length discrepancies; almost all relevant context missing. 7907 alias-level width hints generated, not applied. W1 lacks independent annotation oracle. New context-aware Ghidra arm, alias adjudication and caller-based M/X inference outstanding.
- [ ] AUD-05p [O]: evaluate on held-out and additional episode/bridge arms, export branch/fallthrough metadata; keep AST35/38 original results immutable.
- [ ] ENT-15 [O]: sprite placement and dynamic spawn reachability census (AST34 follow-up), independently of external tool development.

No production code modified, no runtime tests in AST39. No Ghidra re-execution in this environment; reconciliation and metadata checks executed against supplied outputs and local ROM/reference inputs. All eight generated evidence files (seven CSVs plus input-hashes JSON) reproduced exactly.

## AST41 — Static sprite placement and native loader verification
- [V] ENT-15a: Recover all 144 dungeon placement pointers and all three 80-slot overworld selector branches per original/restored ROM. Default and alternate share a table in Weeks 2–4. 3,072 logical list slots, 1,536 original/restored comparisons (identical payload hashes), bounded terminator checks. Physical record addresses deduplicated per version/region; logical slots may alias. These are table slots, not proved reachable game locations.
- [V] ENT-15b: Cross-reference all 243 sprite IDs against AST34; 140 statically placed, 73 with observed local code/property differences, 30 flagged difference IDs absent from static tables. 15/18 bank-1F actors placed. Unplaced is not unused. Dynamic spawns, special loaders, indirect dispatch and actual gameplay reachability still outstanding.
- [V] ENT-16a: Native model of AST dungeon placement loader ($09:C47A), including changed long pointer load, key-marker records, overlord allocation, sprite death masks, coordinates, subtype and sort flags. 6,912 cases across eight ROMs; no intercepted calls; compare WRAM >= $0200 except coordinate scratch $0FB5/$0FB6.
- [V] ENT-16b: Native model of AST overworld placement loader ($09:C699), 80 logical areas ($00–3F/$80–8F), selector states, coordinate grid, special boulder counter, eight ROM variants. 614,400 cases; no intercepted calls. Includes restored Weeks 1–2 clock-dependent $09:E5F0 hook; retain prior $04DB when screen conditions do not qualify; nonzero episode state skips alternate check but does not bypass weather check.
- [P] ENT-16c: Native C models are research fixtures, not production asset compiler/runtime integration. Shared ROM pointer/record data is input; comparisons verify loading logic, not full game actor lifecycle or independent reconstruction of map assets. Direct page, stack, register values beyond asserted return contract, malformed records and noncanonical area IDs excluded.
- [O] ENT-15c: Recover dynamic spawn sites/IDs and closure through parent actors, overlords, event handlers and other producers. Compare reachable candidates with 30 unplaced difference IDs and bank-1F unplaced IDs 10/E8/EE. Do not prune until evidence supports it.
- [O] ENT-16d: Verify overworld proximity activation, special records/overlord dispatch and full native placement-to-live-actor initialization/behaviour. Wire verified loaders/property tables into production asset pipeline and preserve ALTTP regression path.

## AST42 — Dynamic allocation and spawn dependency audit

- [x] Native allocator/limited entry fixture: 396,576 cases across 8 variants, including allocation failure; production integration pending.
- [x] Static direct allocator-call census: 87 literal candidate IDs, 42 with annotated JP context; 23 of those absent from all placement lists. These are candidate dependencies, not proved reachable.
- [x] W1 sprite 0F state 2 -> sprite 10 helper: static path established, 3,840 successful helper cases verified across original/restored W1. Full caller execution, free-slot precondition, actor identity and rendering pending.
- [ ] Recover owner/dispatch paths for remaining callsites and dynamic arguments, indirect calls, other allocators and manual sprite writes. Account for episode-specific bank-1F replacements before pruning IDs.
- [ ] Integrate AST property initialization, placements and allocator into native production sprite lifecycle; independent frame-level regression and gameplay tests.

## AST45 — First engine integration patch
- [V] ENT-16c/ENT-16a/b: patched pinned snesrev sprite.c/h and sprite_main.c (plus configuration include). AST-specific property and placement data are explicitly selected, copied and checked at configuration; default ALTTP tables preserved. Actual native functions, not reimplementations of their bodies, exercised. 6,912 dungeon and 614,400 overworld cases; 248,832 AST property/palette cases and 31,104 US controls; 396,576 allocation cases; 1,152 combined placement/property cases with 1,528 actors. 1,298,976 cases total, 172,852,172 CPU instructions.
- [V] ENT-16e: compose restored room constructor, graphics preparation, collision table, native placement and property initialization in 48 selected entrance/avatar cases, all four episodes, 290 actor occurrences, 51,666 reference sprite instructions; unchanged geometry/collision/VRAM hashes during sprite stage. Reference checks start from same constructed room snapshot; not independent complete room/game trajectories. Earlier isolated restoration draw-hook extraction retained. No sprite-specific prep or active behaviour.
- [P] ENT-16d: production-oriented patch compiles, but explicit configuration is invoked only by integration fixture. No complete startup/assets/UI route or desktop build; SDL2 dev dependency absent. Overworld proximity activation, room history/reset/cache, state 8-to-9 dispatch, sprite-specific graphics/palettes, enemy/NPC behaviour, frame order, save/transition lifetime and independent continuous traces remain open.
- [O] ENT-17: validate state-8 dispatch and a restricted inherited actor allowlist by actual CPU comparison; fail explicitly on unresolved/repurposed prep/active paths. Do not mark locally matching CFG as sufficient. Then add first continuous native populated dungeon trajectory.
- [O] AUD-05p: AST40/43 Ghidra-Rare review maintained in separate archive. Await AST44 external-tool closure, not a dependency of this native integration.

## AST46 — Guarded state-8 actor initialization
- [x] Native AST state-8 prep dispatch, 55 allowlisted statically placed IDs; real reference dispatch and prep across eight variants, 112,640 synthetic cases.
- [x] All 1,152 room/version placements composed with approved prep; 418 activated, 1,110 left unsupported, 44 populated room/version combinations fully prep-supported.
- [x] Fail closed on unsupported initializers and all active AST dispatch (until independently approved); default ALTTP path unchanged.
- [ ] Verify actual per-frame scheduler and active handlers, shared movement/collision/OAM, starting with rooms entirely covered by approved prep.
- [ ] Expand prep coverage, including RNG, spawn and AST replacement handlers; connect startup and continuous gameplay.

## AST47 — Native shared runtime
- [x] Actual native XY/Z movement, coordinate caching, pursuit velocity, OAM reset/allocation validated against real reference code in eight variants. Replace signed negative shifts in sprite movement with multiplication.
- [x] Persistent synthetic movement/pursuit/OAM composition across 7,680 ticks of a 16-actor fixture; 122,880 actor-tick comparisons. Not active handlers or full game frames.
- [ ] Verify common lifecycle timers including pause and damage paths; AST timer dialogue immediate differs from ALTTP.
- [x] Sprite hitbox setup (all 32 shape indices), normal player hitbox setup and ordinary overlap matched in eight variants: 557,056 checks.
- [P] Raw overlap versus snesrev sentinel rejection: 6,256 differences in 262,144 synthetic sentinel cases, native rejects both x-high sentinels while ROM can report overlap. Resolve actual caller boundaries before selecting AST collision contract.
- [ ] Tile collision, actual enemy handler execution, OAM drawing, damage, frame scheduling and desktop startup remain open.

## AST48 — Shared timer and dungeon tile-collision integration
- [V, bounded] Actual native Sprite_TimersAndOam at $86:840C and OAM reset: all 256 hit timer values, 16 slots and 16 synthetic contexts in eight variants (524,288 comparisons). Includes nonlethal damage and type-$7A dialogue path. AST-specific message $04AB selected only in configured AST mode, default $0140 unchanged.
- [V, bounded] Actual native Sprite_CheckTileCollision2 at $86:D5ED: 524,288 single-probe checks across all 256 tile attribute values, plus 294,912 layered checks with directional movement and 18 selected tile values. All 2,048 slope pixel/orientation checks matched reference. Synthetic uniform indoor floors; no overworld or damaging special branches verified.
- [V] 1,345,536 total comparisons, 242,486,784 reference instructions per sweep, eight variants each run twice from freshly extracted pinned source plus four patches. No reference intercepts; unreachable native dependencies use explicit abort stubs.
- [P] Remaining recoil/death, full dialogue, mixed tile grids and boundary behavior, overworld tiles, active actor dispatch, actual scheduler, rendering and full desktop integration outstanding. No new ALTTP runtime control; AST-specific patch preserves default branch by construction.

## AST49 — First active actor handlers
- [V, bounded] Actual native gated active dispatcher for Mini Helmasaur $13 and Popo $4E/$4F; AST palette bits $0C correction for Mini Helmasaur. 340,224 successful comparisons including 105,472 persistent actor ticks and 24,576 contact requests; eight variants twice, 171,157,144 counted reference instructions. Real reference indexed dispatch and OAM/timer routines.
- [P] Fail closed on unsupported active paths, 11,312 rejection checks; Popo RNG transition deliberately excluded, AST hardware-counter RNG at $8D:B9D7 differs from native ALTTP.
- [P] OAM writes verified, not pixels; ordinary contact damage request/recoil verified, not health consumption, sword damage or death. No outer scheduler or desktop startup.
- [ ] Establish AST RNG input/carry contract and native integration, then sword damage, full actor lifecycle and continuous loaded room frames.

## AST50 — AST RNG / active random-walk progression

- [x] Identify common RNG entry $8D:B9D7 in all eight AST versions; preserve two sequential ADCs and input/output carry in native A8 binary context.
- [x] Add explicit per-draw counter provider to AST sprite configuration; preserve ALTTP RNG and clear provider when configuration resets.
- [x] Route Popo $4E/$4F through recovered RNG, with first call C=1, returned C included in movement delay, second call C=0. Fix signed direction velocity shifts. Permit transition only with provider.
- [x] Verify 1,048,576 standalone RNG cases plus 540,672 active-handler comparisons; 262,144 persistent Popo ticks with supplied tracking camera. Eight variants, fresh pinned source, all six patches, repeated identical output.
- [ ] Investigate fixed-camera out-of-view discrepancy at $7E:0FA9 (W1 slot1 tick358; CPU $99 vs native $B1). Original $86:D560 X-out-of-bounds branch appears to skip DP $04/$05 initialization. No claim of verified offscreen behavior.
- [ ] Choose production counter source and replay semantics; audit remaining GetRandomNumber callers and their carry contracts (no global substitution yet).
- [ ] Sword hitboxes, damage, lifecycle death, drops, actual frame loop and desktop integration remain open.

## AST51 — Native sword damage and ordinary death transition
- [V, bounded] Actual damage asset loader `$82:F2C8` and AST-mode native startup asset route: 8 reference comparisons. 1728 packed bytes, preserve remaining 320 scratch bytes, expand 4096 entries. 29 defined subclass changes across 21 sprite IDs vs US; all eight AST variants identical.
- [V, bounded] Native action hitbox, sword class selection, actual collision/damage request, ordinary health application and class-zero alternate row: 491,520 comparisons. AST-specific `$0CF3` reset and `$1E16` running-hit death flag preservation integrated.
- [V, bounded] Active dispatcher normal slash gate for Mini Helmasaur and both Popo IDs. 41,472 persistent combat tick comparisons, 4,608 queued-hit trajectories, 2,048 transitions to state 6. All 533,000 comparisons pass, 82,947,016 reference instructions, all eight ROM variants twice, pinned source plus seven patches.
- [ ] Death-state handler, persistent death flag and item-drop selection/collection; score integration; broader attack states; normal frame scheduler and desktop startup. Earlier offscreen OAM discrepancy not addressed.

## AST52 — Architectural correction: upstream differential runner

- [x] Relocate existing reference frame boundary addresses into ROM profiles, retain original US ALTTP ROM patch path.
- [x] Explicit restored AST reference initialization, 4 MiB LoROM and 16 KiB SRAM; reject AST on legacy US patch entry point.
- [x] Execute restored reset and sound upload using upstream CPU/APU/DMA, including restoration input-polling VBlank boundaries.
- [x] Repeatable 600-step restored reference input traces for all four episodes; 144 main/NMI returns per episode. US ALTTP trace equals upstream for 600 idle frames.
- [ ] Relocate individual US comparison patches/hooks only where needed by AST, verify expected preimages; none applied to AST in AST52.
- [ ] Adapt native SRAM allocation, snapshot/normalization/sync and replay; establish AST native initialization in existing asset/startup paths. Native comparison deliberately not registered for AST yet.
- [ ] Resolve actual first native/reference mismatch through existing frame comparator; use earlier per-routine fixtures as targeted diagnostic tools, not prerequisites to enable ordinary shared ALTTP code.
- [ ] Handle IRQ/HDMA, PPU counter and hardware timing fidelity, original broadcast hardware/PSRAM, visual output, desktop startup; no claim of completed gameplay.
- [ ] Reconcile temporary AST45–51 sprite whitelists with real integrated dispatch; do not add new blanket whitelists or redundant inherited subsystem sweeps.

## AST53 — existing frame comparison and first intro delta
- [x] Integration: native 16 KiB AST SRAM allocation; explicit game mode; shared asset pack installation; named saved-coordinate byte relocation; attach existing comparator to explicit post-reset reference boundary; raw five-region mismatch reports with no ALTTP masks. Legacy save format deliberately unavailable in AST.
- [x] First native frame independently executed against all four restored ROMs; initial W1 mismatch 541 WRAM/446 VRAM/34 CGRAM/17 OAM bytes reduced by actual intro and seeded startup changes to 14/1/0/0, SRAM equal. This is a divergence diagnostic, not parity or native boot. Each result and five-region sentinel repeated. ALTTP native intro 120 frames and existing comparator callback 10 frames equal to pristine upstream traces.
- [ ] Port actual clock/display update and NMI upload differences revealed by the first frame. Resolve scratch/stack policy by evidence, not broad masking. Port subsequent AST startup phases and integrate actual native reset. Extract AST-specific assets through normal pack pipeline and adapt save/replay state. No complete native AST boot or desktop build yet.

## AST54 — Actual first-frame divergence resolution
- [x] Integrate AST hour/minute display and periodic updates into existing native main loop; source $80:8A55. Extract schedule pointer tables from episode-specific dispatcher (AST33) into native config. Ordinary inactive/retirement paths only; active event callbacks, special expiry callbacks remain unimplemented.
- [x] Integrate normal restored no-modem countdown tick into native NMI path ($80:F836, $B8:8180). Minute rollover, save, overlay callbacks and original modem input remain unimplemented.
- [x] Fix intro clear loop: full 4 KiB blocks preserve offset 0 word; last partial block clears offset 0 through 0xFCF. All four restored first-frame comparisons now have zero SRAM/VRAM/CGRAM/OAM differences; WRAM differs at seven exact scratch/stack offsets only. Strict comparator reports divergence. Optional tightly scoped intro scratch-only status preserves raw counts and permits advancing to next reference polling boundary, no state copying. Clock-field sentinel rejected.
- [x] Fresh upstream baseline 120 native frames, 10 differential frames byte-identical traces. AST repeated runs equal. Not native boot or continuous gameplay.
- [ ] Next real blocker: module 00/01, subsubmodule 02, restored reference enters NMI-disabled $A8:811A screen at frame 2. Native stays at frame 1. Determine restoration-only policy and integrate text index generation plus resumable startup screen logic into existing runtime, rather than calling ALTTP intro submodule 1. Normal AST asset pipeline and startup still incomplete.

### AST55 — Original intro text-index / presentation split
- [x] Native existing text initializer supports AST cumulative directory (513 words, all four restored comparisons); original/restored routine and directory fingerprints agree across eight variants.
- [x] Existing differential framework compares actual second-frame pre-presentation boundary; 9 raw WRAM scratch/stack differences, all four other regions equal. Distinct partial-frame status; no new masks.
- [x] Explicit reference-only continuation through restoration presentation to normal wait and fresh attach, 402 steps on supplied input sequence, all four episodes; not native execution.
- [ ] Native post-presentation item graphics preparation; graphics asset extraction and actual intro/module routing. Standalone native reset, presentation policy, desktop and gameplay remain open. Do not confuse fresh reference seeds with continuous native execution.

### AST56 — Sparse glyph graphics and post-presentation comparison
- [x] Correct AST55 directory identity: sparse glyph graphic payload offsets, not dialogue message addresses. Original/restored packed data and decoder provenance 8/8.
- [x] Native intro subsubmodule 02 decodes 512 records into 1024 tiles. Compare complete 16 KiB output and both scratch buffers through existing frame comparator.
- [x] Execute first native post-presentation full frame from explicit AST55 reference seed; seven direct-page scratch differences, no SRAM/VRAM/CGRAM/OAM differences. Strict comparator remains divergent; no new masks.
- [ ] Determine scratch liveness, advance subsubmodule 03, integrate production asset extraction and native startup. Dialogue stream decoding and playable campaign remain open.

### AST57 — Existing native item graphics loader
- [x] Intro 00/01/03 reuses native LoadItemGFXIntoWRAM4BPPBuffer; configure seven ROM-backed packs using relocated tables, validate compressed stream lengths/backreferences, retain native decompressor/conversion.
- [x] Original/restored provenance 56 records: 27/28 corresponding decoded pack hashes match, W4 sprite 84 restoration-specific change; W1 blank BG5 preserved.
- [x] Opt-in exact seven-offset glyph scratch allowance at 00/01/03, all seven overwritten before reference read in next frame (bus audit); no reseed between post-presentation frames. Four restored variants advance through 04, raw differences 17/18/18/18 only in direct-page scratch; other four memory regions exact. Strict default unchanged.
- [x] Fresh cumulative build, US 120 native and 10 differential frames equal pristine; all five AST stages repeated in same fresh binary, asset audit repeated.
- [ ] Continue subsubmodule 04; actual independent native boot, whole asset pipeline, original broadcast hardware, presentation gap, save/replay and desktop/gameplay remain open. Do not equate the reference-only presentation seed with native boot.

### AST58 — Native follower graphics
- [x] Reference dispatch $8C:CE12 -> $8E:84A3; reuse LoadFollowerGraphics for intro 00/01/04, follower indicator 0; configure sprite packs 102/101 from relocated tables.
- [x] Exact item-scratch allowance scoped to 00/01/04; actual differing bytes audited for no read-before-write during follower frame, including untouched scratch. Strict default unchanged. No reattach between three post-presentation frames.
- [x] All four restored episodes reach 00/01/05; 17 raw WRAM scratch differences per episode and no SRAM/VRAM/CGRAM/OAM differences. All five stages repeated, US 120 native/10 differential frames match saved pristine-matched AST57 control. Fresh upstream rebuild interrupted; prior verified controls retained.
- [ ] Follow 00/01/05, no new masks without evidence. Independent native boot, presentation, original ROM startup, production assets, desktop and gameplay remain open.

### AST59 — Native tilemap clear / intro submodule 02 entry
- [x] Reuse `EraseTileMaps_normal()` and port AST-specific post-clear register and WRAM setup. Verify routine digest in 8/8 original/restored variants and OBSEL object bases/size in all four restored execution traces.
- [x] At 00/01/05 audit exact 17 differing scratch bytes; no read before write in next frame. Narrow allowance, strict default unchanged, new clock corruption sentinel rejected. Four consecutive post-presentation native frames reach 00/02/06. 13 raw WRAM differences, all other regions exact; final boundary remains detached.
- [x] Compile updated native binary, all six AST scenarios repeated for all four episodes; US native 120/differential 10 frames match pristine executable retained from previous checkpoint. Full fresh runner updated but not rerun here.
- [ ] Port actual submodule 02 startup routine (not ALTTP Triforce animation); audit next-frame scratch liveness. Reference-only presentation, native reset, production asset pipeline, original broadcasts and desktop/gameplay still pending.

### AST60 — Intro 02 damage initialization prefix
- [x] Reuse existing AST-aware `DecompressEnemyDamageSubclasses`, port preceding clear/register operations; verify normalized routine/loader provenance for eight ROMs. Original $12:5416 versus restored $70:2416 first read.
- [x] Bus audit at 00/02/06, narrow opt-in scratch allowance and SRAM corruption sentinel; no reseed. 4 full post-presentation frames plus prefix of fifth; raw 24/25/25/25 WRAM scratch/stack differences, zero other memory regions. Explicit detached partial-frame boundary.
- [x] All seven scenarios repeated for all four restored episodes; US native/differential traces match saved pristine traces. Full fresh runner not rerun.
- [ ] Implement SRAM-dependent remainder, audit original versus restoration mapping and next presentation; do not treat partial boundary as completed frame or reseed there.

### AST61 — Save initialization
- [x] Native signature, age, episode/identity selection, ROM-derived defaults, backup/carry-over and restored minute hooks integrated in intro 02. No additional reference seed. 20 save fixtures, four restored episodes; exact SRAM, save mirror and graphics memory. 24 earlier scenario runs passed, ALTTP 120/10 trace parity against retained pristine baseline.
- [ ] Presentation at $A4:8000, post-presentation finalization, actual save file persistence and original hardware runtime. Partial fifth frame only; original native boot still blocked. Full clean runner not rerun.

### AST62 — Restoration save-screen setup
- [x] Native PPU register and ROM-backed tile/map/palette uploads; score/time display computation, carry-over marker, Week 4-specific field resets. No additional reference seed; stop at $A4:8371 before display polling.
- [x] Six save fixtures per restored episode, plus 24 previous scenario executions; exact SRAM and graphics memory; 23–31 raw scratch/stack WRAM differences. Active BG1/2 registers match; inactive BG3 tile-base mismatch retained and documented. ALTTP 120/10 trace parity against retained verified baseline.
- [ ] Continue native presentation fade/input or original-flow alternative; do not count partial fifth frame as complete. Original broadcast runtime, independent boot, actual save persistence, full fresh runner, visual/audio validation and gameplay remain open.

### AST63 — Original broadcast finalization and save commit
- [x] Identify original marker call and retained but bypassed restoration body; verify 8 ROMs and 27 per-episode changed bytes (entry jump and memory operands), shared identity/character/threshold data and inventory helper.
- [x] Native normal original continuation through final RTL boundary: identity, avatar, inventory normalization, per-room state, 0x500-byte save commit, 12 KiB wrapping checksum, time-dependent stage, module 01 assignment. Extract data from original and restored ROMs independently. Test-only original persistent windows mapping, no reference copying or native emulator dependency.
- [x] 448 detached original comparisons across both configuration sources; exact persistent memory and non-scratch WRAM; 16–19 raw scratch/stack bytes differ. Reject out-of-range identities/avatars and wrong week. Eight restored cold/carry smoke runs and retained pristine-matched US 120/10 traces passed. Existing AST62 full results retained. Updated clean runner not run end-to-end.
- [ ] Native original boot/configuration, initial identity provisioning and actual integration into module dispatcher; compare caller return/NMI and subsequent module 01 frame, audit scratch liveness. Restore-specific presentation remains separate. Debug branch, actual save files, full original hardware, graphics/audio and playable campaign remain open.

### AST64 — Original intro dispatcher integration
- [x] Original ROM campaign configuration (all four originals), using the existing AST sprite and item graphics extractors.
- [x] Separate restoration-only minute overrides and screen assets from original profile.
- [x] Connect original finalization to Module00_Intro submodule 02.
- [x] 224 combined original reference routine comparisons, zero non-scratch WRAM and persistent/PPU memory differences.
- [x] Eight restored smoke and retained ALTTP control regression traces.
- [ ] Original boot and initial presentation; actual caller return, NMI and module 01 frame. No new reference bridge.

## AST65 — Original world load prefix
- [x] Audit original main routing table (24 entries vs upstream 28; later correspondence candidates).
- [x] Reuse shared file-load start, graphics, player initialization and follower graphics with original tables/pack extraction.
- [x] 224 detached combined intro/world prefix cases to $82:81E2, exact non-scratch WRAM and SRAM/VRAM/CGRAM/OAM; equipment independently assigned, zero armor only; DMA drained in probe.
- [x] 8 restored smoke and US native/differential traces unchanged; 21st cumulative patch reverse/whitespace checks.
- [ ] Finish module 01 branches and HUD; reconcile module identity representation and all uses; enable correct dispatcher only once complete. Current original module 01 whole-frame routing explicitly aborts.
- [ ] Real reset/frame/NMI, world asset pack, nonzero armor and disk saves; clean runner end-to-end.

## AST66 — Original module identity and routing decision
- [x] Preserve original wire layout at $10/$010C; central canonical encode/decode, constant semantic reads/writes audited. Explicitly exclude no-op $10 and unresolved $15–17; protect every unported original dispatch slot. Preserve raw submodule and packed field uses. Structural mappings are not handler parity.
- [x] Original-specific text-interface guard at $9D:F762; 288 original + 84 ALTTP exact-WRAM tests and exhaustive byte-domain codec/roundtrip tests.
- [x] Port original world-load route preparation $82:81E2 to first HUD call; 576 detached tests across all original weeks, all nonstack WRAM exact; temporary entrance path explicitly preserves caller's previous $F3CA value. ROM-derived HUD call targets captured.
- [x] Reexecute prior original detached tests, all 96 restored runs, and fresh pristine ALTTP 120/10 controls; unchanged expected comparisons. Updated runner constituents tested separately, not a monolithic invocation.
- [ ] Complete HUD calls and dungeon/overworld continuation; restore temporary entrance at correct return; resolve remaining module IDs, saved-field layout and actual assets. Full original module 01 remains disabled. No claim of native boot or full gameplay.

## AST67 — Original HUD and world-route continuation
- [x] Original HUD search, equipped item update and rebuild reuse existing entry points; ROM-sourced tilemap, icons, glyphs and magic table; retain raw original inventory offsets. 3328 detached comparisons, all non-scratch WRAM exact.
- [x] Port overworld route through final RTL boundary $82:820C; dungeon route through first dungeon helper call $82:8285. 224 chained intro/world/HUD tests exact non-scratch WRAM and SRAM/VRAM/CGRAM/OAM. Temporary entrance restoration still pending.
- [x] Rerun previous original routine comparisons and eight restored smoke scenarios, ALTTP 120/10 traces equal retained AST66 pristine controls. All 23 cumulative patches apply cleanly; fix runner argument. Full clean runner not executed.
- [ ] Original NMI HUD upload, dungeon helper CF15 and remainder, caller return and actual module01 dispatcher, module02/04 execution. Resolve save layout for live gameplay; no independent boot/full-frame claim.

## AST68 — Original dungeon entrance and HUD DMA
- [x] Original HUD DMA block $80:8D29–8D49, 398 bytes C780; upstream 330 bytes C700, correct VRAM wrap. 160 reference block cases plus production NMI call with unrelated transfers disabled.
- [x] Share overworld entrance backup; 320 original/upstream reference prologue cases, zero non-stack WRAM differences.
- [x] Original Dungeon_LoadEntrance through $82:D1DF: 93 regular + four episode starts, relocated object tables, 4464 comparisons with zero non-stack WRAM differences.
- [x] Chained 224 intro/world/entrance cases: 140 dungeon cases reach $82:829F before room draw, 84 overworld cases reach $82:820C. Exact non-scratch WRAM and SRAM/VRAM/CGRAM/OAM. Independent legal fixtures, zero armor.
- [x] Eight restored smoke traces and retained ALTTP controls unchanged; 24 cumulative patches apply on full clean pinned archive, six changed source files identical. Runner updated, not executed end-to-end.
- [ ] Port $82:C1B9 and remaining dungeon load calls, restore temporary entrance at correct return, actual full original frame/NMI and module02/04. Original asset pack and boot still pending.

## AST69 original room headers / floor data
- [x] Original room directories and palette relocation; all 144 slots per episode.
- [x] Shared header and reset prefix differential tests (6912 each).
- [x] Explicit supplemental floor data configuration from pinned 2 MiB reconstructed images; 576 floor comparisons with original code and test-only PSRAM mapping.
- [x] Chained world initialization to $81:8813 (140 dungeon and 84 overworld cases).
- [ ] Original room object decoding, block/torch drawing, tilemap upload, full world dispatch and independent boot. Supplemental data provenance is reconstructed, not independently authenticated broadcast PSRAM.

## AST70 original room construction
- [x] Original two special object lists; all 25 type dispatches, 18 corpus types. 2304 prefix + 1600 synthetic isolated cases.
- [x] All 576 standard streams are doors-only; shared door renderer with verified +8 offset and original N/S shutter behavior. 2304 door prefix cases.
- [x] Episode block/torch bounds and shared drawing; 2304 complete inner room routine comparisons to $81:88C5 (before RTL).
- [x] Chained 224 original intro/world tests, 140 reach full inner room boundary, 84 overworld return boundary. Eight restored smoke and retained ALTTP frame traces unchanged.
- [ ] Outer room draw, graphics/attributes, VRAM upload, remaining world dispatch, independent native startup and real gameplay. Supplemental assets reconstructed; no complete host integration. Full clean runner not rerun end-to-end.

## AST71 original room upload and collision
- [x] Reuse entire outer Dungeon_LoadAndDrawRoom; chained upload-only comparison at $82:82A2.
- [x] Extract 22 custom attribute entries and original animation theme table/four BG packs; reuse native animation decoder.
- [x] Original $41/$42 chest attribute guard; 2304 isolated original outer/attribute/collision cases, exact non-scratch WRAM and VRAM/CGRAM/OAM.
- [x] 224 chained original intro-to-collision cases, 140 dungeon through $82:82B6; 84 overworld return boundary. Final ALTTP 120/10 and 8 restored smoke scenarios unchanged.
- [ ] Remaining tilesets/palettes, world finalization and temporary entrance restore, full original dispatcher and independent boot. No visual render, full NMI or dynamic collision verification yet. Full runner not executed end-to-end.

## AST72 original world-load dispatcher / gameplay selection
- [x] Original graphics selectors, tilesets and palette initialization. Shared decompression and palette writers.
- [x] Original visit flags, lighting, player/follower history initialization and actor placement.
- [x] Native module 01 dispatcher returns in 224 chained fixtures (140 dungeon, 84 overworld); original reference stopped before top-level RTL. Exact non-scratch WRAM and other compared memory regions.
- [x] Final candidate ALTTP 120/10 frames and eight restored smoke scenarios unchanged; all 28 patches apply cleanly.
- [ ] First actual gameplay frame, full NMI, SPC transfer, nonzero armor, Week 4 blanket, dynamic follower, independent boot and rendering. No full clean runner rerun.

## AST73 original landing wipe
- [x] Original HDMA descriptor, live table and 224-line construction/copy/reset; 200 isolated opening sequences, 3,600 step comparisons.
- [x] Original $CE actor initialization; 2,048 routine comparisons. Active handler remains pending.
- [x] 140 chained landing-wipe prefix tests through $82:883A; two additional direct-page scratch bytes separately reported.
- [ ] $16 initializer/active fall-through, remaining sprite and player/HUD calls, complete module return, NMI and input. Keep guarded.

## AST74 original dungeon/sprite frame preparation
- [x] Shared dungeon pre-sprite path through $82:88C9, 140 chained cases.
- [x] Shared sprite preparation through $86:83B4, 49 no-follower/no-bee cases; original blanket graphics corrected.
- [x] Original actor $16 initializer prefix through $85:E3A0, 2048 cases; not yet allowed through active fall-through.
- [x] ALTTP 120/10 frame regressions and 8 restoration smoke scenarios identical; all 30 patches cleanly apply.
- [ ] 84 nonzero follower fixtures and 7 Week 1 bee-hook fixtures not verified at sprite loop. $16/$CE active, remaining frame, NMI, input and full clean runner remain pending.

## AST75 original elder and sprite-frame return
- [x] Elder drawing (all 12 animation pairs), 6144 isolated comparisons.
- [x] 12 bounded elder active/dialogue states, 16384 comparisons; original-only fall-through and active dispatch connected.
- [x] Original $73 initializer, 2048 comparisons.
- [x] 49 eligible chained starting-room tests complete native Sprite_Main; reference at $86:83E0.
- [x] ALTTP 120/10 and eight restoration smoke traces unchanged; 31 patches cleanly apply.
- [ ] Remaining elder states, $CE/$73 active, 91 excluded follower/bee fixtures, player OAM/HUD tail, full-frame dispatch and NMI, continuous input, independent boot, pixel rendering, clean runner end-to-end.

## AST76 original dungeon module return
- [x] Live HUD refill, score, heart animation and floor indicator: 6144 isolated comparisons.
- [x] Player OAM and actual dungeon dispatcher return: 49 + 49 chained comparisons, no new comparison exclusions.
- [x] Original module 03/0F/00 initial landing call enabled; other paths guarded.
- [x] 3328 HUD regression comparisons, ALTTP 120/10, 8 restoration smoke traces; 32 patches apply cleanly.
- [ ] NMI_PrepareSprites, full NMI, consecutive module calls, elder/other active states, dynamic follower/bee, original reset, actual player control, pixel rendering and complete clean runner.

## AST77 logical gameplay frame
- [x] Both avatar graphics banks and shared NMI preparation + DMA: 4848 isolated comparisons.
- [x] 49 each chained sprite prep, NMI graphics, RTI and logical frame comparisons.
- [x] ALTTP and restored traces unchanged; patch 33 applies to clean AST76 cumulative source.
- [ ] Consecutive gameplay frames, active actors, player movement, actual timing/PPU/pixel/audio parity, reset, complete clean runner.

## AST78 opening and bounded native movement
- [x] All 49 original opening sequences, 18 consecutive logical frames each, 882 comparisons.
- [x] $CE state 0 and $73 state 9, 8192 isolated cases; elder states 12/13, 8192 isolated cases.
- [x] 28 awake-player sequences in Weeks 2–4, 40 frames each; 616 normal gameplay frames and verified right/down/left coordinate changes.
- [x] ALTTP 120/10 trace rows and 8 restored smoke scenarios unchanged; all 34 patches applied cleanly.
- [ ] Original sleep/wake countdown, Week 1 bee hook, remaining active actors and dialogue, combat, menus, room transitions, independent reset, host, physical timing/pixels/audio and full cumulative runner.

## AST79 scripted wake-up
- [x] 21 wake-up sequences (3052 frames), 21 dialogue preparation comparisons.
- [ ] Japanese text rendering and dismissal, Week 1 awake bee hook, room exits, independent boot and full runner.

## AST80 original dialogue
- [x] 365 messages, directory sentinel, all four original ROMs; 5840 buffer and 5840 initialization comparisons.
- [x] 704 window cases, 16384 glyph cases.
- [x] 21 scripted first conversations dismiss, 5726 logical frames, module 03/00 restored.
- [x] Final ALTTP 120/10, restored 8, movement 1120 and opening 882 frames.
- [ ] Elder post-dialogue state and return to actual player control, additional dialogue commands, room exits, reset/host, pixel/audio and full runner.

## AST81 post-dialogue and natural movement
- [x] 21 wake/dialogue/free-control chains, 10612 frames, 462 directional-input frames.
- [x] 256 NMI channel and text-length cases.
- [x] Incremental patch 37 reproduces tested source.
- [ ] Full compatibility regression sweep, room exits, remaining actors and messages, reset/host, physical timing/pixels/audio, full runner.
- [x] Final ALTTP 120/10 and restored eight smoke traces match retained controls.

## AST82 — Natural indoor exits / outdoor destination prefix
- [V] 28 natural exits, 13,723 logical frames, all four episodes; 18-frame closing spotlight; module 04 reached.
- [V] 31 regular exit entries × 8 fixtures × 4 episodes; 304 ALTTP light-world controls; 28 chained outdoor property prefixes through $82:83C3.
- [P] Overworld loader: original 47-entry exit table, three screen sizes; 16 cached/special exits, palettes, maps, sprites, overlays and full overworld dispatch pending.

## AST83 — Outdoor property initialization
- [V] 28 chained outdoor graphics, palette, actor and final property prefixes through $82:852B; 13,723 exit frame regressions.
- [V] ALTTP 120/10 and eight restored traces match retained controls.
- [P] SPC handling, outdoor maps, complete outdoor frame and host boot pending.
