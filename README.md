<p align="center">
  <img src="app/src/main/res/drawable-nodpi/hireslogo.png" width="180" alt="Mupen64Plus-AE Turnip Edition Logo">
</p>

<h1 align="center">Mupen64Plus-AE Turnip Edition</h1>

<p align="center">
  A modernized, high-performance fork of <b>Mupen64Plus-AE</b> featuring custom <b>Turnip GPU Driver integration</b>, an overhauled <b>Cyberpunk & Frosted Glass UI Engine</b>, multi-pass <b>Neon Light-Pipe Glow</b>, and full runtime theme customization.
</p>

<p align="center">
  <b>Free & Open-Source</b> &bull; No Ads &bull; No Analytics &bull; No Pro Gates &bull; Free Netplay
</p>

---

## What's New in v341

- **Large ROMs** — ROMs larger than 64 MB open again. The file is streamed into native memory instead of copied through the Java heap, so the "Failed to open ROM file for reading" failure is gone; 65 MiB and 96 MiB files were checked on an emulator.
- **In-game menu with a controller** — the drawer takes D-pad and analog stick focus again when it opens and after the game resumes, so physical controllers on landscape consoles can navigate it.
- **64 MB RDRAM for homebrew, per ROM** — add `RDRAM64=True` to a game's `mupen64plus.ini` entry for 63 MB of usable RDRAM. It runs on the pure interpreter only; save states, netplay and RSP/plugin buffers above 16 MB are not supported in that mode, and it is off by default.
- **RetroAchievements** — no behavior change since v340; the status notes record that hardcore unlock recording waits on RetroAchievements' approval, and correct the speed-lock note (only exactly 100% is allowed, so slow motion is refused too).
- **Update check** — version code **341**, with version name **3.0.341** plus the build commit hash, so v340 installs are offered v341.

