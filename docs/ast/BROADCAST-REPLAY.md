# Native Satellaview packet replay

AST's original cartridge clock polls a transmission identifier, status, byte
stream and acknowledgement registers. The native game now has an opt-in
receiver/source boundary for those inputs. This is not a BS-X BIOS emulator
and is not a recreation of its entire hardware register map.

## Provenance

No authenticated original SoundLink packet data or clean original broadcast
masters are available. Surviving off-air captures may contain gameplay sound
and edits; the English audio recreation is a separate authored source. Do not
infer historical packet bytes, channel identifiers, or arrival schedules from
either. The input format deliberately only accepts `synthetic` or
`reconstruction`; it provides no original-source claim. Keep manifest,
source assets, observations, and generated replay files private. Nothing is
bundled or substituted automatically.

## Input and clock contract

A private JSON manifest contains exactly `version` (1), `kind` (above),
`episode` (1..4), `channel` (0..65535), `provenance` (nonempty source note),
and `arrivals` (ordered list). Every arrival supplies `poll` (unsigned 32-bit,
strictly increasing), `transmission` (16-bit), `status` (8-bit), `packet`
(hexadecimal representation of 18 bytes). Unknown bytes must be explicitly
provided and labelled as synthetic/reconstruction; no default packet builder
or guessed timestamps are provided.

    python3 tools/ast/pack_broadcast_replay.py PRIVATE.json PRIVATE.pkt

The binary format is 12 header bytes: ASCII `ASTPKT1` plus newline, kind byte
(1 synthetic / 2 reconstruction), episode byte, LE 16-bit channel. Each
25-byte record is LE 32-bit poll ordinal, LE 16-bit transmission, status byte,
18 raw bytes. There is no implicit time conversion, compression, or file I/O
in the game clock. Maximum 1,048,576 records. The source manifest remains the
provenance record; the binary only preserves the declared kind and episode.

A poll ordinal counts calls to the actual native clock consumer, starting at
zero at the existing offline bootstrap poll (not SDL presentations, CPU
cycles, wall time, decoded audio samples or a broadcast start timestamp). The
service supplies the explicitly selected channel word at the platform boot
boundary, then exposes the scheduled packet through `$218E/$218F`, `$2190`,
`$2192` and `$2193`. Original decoder logic checks transmission/status/header,
consumes bytes, synchronizes the minute and acknowledges matching packets
through the ordered `$2191/$2192` writes even when a packet is malformed.
A foreign packet remains pending; a subsequent arrival supersedes it under
this explicit replay policy. This is not an assertion about receiver FIFO
hardware. No packet is invented during a gap. The existing original clock
countdown, including its 3660 synchronization and 3600 rollover periods, is
unchanged. A clock-shaped packet on the selected channel with minute >=60 or hour >=24
is rejected by the replay loader as outside the supported native time domain.
Foreign transmissions are opaque, even if they happen to contain a clock-like
header. An out-of-contract receiver retune that would expose an invalid clock
value fails closed before decoding. The original raw decoder itself is unchanged.

## Native host

Append `--broadcast-packets PRIVATE.pkt` to the existing
`--campaign ast --opening-preview --modem offline` invocation, or the
read-only offline `--boot-check`. No change to boot by default. Source kind
and record count are printed on attachment. The source is immutable and
lives for the process session. The game thread alone advances the provider;
no audio callback writes game state. The selected replay must match the
ROM episode, and `--save-out` may explicitly select native cartridge SRAM output for an offline desktop preview.
Replay remains read-only by default; boot checks cannot write. Both declared
source kinds are permitted with explicit output, including deliberately synthetic
fixtures. The ordinary save session checks identity, avatar, episode, checksum,
and existing destination contents; it only persists native committed SRAM.
A reload starts the original episode boot and replay poll ordinal at zero,
not a snapshot of the receiver, clock, or live WRAM. No packet data or source
provenance are added to the original cartridge save format. Keep replay manifests
and experimental save outputs separate from archival originals. Reset and campaign
reconfiguration detach the provider. No in-process seek, pause policy,
recording playback, receiver boot-readback or BIOS menu is implemented here.
Radio-control byte `$2197` is exposed by the receiver but no production audio
consumer is connected. Existing unsupported gameplay/scheduler paths remain
unsupported; a replay may encounter them. This is not a full playable hour.

## Verification

    python3 tests/ast/run_broadcast_replay_compare.py PRIVATE_CORPUS
    python3 tests/ast/run_broadcast_host_compare.py PRIVATE_CORPUS

The probe independently executes original `$80:F836` on all four original
ROMs with separately maintained reference bus and packet arrivals. It compares
clock state, unrelated memory outside CPU stack, cursor, acknowledgement,
replacement and full-hour logical sequences. All schedules are test fixtures,
not recovered broadcast recordings. No private data are committed.

The host probe uses the actual boot and native frame APIs (headless, no SDL
timing claim), both avatar choices in all four episodes, an initial synthetic
packet and a later minute correction. It tests invalid file/episode/mode/save
combinations. It does not compare full gameplay frames against a ROM.
