# v342 — Hotfix for the v341 game-launch crash

v341 could close the app as soon as a game started on some video plugins. This release fixes
that regression. It changes the core's video-plugin handshake and its regression test; the UI,
the ROM database and the opt-in 64 MB RDRAM feature are otherwise unchanged.

Version code **342**, version name **3.0.342** plus the build commit hash. Package
`org.mupen64plusae.turnip.pwnedbygary`, signed with the same release identity as v341, so it
updates an existing signed release in place.

## What broke

v341 moved the RDRAM size given to video plugins into a static variable filled in
`plugin_start_gfx()`. That function runs when the plugins are attached, before the core
initializes its memory devices, so the value was 0. GLideN64, Parallel and Angrylion-Plus read
`GFX_INFO.RDRAM_SIZE` later, in `RomOpen()`, and received 0: GLideN64 turns that into a 4 GB
address mask, and Parallel tries to import a zero-size RDRAM. Starting a game on those renderers
then crashed or exhausted memory. Glide64mk2, gln64 and Rice do not read the value, which is why
the v341 checks with the default profile passed.

## The fix

The core now reports the size from `g_rdram_gfx_size`, which `init_rdram()` fills during device
initialization, before `gfx.romOpen()`. The default 4 MB and 8 MB modes report their real size;
the opt-in `RDRAM64=True` mode reports the full 64 MB address slot, as v341 intended, so plugin
address masks stay valid. `tools/test-big-rom-bounds.sh` now links `rdram.c` and checks
8 MB → 8 MB, 63 MB → 64 MB and 4 MB → 4 MB.

## Verification

- **Host:** `tools/test-big-rom-bounds.sh` passes, including the new size checks.
- **Emulator (Android 14, x86_64, debug build):** the v341 release APK with the GLideN64 profile
  died at game start (the emulation process reached 1.8 GB RSS and was killed); this build with
  the same profile ran the test ROM and rendered its logo, with the core logging 4 RDRAM modules
  for 8 MB.
- **Physical device:** a Red Magic 9S Pro (Android 16) with a debug build of this fix launched
  Cruis'n USA (USA) (Rev 2) on GLideN64 and reached the game's controller notice screen.
- **Review:** independent read-only review of the five-file change returned PASS.

Not checked for this release:

- A Turnip/custom Vulkan driver; the physical device run used the system driver.
- Parallel and Angrylion-Plus on physical hardware.
- The Retroid Pocket 6.
- Netplay, save states in 64 MB mode, and the retail release APK on a device.

## Known problems

The v341 notes still apply: Google Drive backup most likely does not work, and N64DD disk saves
and writable-cart persistence were not re-tested on the current binary. Keep backups.