[Download v341](https://github.com/pwnedbygary/mupen64plus-ae-turnip/releases/tag/v341) · [Full release notes](docs/RELEASE_V341.md) · [v340 release notes](docs/RELEASE_V340.md)

## Screenshots

| Library | Navigation drawer |
| :---: | :---: |
| ![Library](docs/images/gallery.png) | ![Navigation drawer](docs/images/drawer.png) |

| Theme accents | Color presets |
| :---: | :---: |
| ![Theme accents](docs/images/theme-accents.png) | ![Color presets](docs/images/theme-presets.png) |

## N64DD and Expansion Kit support

- **Native F-Zero X Expansion Kit support** — preserves cartridge-first combo boot and the DD CPU/DMA and RSP fixes from the development build. The working configuration was demonstrated on the development build. Since then, debug builds made during v340's development booted it to the title screen with the 64DD logo and the attract race on a Retroid Pocket 6, but native disk save and reopen, and writable-cart persistence, still need a device re-test, so keep backups.
- **F-Zero X EK Cart Hack works and saves** — the WritableROM fix allows the hack to save changes to its embedded Expansion Kit data, which would otherwise be treated as read-only cartridge ROM. This is separate from native N64DD support and works with N64DD disabled.
- **Per-game N64DD activation** — DD-specific behavior remains limited to games with N64DD explicitly enabled. WritableROM support for cartridge hacks remains independently controlled.

### Confirmed English Expansion Kit configuration

- F-Zero X **USA cartridge**
- English-translated **USA-region NDD**
- **Prototype USA IPL**
- **Dynamic Recompiler** and **Parallel RSP**

This configuration applies to the English translation; it is not a claim of compatibility with every cartridge, disk, or IPL combination.

**Installation and saves:** the signed release keeps the existing release package and signing identity, so it can update the earlier signed release without uninstalling. It does not replace the separate `.debug` beta or automatically transfer its private saves. Keep backups: full-restart persistence, custom-track saves, and writable-cart persistence have not been re-tested on the current binary. The checks made for v341, on debug builds and an emulator, are listed under "Verification" in its [release notes](docs/RELEASE_V341.md#verification); they do not cover the N64DD and Expansion Kit save paths.
On a Retroid Pocket 6, a debug build of v340 ran a game with GLideN64, Rice and Glide64mk2, saved a screenshot, played sound in every audio mode tried and made a netplay code through NAT-PMP; netplay between two devices, a router's UPnP path and hi-res texture packs were not checked.

### How the EK Cart Hack saves with WritableROM

The **F-Zero X EK Cart Hack** combines the cartridge game and Expansion Kit disk data into one extended ROM. It runs as a cartridge game, rather than using an external NDD and the emulated 64DD drive. However, its save operations still target the cartridge address space containing that embedded data.

Ordinary cartridge ROM is read-only. Without special handling, those writes do not update the ROM data, so the hack can run while its editor saves fail. Our **WritableROM** fix adds an opt-in persistence path for this behavior:

1. **Enable it only for the appropriate ROM.** The per-ROM database setting `WritableROM=True` enables the feature; other cartridges retain normal read-only behavior. It does not require N64DD activation.
2. **Capture the writes.** Both direct CPU writes and PI DMA transfers into cartridge ROM space update the emulator's in-memory ROM buffer. The game can then read its changes back during the same session.
3. **Store changes separately.** Modified bytes are mirrored into a `<game-name>.cart_ram` file in the configured save directory. A companion `<game-name>.cart_ram.idx` records the address and length of each written region. **The original ROM file is not modified.**
4. **Restore only what changed.** On the next launch, the emulator loads the original ROM and overlays only the regions recorded in the index before emulation starts. Untouched ROM data stays intact. Overlapping or adjacent index entries are merged, while gaps remain separate so unwritten areas are not overwritten with zeros.

This is what lets the Cart Hack **work and save**, despite placing writable Expansion Kit data inside what would normally be read-only ROM space. It is separate from native N64DD disk saving and from emulator save states.

**Backup advice:** keep the `.cart_ram` and `.cart_ram.idx` files together, along with the game's other save files. Exit emulation normally before copying them so buffered writes are closed; this mechanism is not a guarantee against data loss from a crash or force-stop. The re-test limitations noted above still apply.

## UI and driver highlights

- **Overhauled Glassmorphic & Neon UI**:
  - Multi-pass **Neon Light-Pipe Glow** with Gaussian falloff and white-hot filament center highlights.
  - Seamless frosted-glass card presentation with dynamic translucency and specular reflections.
  - Responsive **Glass Opacity** (20%–100%) and **Card Glow** (0%–100%) slider scaling.
  - Rounded navigation drawer with outline clipping and clean dialog button spacing.
- **Dynamic Programmatic Title Layout**:
  - Automatically measures the entire library with `StaticLayout` and `FontMetricsInt` so multi-line game names (e.g. 4+ line romhacks and regional editions) render with full vertical clearance and zero clipping.
- **27 Curated Console & Cyberpunk Themes**:
  - **N64 Funtastic Classics**: *Atomic Purple, Jungle Green, Ice Blue, Fire Orange, Smoke Black*.
  - **Nintendo Legends**: *Majora's Mask, Ocarina Gold, F-Zero Mute City, Star Fox Sector X, Game Boy Classic*.
  - **Cyberpunk & Synth**: *Synthwave '84, Cyberpunk Neon, Matrix Terminal, Sakura Bloom, OLED Pure Black*.
  - **Developer Favorites**: *ROMM (Neon Purple), Tokyo Night, Dracula, Catppuccin Mocha, Nord, Monokai, One Dark, Gruvbox, Solarized, GitHub Dark, Adwaita*.
- **Integrated Skydoves ColorPicker**:
  - Compact two-column color picker dialog with live HSV color wheel, brightness/alpha sliders, direct hex input, and gamepad button confirmation (**A** / **Start** to confirm, **B** to cancel).
- **Turnip GPU Driver System**:
  - In-app driver downloader from top release sources, driver management & compatibility checks, on-disk Vulkan pipeline cache, per-game overrides, and live benchmark mode.
- **New Package Identity**:
  - Migrated package ID to `org.mupen64plusae.turnip.pwnedbygary`.

---

## Features

- **Turnip GPU driver picker** — import any standard [AdrenoToolsDrivers](https://github.com/K11MCH1/AdrenoToolsDrivers) zip, or **download one directly in-app** from well-known release sources (K11MCH1/AdrenoToolsDrivers, StevenMXZ, The412Banner/Banners-Turnip, MrPurple666/purple-turnip, whitebelyash, nihui/mesa-turnip-android-driver). The driver is extracted to internal storage and loaded via [libadrenotools](https://github.com/bylaws/libadrenotools) when the **Parallel vulkan renderer** is selected.
- **Driver management** — shows installed driver version, required API level, library name, GPU model, and per-driver benchmark scores. Incompatible drivers are rejected on import with automatic update notifications when newer releases are published.
- **On-disk Vulkan pipeline cache** — the Parallel plugin persists its `VkPipelineCache` to internal storage, eliminating first-launch shader stutter.
- **Driver benchmark mode** — toggleable timed benchmark that measures average FPS to compare Turnip against system drivers.
- **ParaLLEl-RDP** Vulkan renderer with upscaling, texture filtering, and modern RDP accuracy.
- **All classic plugins**: GLideN64, glide64mk2, GLN64, Rice, Angrylion, plus HLE/cxd4/parallel RSPs.
- **RetroAchievements** — sign in from the app, see unlocks, server problems, the session's mode, active challenges, achievement progress and leaderboard attempts on screen while you play and open the game's achievement list from the in-game menu, with unlocks and leaderboard entries made offline sent after the next sign-in and hardcore mode enforced on loading save states and slots, cheats, GameShark and game speed (normal speed only: no fast-forward, slow motion, frame advance or audio sync; resumed games and netplay run in casual mode).
- **Netplay, profiles and archives**: Local and room-based netplay, touchscreen/controller profiles, and zip ROM support (7z on Android 7.0 or newer).
- **In-app update checker** — checks for new releases directly from GitHub and notifies you when an update is available.

---

## Requirements for the Turnip Driver

- 64-bit ARM device (`arm64-v8a`) running **Android 9 or newer** (Adreno GPU)
- A driver zip in AdrenoToolsDrivers format (containing `meta.json` and driver `.so`)

The custom driver applies to the **Parallel** plugin (the Vulkan renderer). If the driver fails to load on a specific device, the app falls back to the system Vulkan driver automatically.

---

## Compatibility

- Android 6.0 and newer (`minSdk 23`), built for Android 14 (`targetSdk 34`) and device-tested on Android 13
- `arm64-v8a` is the primary target; `armeabi-v7a`, `x86` and `x86_64` are packaged as well

---

## Downloads

| Build Type | Link |
| :--- | :--- |
| **Latest Signed Release — v341** | [Download v341](https://github.com/pwnedbygary/mupen64plus-ae-turnip/releases/tag/v341) |
| **Nightly CI Builds** | [![Build Status][Build]][Actions] |

[Actions]: https://github.com/pwnedbygary/mupen64plus-ae-turnip/actions/workflows/build.yml
[Build]: https://github.com/pwnedbygary/mupen64plus-ae-turnip/actions/workflows/build.yml/badge.svg

---

## Build Instructions

Prerequisites:
- Android SDK (Platform 34, Build Tools 34.0.0, NDK 26.1.10909125, CMake 3.22.1)
- JDK 17

```bash
git clone https://github.com/pwnedbygary/mupen64plus-ae-turnip.git
cd mupen64plus-ae-turnip
./gradlew assembleDebug
```

---

## Privacy and licenses

- [Privacy policy](PRIVACY.md): what the app sends, to whom and when, what stays on your
  device, and how to delete it.
- [Licenses](LICENSES.md): the app's license, and each third-party library, data file and
  piece of art found in the app, with its license, its upstream link where known and the
  full text of its notice.

---

## License

Licensed under the **GNU General Public License v3.0** (see [`gpl-license`](gpl-license)),
following Mupen64Plus-AE. The app also contains third-party code, data and art under other
licenses, such as the vendored [libadrenotools](https://github.com/bylaws/libadrenotools)
(BSD-2-Clause), and two parts that are not open source. [LICENSES.md](LICENSES.md) lists
them.
