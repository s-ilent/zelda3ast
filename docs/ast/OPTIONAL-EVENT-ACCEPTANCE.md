# Scheduled optional gameplay acceptance

A two-tablet episode clear does not establish optional-event coverage. The
original clock/scheduler and original gameplay consumers both need acceptance.
Do not hardcode a restored schedule, inject a latch as the sole test of a
scheduled effect, or require every mutually exclusive encounter in one replay.
Use ordinary controller replays where possible; label accelerated minute-edge,
synthetic hardware and actor fixtures separately from full gameplay frames.

The existing `run_event_scheduler_compare.py` executes the original activation
and update handlers over all episode/minute selections, including a complete
60-minute synthetic scheduler trace per original. It deliberately does not
advance general gameplay consumers in that trace. Keep that evidence separate
from the following consumer inventory (bit numbers are scheduler-mask bits;
consumer identities may vary by episode). This is a source audit, not a claim
that every entry has a complete consumer regression.

| Bit | Observed original/native consumer or pending audit | Owner / remaining acceptance |
| --- | --- | --- |
| 0 | Arrow consumption waiver and HUD | B: fire, collect and expire; audit episode-specific alternatives |
| 1 | Episode-ending dispatch | C/D: earned two-tablet carry, terminal transitions |
| 2 | Weather (weeks 1–2); magic waiver (weeks 3–4) | A/B/C: weather route and equipment depletion/resumption |
| 3 | Timed fairy spawns | B/C: allocation retry, movement, collection, expiry |
| 4 | Special enemy rupee drops | B: new event-prize chain below |
| 5 | Automatic Ether/Bombos | B/C: existing spell probes and Week 1 Bombos replay; check eligible and ineligible states |
| 6 | Damage waiver | B: original damage/health and score before/during/after |
| 7 | Event stage, witch/potion NPC eligibility | A/B/C: stage transitions and actual interactions; guarded branches remain |
| 8 | Week 1 temporary expanded health | B/C: scheduler, refill, damage and original cap restored; audit other episodes |
| 9 | Piercing arrows in weeks 2 and 4 | B: multiple targets and deflection during/after |
| 10 | Week 1 heart-container eligibility, Week 3 companion bee | B/C: obtain reward, bee lifetime/attacks/expiry |
| 11 | Bomb consumption waiver and HUD | B: placement, explosion, walls and expiry |
| 12 | Opening/event actor transition | A/C: original scripted movement and return to control |
| 13 | Persistent location selection, custom actor $11 | A/B/C: selection covered; animated/reward actor states still guarded |
| 14 | Episode-dependent potion appearance | B/C: interactions and resulting temporary effects; audit other consumers |
| 15 | Week 3 sword-beam waiver | B: beam damage, ordinary conditions after expiry; audit other episodes |

Existing focused suites (spell, companion bee, gift clerk, rental, potion and
world/weather probes) provide useful bounded evidence. They are not automatic
substitutes for the optional-event acceptance sequence. Include the optional
outdoor D3 transaction, rental expiry and persistent one-time rewards when
checking optional interactions, even if their trigger is not a scheduler bit.

## Special enemy prize event (bit 4)

Run `python3 tests/ast/run_event_prize_compare.py PRIVATE_CORPUS NEW_PRIVATE_RESULTS [--manifest SOURCE-EXPORT-MANIFEST.json]`.
The original $86:EB5D death handler reads $1E16, checks the low prize nibble,
selects one of four ROM table entries via the original RNG, and reuses the
ordinary drop constructor. Explicit progression key drops take precedence;
a zero prize group drops nothing. The event bypasses ordinary luck and prize
rotation. The new direct probe varies all 16 slots, eight enemy types, all
prize nibbles, luck counters, coordinates and synthetic raster samples across
all four originals. It also verifies explicit small-key precedence.

The chain derives rising and falling edges from the real original minute
mask and delay operands. Two dying enemies are present at fixture start. At
an active edge it executes original scheduler activation/update, then enemy
death and the real timed prize bounce/collection until the rupees are credited.
At the inactive edge, ordinary prize rotation resumes if the episode is still
in gameplay. Week 4's event expires into the ending dispatch; the chain checks
that expiry rather than manufacturing another gameplay death. Week 3 has no
scheduled bit-4 window; its common routine is still tested directly. Minute
edges are accelerated, and the stationary player's position is a fixture,
not a controller-driven optional-event playthrough. No reference state is
copied after initialization and no comparison exclusions are added.

This is an additional focused gate, not a replacement for the mandatory
AST/ALTTP gate or the natural first/second dungeon replays. Private ROMs,
extracted packs and trace data remain outside Git.
