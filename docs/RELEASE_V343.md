# v343 — Updated video plugins

This release brings the emulator's video plugins up to their latest upstream revisions. It keeps the
fork's build and device patches, and changes no emulation behavior outside the plugins.

Version code **343**, version name **3.0.343** plus the build commit hash. Package
`org.mupen64plusae.turnip.pwnedbygary`, signed with the same release identity as v342, so it
updates an existing signed release in place.

## What changed

| Plugin | Before | After |
| --- | --- | --- |
| GLideN64 | `a2f16608b`, 12 June 2022 | `a04081ad`, 11 October 2026 (gonetz/GLideN64 master) |
| Angrylion-Plus | `3744ec76`, 3 January 2021 | `9c8b9ed3`, 5 January 2025 |
| Rice | `677257a3`, 15 November 2019 | `d59b63b2`, 9 December 2026 |
| Parallel | `20e39fd1` plus fork patches | No code change: the final upstream commit `90e370f` is already in the tree as `e33cc4825`; the scanout-fence and pipeline-cache patches stay |
| Glide64mk2 | — | Already at its last upstream commit |
| gln64 | — | No upstream; unchanged |

**GLideN64** gains the four years of upstream fixes and microcode support, including the new
zstd-compressed texture cache. The fork's FreeType/libpng source build is kept, and zstd 1.5.7 is
vendored under `ndkLibs/zstd` for the texture cache, with its BSD-3-Clause notice added to
`LICENSES.md`.

**Angrylion-Plus** gains the upstream work since 2021. The busyloop setting the fork had patched
in is now part of upstream, so that configuration remains available.

**Rice** gains the upstream fixes since 2019, including `OGLExtensions.cpp` (added to the ndk-build
source list) and the GLES `APIENTRY` definition it needs. The bundled `RiceVideoLinux.ini` and its
asset version are updated.

**Parallel** is deliberately untouched. The two-day upstream delta between our wrapper and the final
upstream commit is the single shutdown-crash fix, which the fork already applied as `e33cc4825`;
the custom scanout-fence and pipeline-cache patches remain. Only the `.gitrepo` provenance field
moves to `90e370f`.

## Verification

- **Builds:** x86_64 and arm64 debug builds compile and package.
- **Emulator (Android 14, x86_64):** GLideN64 and Rice render the test ROM with 8 MB RDRAM.
  Angrylion-Plus loads but cannot run on the emulator's swiftshader renderer (the GLES
  implementation is insufficient), so it was checked on hardware instead.
- **Retroid Pocket 6 (Android 13, Adreno 740):** F-Zero X (USA) runs in-race on GLideN64 and on
  Rice, and on **Parallel with the Turnip v26.3.0-R5 driver** (932 km/h, lap timing active).
  Angrylion-Plus reaches the N64 boot logo.
- **Parallel driver finding:** with the **stock Adreno driver**, Parallel freezes at the boot logo
  while the music continues. This is a pre-existing driver limitation, reproducible on the v342
  build and on the Red Magic 9S Pro as well; it is not caused by this plugin update. Parallel on
  Adreno needs a custom Turnip driver. The app keeps separate per-game driver settings; select the
  Turnip driver for the game (or globally) before starting Parallel.
- **Review:** independent read-only review of the provenance, fork patches and change scope:
  PASS.

Not checked for this release:

- The Red Magic 9S Pro could not be confirmed with Parallel: the stock driver freezes and the
  Turnip builds tried did not load in the debug install.
- The 64 MB RDRAM mode, hi-res texture packs, netplay, the N64DD and writable-cart persistence.
- The signed release APK on a physical device (the builds above are debug builds).

## Known problems

- **Parallel on Adreno needs a Turnip driver.** The stock driver freezes at the boot logo; this
  predates v343.
- Google Drive backup most likely does not work, as in v342.
- N64DD disk saves and writable-cart persistence were not re-tested on the current binary. Keep
  backups.
