# PES6-NX PC source audit

**Checkpoint S001, 2026-12-14 (+07:00).** Local source inspection and Windows host testing. Switch builds and device tests remain pending.

## Baseline and provenance

| Source | Local evidence | Decision |
|---|---|---|
| `pes13_nx` | Source files match the fingerprints recorded in `release/production-lock.json` for v0.4.2. The checkout's full commit is unknown. | Recover the existing Git metadata and resolve `v0.4.2^{commit}` before creating `pes6/dev`. |
| `fextendo-core` | Source present. Tag `v1.4.0`, commit and installed device version remain unknown. | Keep the shared memory ABI optional and retain the standard 32-bit control. |
| `dxvk-sarek` | `RELEASE` contains `1.15.0`. `src/d3d8/meson.build:17` defines the D3D8 DLL and line 19 depends on D3D9, DXSO and DXVK. Tag and built DLLs remain unverified. | Use as a separately staged PE32 renderer candidate. |

All three folders lack accessible `.git` metadata. `git ls-remote https://github.com/Ibnuard/pes13_nx.git 'refs/tags/v0.4.2' 'refs/tags/v0.4.2^{}'` exited 128 with `Could not resolve host: github.com` in this environment. The source fingerprint result covers the files listed in the production lock.

`pes13_nx/dependencies.json` records Wine-NX `1bc4e45163f0d2328cdfd35c7f471dd9821bb879`, Mesa Switch `b297e230ef88c6c88df2561becf864f979f494a6`, devkitA64 GCC 16.1.0 and libnx 4.12.0. `THIRD_PARTY.md:22` documents FEX `e2f973fe931e6dc2ce523795e51ca1ac3ca85816`. Preserve the wrapper's LGPL 2.1 notices, FEX's MIT notices and component licenses. FEXTendo Core includes a GPLv2 license and Sarek uses zlib/libpng.

| PES13 manifest | Pinned archive | SHA-256 |
|---|---|---|
| `release/runtime-lock.json` | `fextendo-runtime-production-r6.zip` | `4e065e65f1d6699b0233a558b0730ddc77f55f7a0f96405ce57c665f8402a88e` |
| `release/production-lock.json` | `fextendo-runtime-production-v0.4.2.zip` | `5c5b592b4287beb32397d69a7ea9d8e8b44cec519e4474b86e777b071e7538b6` |

## Launcher and package integration map

Paths in this table are relative to `pes13_nx`.

| Area | Source reference | PES6 change |
|---|---|---|
| Runtime root, executable and guest cwd | `patches/wine-nx.patch:287`, `:291`, `:519`, `:590`; `tools/fextendo_package.py:6` | **Adapt.** Inspect the generated r6 `wine-nx-probe/source/runtime.c` before changing `WINE_ROOT`, `DEFAULT_TARGET` and guest cwd. The older base patch uses `/switch/pes13-nx`, while the production package uses `/switch/pes13-fex`. Host preflight proposes `/switch/pes6-fex`, `C:\PES6` and `C:\PES6\pes6.exe`. |
| Native launch and debug | `src/runtime/fextendo_launcher.h:308` `fx_launcher_start`; `tools/fextendo_startup_patches.py:23` `apply`; `tools/fextendo_production_patches.py:60` | **Reuse** the startup/handoff and debug gating. **Adapt** labels, log namespace, startup paths and PES13-only gating. |
| Registry and configuration | `src/runtime/pes13_registry.h:29` `pes13_registry_install`; `tools/export-metadata.py:25`; `src/runtime/pes13_config.h:10`; `config/drive_c/PES13/pes2013.wine-nx.txt:1` | **Replace** PES13-specific registry metadata and private-input handling. **Reuse** generic config parsing after establishing keys and defaults. |
| Graphics environment and DLL placement | `patches/wine-nx.patch:543`; `src/runtime/pes13_graphics.h:21` `pes13_graphics_environment`; `src/runtime/fextendo_renderers.h:7`, `:67` `fx_apply_renderer`; `release/production-lock.json` | **Adapt.** Wine constructs a NUL-separated guest environment. Verify the generated DLL resolution/override path. The existing renderer writes D3D9 into the game and shared renderer locations. The lock lists a Wine syswow64 D3D8 DLL, so test that exact build as a control before a Sarek override. |
| Presets, saves and input | `src/runtime/fextendo_presets.h:18`, `:29`, `:187`; `src/runtime/pes13_controller.h:9`, `:41` | **Replace** the PES13 settings CRC, preset paths and XInput flag edits. **Reuse** generic controller handling where suitable. Verify DirectInput device enumeration and PES6 save/settings paths. |
| Startup validation and repair | `src/runtime/fextendo_startup_check.h:8`, `:23`; `src/runtime/fextendo_startup_switch.h:30`; `tools/verify-runtime.py:60` | **Adapt** required PE/data checks and messages. Ensure startup repair targets the new root and cannot install PES13 renderer/config files into it. |
| NRO build entry point | `tools/build-pes13-39bit.py:40`, `:97`, `:111` | **Reuse** the verified r6 input contract and toolchain. Build consumes prior `build-report.json`, checked native ELF/NRO/source, devkitPro, CMake and Mesa portlibs. Adapt in a fresh output directory. |
| Forwarder | `tools/build-pes13-39bit-forwarder.py:15`, `:18`, `:67`, `:88` | **Adapt** the target NRO, NACP, NPDM label and HOME Title ID. The existing title ID is `052d1913f51f5000`. Verify a new ID for collisions before packaging. Test `fxtauto-v1` separately. |
| Release validation and CI | `tools/release_package.py:24`, `:64`, `:122`, `:205`; `tools/prepare_production_v042_runtime.py:20`; `.github/workflows/release.yml:29`, `:37`, `:44` | **Reuse** archive, source fingerprint and payload validation. **Adapt** game/settings paths, exclusions, runtime lock and filenames. Keep publication disabled until authorized. |

