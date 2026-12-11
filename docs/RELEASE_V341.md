# v341 — Large ROMs, controller navigation in the in-game menu, opt-in 64 MB RDRAM

This release collects the six pull requests merged since v340 (#59 to #64). Four change the app:
ROMs larger than 64 MB open again; the in-game menu takes D-pad and analog stick focus again on
landscape controllers; homebrew can opt in, per ROM, to 63 MB of usable RDRAM on the interpreter;
and the RetroAchievements status notes record what still waits on RetroAchievements' approval. The
other two (#62, #64) change the repository's instructions for development agents and do not affect
the app.

Version code **341**, version name **3.0.341** plus the build commit hash. Package
`org.mupen64plusae.turnip.pwnedbygary`, signed with the same release identity as v340, so it
updates an existing signed release in place; it does not replace the separate `.debug` beta or
transfer that beta's private saves.

## Update check

The in-app update check compares the number in the latest release's tag with the app's version
code. Tag v341 carries the number 341, one above v340's version code 340, so v340 installs are
offered v341. Builds with version code 341 are offered nothing newer until the next release.

## Large ROMs

- **ROMs larger than 64 MB open again** (#56). Loading a ROM copied the whole file through the
  Java heap, so a file over roughly 64 MB failed with "Failed to open ROM file for reading". The
  file is now streamed into native memory, and the core opens it as before.
- Checked on a local Android 14 (x86_64) emulator with a debug build: a 128 KiB homebrew test ROM
  padded with zeros to 65 MiB and to 96 MiB opened and started the core, which logged their sizes
  (`68157440` and `100663296` bytes) with no open failure.
- This fixes opening the file; it does not claim that a game can use data above the N64's 64 MB
  cartridge window. In the padded test, the ROM's own debug output was not observable above
  64 MiB because the larger cartridge mapping covers the emulated IS-Viewer page.

## In-game menu and controllers

- **D-pad and analog stick navigation** (#57). Since v339, opening the in-game drawer left focus on
  the game view, so a physical controller could not move through the menu on landscape Android
  consoles. The sidebar list now takes focus when the drawer opens and when the game resumes.
- Checked on the same emulator with a debug build: after Back opened the drawer, the sidebar
  (`id/gameSidebar`) reported itself focused and the D-pad key events were delivered to it. Not
  checked: a physical gamepad or analog stick.

## Optional 64 MB RDRAM for homebrew

- **Per-ROM opt-in** (#58). Add `RDRAM64=True` to a game's entry in the `mupen64plus.ini` database
  the emulator reads (the per-ROM database in the app's data folder). The key is parsed like
  `WritableROM` and inherited through `RefMD5`; remove it to return the game to the default 4/8 MB.
  No bundled database entry ships for homebrew, so users add their own.
- **What the mode gives.** 63 MB of usable RDRAM: the N64's 64 MB RDRAM address space keeps its
  top 1 MB as the register block, as the hardware does.
- **Interpreter only.** The dynamic recompilers map 8 MB of RDRAM, so the core forces the pure
  interpreter for a 64 MB game and logs a warning. Expect much lower performance.
- **Not supported in this mode.** Save states are refused: the M64P state format carries a fixed
  8 MB RDRAM payload. Netplay is refused because RDRAM size is not negotiated between players.
  RSP and plugin buffers should stay below 16 MB, and RetroAchievements memory reads are capped at
  16 MB. The memory base reserves a 64 MB slot, which adds about 48 MB to the fallback compressed
  allocation; low-memory 32-bit devices may fail it.
- **Checked.** Host tests cover the 63 MB layout and the save-state refusal. On the emulator, with
  `RDRAM64=True`, the core logged 31 RDRAM modules for 63 MB and the pure interpreter, and a
  libdragon test ROM passed cross-checked reads and writes at 8, 16, 32 and 63 MB
  (`RDRAM64 RESULT: 4/4`). The same ROM at the default 8 MB, with a forced interpreter profile,
  printed `0/4`.

## RetroAchievements

- **Status recorded** (#15). This release changes no RetroAchievements behavior. The code fixed in
  v340 still applies: achievements unlock, hardcore blocks fast-forward, slow motion, frame
  advance, audio sync, save-state loads, cheats and built-in game fixes, and the in-game menu lists
  the game's achievements. Hardcore unlocks are still recorded as casual until RetroAchievements
  approves this app's client; that approval and a device-verified hardcore unlock remain pending.
  The status notes now record this and correct the older description of the speed lock: only
  exactly 100% is allowed, so slow motion is refused as well as fast-forward.

## Tests and documentation

- New host tests for the 63 MB RDRAM layout and the refusal of save states in that mode (#58).
- `docs/RDRAM_64MB.md` records how to opt in, the mode's limits, and the emulator result above.
- #62 and #64 update `AGENTS.md` for development agents; they do not change the app.

## Known problems

- **Google Drive backup most likely does not work**, as in v340. The package and signing key have
  no Google client registered, so **Sign in to Google drive** does nothing and **Download Google
  Drive backup** opens a window that closes at once. The app shows no message when Google's sign-in
  screen fails. **Sign out of Google drive** says "Signed out of Google Drive" whether or not an
  account is signed in.
- As in v340, N64DD disk saves (custom tracks and machines) across a restart and the writable-cart
  `.cart_ram` persistence were not re-tested on the current binary. Keep backups.

## Verification

The checks named above ran on a local Android 14 (x86_64) emulator with debug builds of master
(d6d59f4f4), not on this release build and not on physical hardware.

- **Large ROMs:** 65 MiB and 96 MiB padded ROMs opened and the core started with their sizes
  logged and no open failure.
- **In-game menu:** the drawer opened with the sidebar focused and received D-pad key events.
- **64 MB RDRAM:** with `RDRAM64=True`, 31 modules for 63 MB and the pure interpreter, and the test
  ROM passed 4 of 4 sizes; at the default 8 MB with a forced interpreter profile it passed 0 of 4.

Not checked for this release:

- A physical gamepad or analog stick on Android console hardware.
- A Turnip driver or Adreno GPU; the emulator uses the system graphics driver.
- Netplay or save states in 64 MB mode beyond the host tests.
- A ROM larger than 64 MB whose game actually uses data above the cartridge window.
- This release APK on a device. CI builds it from the same master source; the checks above used
  debug builds.
