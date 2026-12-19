# PES6-Switch (PES6-NX PC / FEXTendo)

<p align="center">
  <img src="background.png" alt="PES6-Switch Launcher Banner" width="100%" />
</p>

<p align="center">
  <img src="PES6.jpg" alt="PES6-Switch Icon" width="160" />
</p>

**PES6-Switch** is a Nintendo Switch launcher and compatibility **wrapper for the
Windows PC version of Pro Evolution Soccer 6 (2006)**. It uses **Wine-NX**,
**FEX-Emu**, **Mesa NVK**, and **DXVK-GPLAsync (D3D8 → D3D9 → Vulkan)** to run
the Windows x86 PC game directly on Horizon OS. This repository contains the
PES 6 adaptation, native launcher patches, forwarder source, and build tools.

This project is built upon and references the architecture, runtime foundation,
and Switch integration of **[Ibnuard/pes13_nx (FEXTendo)](https://github.com/Ibnuard/pes13_nx)**
and **[Ibnuard/fextendo-core](https://github.com/Ibnuard/fextendo-core)** by
**AndroSwitch Project / Ibnuard**. The CPU translation engine is upstream
**[FEX-Emu](https://github.com/FEX-Emu/FEX)**, the Wine/Horizon runtime
foundation comes from **[Autorun / Wine-NX](https://github.com/autorunhq/autorun)**,
and D3D8/D3D9-to-Vulkan translation uses **[Ph42oN DXVK-GPLAsync](https://gitlab.com/Ph42oN/dxvk-gplasync)**.

- **Port & Packaging:** Minh Thien ([Facebook](https://www.facebook.com/minhthien0711/) · [LinkedIn](https://www.linkedin.com/in/minhthien0711))
- **Base Game Source / Edition:** **PES 6 “Đồng Như Kiều”** (Pro Evolution Soccer 6 PC)
- **Current Build:** `v0.1.0-C49-ART` (`JIT 128` default + embedded locked launcher background & icon inside `pes6-switch.nro`, 720p High ~59–60 FPS after warmup, full DirectSound8/DirectMusic audio, Option File & Master League save/load working)
- **Fully isolated from `pes13-fex`:** uses its own SD root (`switch/pes6-switch/`), executable (`pes6-switch.nro`), and forwarder Title ID (`05b17eb05abfe000`).

---

## Download (Tải gói cài đặt cho Nintendo Switch)

> **Lưu ý:** Sử dụng nền game **PES 6 “Đồng Như Kiều”**. Chọn 1 trong 2 link dưới đây:

- **Link 1 (MediaFire):** [Download PES_6_nintedo.zip — MediaFire](https://www.mediafire.com/file/wyykebhsfc0pe58/PES_6_nintedo.zip/file)
- **Link 2 (Google Drive):** [Download PES_6_nintedo.zip — Google Drive](https://drive.google.com/file/d/1ojceMYhA16znzrMGSYRYMXvs0zXoV_DM/view?usp=sharing)

---

## Setup (Hướng dẫn cài đặt trên Nintendo Switch)

1. Download `PES6-Switch-v0.1.0-alpha-sd.zip` (base runtime) and the latest
   update package `PES6-Switch-v0.1.0-C48-JIT128-SD.zip` from **Releases**, and
   extract `switch/` to your SD root.
   - The base package supplies the Wine/FEX/DirectMusic runtime, NLS/fonts, and
     default configuration.
   - The `C48-JIT128` update supplies the latest `pes6-switch.nro` (`JIT 128`
     default), `C39 shell32.dll` (Master League save fix), optimized `dxvk.conf`,
     and custom launcher artwork.
   - Place Ph42oN **DXVK-GPLAsync 2.7.1-1** (`d3d8.dll` and `d3d9.dll`) into
     `switch/pes6-switch/drive_c/PES6/`.
2. Copy your own PES 6 PC installation (`pes6.exe` and `dat/`) into
   `switch/pes6-switch/drive_c/PES6/`.
   - **Important:** rename `dat/opmov` to `dat/opmov.bak` (if present) to avoid
     a black screen on the opening intro movie.
3. *(Optional)* On the Windows PC where PES 6 is installed, run
   [tools/export_pes6_metadata.py](tools/export_pes6_metadata.py) and copy
   `pes6-install.reg` to `switch/pes6-switch/pes6-install.reg`.
4. Install and launch the included **`PES6-Switch.nsp`** forwarder (via DBI,
   Tinfoil, or Awoo Installer), targeting `sdmc:/switch/pes6-switch/pes6-switch.nro`.
   - The forwarder runs in `32-bit no-alias` mode with all 4 CPU cores granted
     (`cores=f`). **Do not** launch `pes6-switch.nro` from Album/Applet mode.

**v0.1.0-C48-JIT enables `FEX JIT 128` by default** (with `500 (Legacy)` kept
in `Settings -> FEX JIT block size`). Mesa NVK disk shader cache is enabled
automatically at `switch/pes6-switch/mesa-cache/`. Use normal **Play** for best
smoothness (use **Debug Launch** only when capturing `fex-runtime.log`).

Expected layout at the SD root (keep all package-supplied runtime DLLs and
configuration when adding your game files):

```text
switch/pes6-switch/
├── pes6-switch.nro                  # C48 launcher & runtime (JIT 128 default)
├── configuration.ini                # runtime config (fex_fast=1, fex_fastest=1)
├── pes6-install.reg                 # optional, from your Windows installation
├── launcher/                        # custom artwork, fonts, and settings state
├── mesa-cache/                      # auto-created NVK GPU shader cache (256 MB)
├── drive_c/
│   ├── PES6/
│   │   ├── pes6.exe                 # your own PES 6 PC executable
│   │   ├── dat/                     # your own game data (0_sound.afs, 0_text.afs, ...)
│   │   ├── d3d8.dll                 # DXVK-GPLAsync 2.7.1-1
│   │   ├── d3d9.dll                 # DXVK-GPLAsync 2.7.1-1
│   │   └── dxvk.conf                # Switch Tegra X1 tuned DXVK profile
│   ├── users/steamuser/Documents/KONAMI/Pro Evolution Soccer 6/
│   │   ├── settings.dat             # managed by Settings -> Graphics preset
│   │   └── save/folder1/            # Option File & Master League saves
│   └── windows/                     # package-supplied Wine, FEX, C39 shell32, DirectMusic
└── share/wine/                      # runtime fonts and NLS data
```

Keep installation metadata private. Close the game before replacing runtime files.

---

## Controls & Settings

- **Controls:** D-Pad / Left Analog Stick (move), `B` = Short Pass / Confirm,
  `A` = Long Pass / Slide, `Y` = Shoot, `X` = Through Ball, `ZR` = Sprint,
  `R` = Special/Skill, `L` = Switch Player, `ZL` = Manual, `+` = Start/Enter,
  `-` = Back/Esc.
- **Settings -> Graphics preset:** `720p Low / Medium / High` and
  `1080p Low / Medium / High` (recommended: `720p High` or `720p Medium` on
  Switch Lite).
- **Settings -> FEX JIT block size:** `128 (Default)` or `500 (Legacy)`.
- **Settings -> Frame rate:** `60 FPS` (recommended; PES 6 physics are tied to
  60 Hz).

---

## Building `.nro` and `.nsp` from Source

Requirements: **WSL2 Ubuntu 24.04**, **devkitPro / devkitA64**, pinned
**Wine-NX** + **Mesa-Switch** cache (`prepared-v042` & `mesa-vulkan`, see
`tools/wsl_install_toolchains.sh` and `tools/wsl_build_deps.sh`), and
**Python 3.10+**.

```bash
# Run host unit tests
python -B -m unittest discover -s tests -p "test_pes6_*.py" -v

# Build pes6-switch.nro (C49 - JIT 128 default + embedded locked artwork) via WSL
wsl -d pes6-ubuntu2404 -u root -- bash -lc "python3 -B '/mnt/d/Port Pes6 Switch/release/C49-LockedArt/build_c49.py'"

# Build pes6-switch.nro (C48 - JIT 128 default, external SD artwork) via WSL
wsl -d pes6-ubuntu2404 -u root -- bash -lc "python3 -B '/mnt/d/Port Pes6 Switch/release/C48-JIT128/build_c48.py'"

# Build PES6-Switch.nsp forwarder
python -B tools/build_pes6_forwarder.py
```

See [PES6-NX-PC_Development_Handoff.md](PES6-NX-PC_Development_Handoff.md) and
[docs/PES6_FEX_BUILD.md](docs/PES6_FEX_BUILD.md) for the full build pipeline,
architecture notes, and hardware test logs.

---

## References & Credits

- **[Ibnuard/pes13_nx (FEXTendo)](https://github.com/Ibnuard/pes13_nx)** &
  **[Ibnuard/fextendo-core](https://github.com/Ibnuard/fextendo-core)**
  (**AndroSwitch Project / Ibnuard**): primary reference repository — the
  FEX-Emu port to Nintendo Switch, Horizon/Wine adapter, JIT memory bridge,
  exception handling, native launcher, forwarder, and packaging architecture
  that this PES 6 port is derived from.
- **[Autorun (formerly Wine-NX)](https://github.com/autorunhq/autorun),
  danfromtico and contributors:** the Wine/Horizon runtime foundation and
  engineering references.
- **[FEX-Emu](https://github.com/FEX-Emu/FEX) and contributors:** upstream
  x86→ARM64 CPU translation engine.
- **[DXVK](https://github.com/doitsujin/dxvk)** &
  **[Ph42oN DXVK-GPLAsync](https://gitlab.com/Ph42oN/dxvk-gplasync):**
  Direct3D 8/9-to-Vulkan renderer (`v2.7.1-1`).
- **[Mesa / mesa-switch](https://github.com/danfromtico/mesa-switch),
  devkitPro / libnx, and Wine:** Vulkan NVK driver, Switch SDK, and Windows
  compatibility layer.
- **PES 6 “Đồng Như Kiều”:** bộ nguồn game PES 6 PC dùng làm nền tảng cho bản port.
- **Minh Thien:** PES 6 PC adaptation for Switch (D3D8/DirectMusic audio
  support, `.rld` SMC fix, C39 `shell32.dll` Master League save fix, Switch
  control layout, `settings.dat` Graphics preset UI, `C48 JIT 128` tuning,
  branding, and hardware validation).

---

## Contact (Liên hệ)

- **Facebook:** [https://www.facebook.com/minhthien0711/](https://www.facebook.com/minhthien0711/)
- **LinkedIn:** [https://www.linkedin.com/in/minhthien0711](https://www.linkedin.com/in/minhthien0711)

See [THIRD_PARTY.md](THIRD_PARTY.md) and `licenses/` for component origins,
source revisions, and licenses. Custom launcher artwork (`background.png`,
`PES6.jpg`, and embedded NRO artwork) is © **Minh Thien** (All Rights Reserved).
Unofficial open-source compatibility project; not affiliated with KONAMI or
Nintendo.
