# Week 1 controller progression acceptance

The first dungeon clear is a required progression check in addition to the
mandatory full AST/ALTTP gate. Run the existing shared-build helper runner:

```
python3 tests/ast/run_dungeon_helper_active_compare.py PRIVATE_CORPUS NEW_PRIVATE_RESULTS [--manifest SOURCE-EXPORT-MANIFEST.json]
```

The runner retains the four original helper/graphics probes, the 25,966-frame
helper route, and the 26,424-frame bow route, and runs the 32,558-frame Armos
clear twice (with and without the optional ALTTP asset pack). Both outputs
must be identical. The input replay starts at the independently initialized
warm entrance in room $54, with valid equipment, no tablet, and the light
world flag. It is not a cold-reset route. After fixture initialization all
progress is controller input; no actor, reward or player state is injected.

The clear requires the room $41 hidden key and lock, six original Armos in
room $31, player control, all six defeated, the heart container and original
falling tablet actor, tablet bit acquired, reward dialogue, original iris
exit, outdoor control and movement. The original CPU and reference APU
execute the real bank-transfer handshake during the return loader. This
logical comparison is not a physical audio timing or PCM acceptance test.
Existing memory/PPU comparison masks remain unchanged. A second complete
natural dungeon clear, cold route to both dungeons, and episode-completion
carry remain separate milestones.

Private ROMs, extracted packs, and trace output must not be committed.
