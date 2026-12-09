# Prepare original AST desktop inputs

The shared `zelda3` executable supports an explicit original AST opening preview.
It does not require the restored English executable or a second engine. The
original Japanese SoundLink ROM supplies executable behavior; the separately
authenticated reconstructed image supplies missing broadcast data only. The
unmodified US ALTTP asset pack supplies the existing shared renderer's assets.

## Prepare once, locally

Install the existing asset extractor's Python dependencies (Pillow and PyYAML).
From the source checkout, prepare a new directory **outside the checkout**:

```sh
python tools/ast/prepare_desktop.py --corpus /private/AST-PC-Corpus.zip --output /private/ast-launch
```

With `--corpus`, all four episodes are prepared by default. Repeat `--episode`
to select a subset. Archive entries are identified by exact headerless size and
SHA-256, not filenames; restored ROMs are not accepted in either role.
Alternatively, prepare a single episode using loose input files:

```sh
python tools/ast/prepare_desktop.py --episode 1 --original /private/original.bs --supplement /private/supplement.sfc --base-rom /private/zelda3.sfc --output /private/ast-week1
```

Use `--asset-pack /private/zelda3_assets.dat` in place of `--base-rom` to reuse
an already generated, authenticated pack. This also works with `--corpus`, in
which case the archive does not need a US ALTTP ROM. The extractor runs in a
private temporary directory using the existing upstream resource tool. The
result must match the same size and SHA-256 checked by the native host. No
source files, ROMs or generated intermediate assets are written to the checkout.
The output contains the selected original/supplemental ROM pairs, one base asset
pack, and a manifest recording each role and hash. It never overwrites an existing
output; failures remove temporary files. The parent must exist. This is a local
single-writer preparation tool, not an installer, distribution package, or
concurrent-writer API. Keep the output directory private; do not commit it.

## Boot the shared application

Build `zelda3` with the ordinary SDL2 host build instructions. From the prepared
private directory, run (adjust the executable path for your platform):

```sh
/path/to/zelda3 --campaign ast --boot-check --episode 1 --rom original1.rom --supplement supplement1.rom --assets zelda3_assets.dat --identity 1 --avatar 0 --modem offline --fresh
```

This is an independent boot diagnostic that stops after the indoor SPC transfer.
For the SDL window and controller-driven gameplay, replace `--boot-check` with
`--opening-preview`. Change the episode and both filenames together for later
weeks. Use `--sram FILE` instead of `--fresh` to load an authenticated existing
cartridge image, with matching identity and avatar. The default preview is
read-only; see the current desktop boot documentation for any explicit persistence
options supported by your build. Normal ALTTP startup remains unchanged.
The opening preview is not a claim of unrestricted campaign playability. It uses
an offline service profile, not recovered live broadcast audio.

## Tests

```sh
python -m unittest discover -s tests/ast -p test_prepare_desktop.py
```

The ROM-free tests exercise archive selection, rejected revisions, output
protection, failure cleanup and consistency with native authentication. The
private corpus is needed to test real asset generation and native startup.