## Owner-provided Windows installation

| Evidence | Result |
|---|---|
| Architecture and imports | `pes6.exe` and `settings.exe` are x86 PE32 and both import `d3d8.dll` and `dinput8.dll`. `pes6.exe` also imports `winmm.dll` and `advapi32.dll`. `settings.exe` delay-loads `oleacc.dll`. The import tables do not cover runtime DLL loading. |
| Data and local renderer files | Six `.afs` archives under `dat/`. `kitserver/d3d8.dll` and `kitserver/d3d9.dll` exist. Neither DLL is present next to `pes6.exe`. The actual loaded renderer chain for this mod remains unknown. |
| Registry | Read-only Windows lookup found values under 32-bit `HKLM\SOFTWARE\KONAMIPES6\PES6`. The corresponding 64-bit path exists without direct values. `HKCU` paths were absent in both views. Filename/field inventory of the bundled `.REG` files agrees on the product key. No values were read or imported. |
| Repeatable check | From project root, run `python -B tools/pes6_preflight.py 'PES6VN (2026-2027 )'`. The JSON prints executable hashes, imports and proposed launch paths. Windows gameplay remains owner-reported. |

## Verification and next build input

- **PASS (host):** 16 release-package tests via `python -B -m unittest discover -s tests -p 'test_release_*.py' -v` from `pes13_nx`. Pointing `TMP`/`TEMP` at writable scratch resolved the first attempt's `PermissionError`.
- **PASS (static):** `release_package.verify_sources()` passed for the production lock. Game preflight returned exit 0 for the owner installation and exit 1 with missing executable/data diagnostics for `pes13_nx`.
- **BLOCKED (build):** Running `tools/build-pes13-39bit.py` stopped at missing `<r6-base>/build-report.json`. The v0.4.2 release CI assembles an existing locked archive. Acquire the approved r6 build tree and configure the matching Linux/devkitPro environment to rebuild. `wsl --list --verbose` reports WSL absent on this host. Forwarder packaging also needs the approved hbloader and pinned packer inputs. No NRO or NSP was built.
- **NOT TESTED (device):** Reproduce the untouched FEXTendo baseline, then run a minimal x86 PE32 D3D8 probe that logs `Direct3DCreate8`, adapter caps, `CreateDevice`, `Clear`, `Present` and `Reset`. Compare stock Wine D3D8 and a separately staged Sarek x32 D3D8 + D3D9 pair using the same resolution and runtime. Run the same test sequence with D3D9 as a control. Record the loaded DLL path and backend before testing the retail game or the current seasonal mod.
