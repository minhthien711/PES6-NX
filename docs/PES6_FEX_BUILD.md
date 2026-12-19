# PES6-FEX development build

The project uses an isolated source overlay for the original FEXTendo v0.4.2 native runtime. The public SD ZIP supplies the fingerprinted source snapshots used to generate the overlay. A native build also needs the upstream maintainer's complete prepared source/build tree and caches.

## Prepare the overlay

From the project root, using Python 3.11 or newer:

```powershell
python -B tools/prepare_pes6_sources.py `
  --upstream toolchain/fextendo-v0.4.2-control/source/production-v0.4.2 `
  --output toolchain/pes6-v042-overlay-v4
```

Use a fresh output folder for regeneration. `overlay.json` records each input/output SHA-256, the expected guest path and the runtime catalog identity. The launcher expects `SD:/switch/pes6-fex/drive_c/PES6/pes6.exe`. It validates the x86 PE32 headers, shared `0_text.afs` and `0_sound.afs`, and at least one valid localized menu and commentary archive. The R6 Wine/FEX runtime remains the upstream control. Wine D3D8 is the first renderer under test. The overlay removes the game-specific PES13 preset/DXVK writers and the runtime download/repair flow. PES13 registry injection remains disabled. A PES6 registry bootstrap, executable-specific compatibility settings and the NSP forwarder are still pending.

## Check native build requirements

On the pinned Linux/WSL devkitPro environment:

```sh
python -B tools/build_pes6_nro.py \
  --upstream toolchain/fextendo-v0.4.2-control/source/production-v0.4.2 \
  --prepared /path/to/full/pes13-v042-build \
  --cache /path/to/pes13-build-cache \
  --sdk /opt/devkitpro --check
```

Use those same verified inputs, remove `--check`, and add `--work toolchain/pes6-native-build` to compile. The build copies the original producer source trees to a fresh directory, applies the overlay, relocates inherited Wine SD paths such as font and registry-hive roots, invokes the original CMake runtime target and packages the resulting ELF as `pes6-fex.nro`. The build checks the embedded PES6 launch path and NACP metadata before publishing the artifact in its output directory. The full native build has not yet run. See the current handoff for missing inputs.

## Prepare the SD layout

```powershell
python -B tools/stage_pes6_sd.py `
  --control toolchain/fextendo-v0.4.2-control `
  --output toolchain/pes6-sd-preview
```

This stages the 217 runtime files verified against the pinned package and records the exact catalog identity in `stage.json`. It creates an empty `switch/pes6-fex/drive_c/PES6/dat` folder and carries over the upstream third-party notices. The public PES13 NRO, NSP, preset files, renderer switching files and product settings are excluded. The four publisher-supplied PE drivers and codecs needed by the Wine layout are covered by the PES6 catalog.

After native compilation, add `--nro-build toolchain/pes6-native-build` and use a fresh `--output` directory. The stage command validates the NRO and its receipt against the staged catalog. For Eden, place the matching files in its independent portable `user/sdmc` directory, supply the owner-installed PES6 PC files in the game folder, then open `pes6-fex.nro` with Eden Qt. Validate setup and first game frame separately.

## Host checks

- `tests/test_pes6_native_install.py` compiles and checks the generated installation validator when `PES6_UPSTREAM_V042` and `PES6_HOST_CC` are supplied. Set `PES6_GAME_FOLDER` to include the owner installation. `PES6_NATIVE_TEST_EXE` also accepts a checker compiled separately from the same generated header.
- `tests/test_pes6_sd_stage.py` verifies NRO identity and receipts. Set `PES6_CONTROL_V042` to include the official package staging check. The actual PES13 control NRO is rejected as a PES6 input.
- `tools/pes6_d3d8_probe.c` is a Win32 x86 PE console target. On the development Windows host it passed `Direct3DCreate8`, device creation, clear/present, reset and clear/present again. It logs the graphics DLLs loaded by the process. Repeat through the Switch guest before attributing Windows results to the port.
