# v344 — Junkrunner 64: from not booting to fully working

This release makes the libdragon/tiny3d homebrew game **Junkrunner 64 v3.2.1** boot, render cleanly and play at 60 FPS on a Retroid Pocket 6 (Android 13, Adreno 740, Turnip `v27.0.0-R3`) with Parallel RDP, `rsp-parallel` and the ARM64 dynarec.

Version code **344**, version name **3.0.344** plus the build commit hash. Package
`org.mupen64plusae.turnip.pwnedbygary`, signed with the same release identity as v343, so it
updates an existing signed release in place.

## Why this game exposed so many issues

Junkrunner 64 is built with **libdragon** and **tiny3d**. It uses libdragon-specific MI/RSP/RDP behavior, executes stage-3 boot code from the cartridge, drives rendering from RSP microcode (`rspq`, tiny3d), and uses VADPCM audio mixing. It also stresses Parallel RDP, VI scanout, and CPU/RDP coherency in ways most commercial titles do not.

The result on the RP6 was a chain of independent failures: a boot-time memory check failure, an RSP queue interrupt timeout, depth/color and audio corruption, Turnip shader miscompilation banding, text-box tile flicker, and cutscene geometry dropouts.

## Fixes

### Boot: MI repeat-mode native-word fill + dynarec fixes

- `rdram.c` / `rdram.h`: Implemented MI repeat-mode fill with correct native-word pattern and masked tail word; added MI_MODE bit 7 handling with 64-bit store hold/pair logic, wired through `init_rdram(&dev->mi)`.
  - Root cause: the old path wrote big-endian raw bytes into the little-endian host `uint32_t` RDRAM array, so libdragon's direct read saw `0x78563412` instead of `0x12345678` and tripped `hw_memset_broken`.
- `new_dynarec`:
  - Added cartridge ROM fetch domain `0xb0000000–0xb4000000` for libdragon’s stage-3 execution.
  - Added `kseg64_fixup` for 64-bit kseg0/kseg1 effective addresses.
  - Fixed BxxZAL link writes on the taken path only.
  - Fixed shift-immediate handling when `rs1 == 0`.

### Gameplay: RSP SINT, nested exceptions, dynarec links

- `rsp_core`: Latch the SP interrupt when the tiny3d overlay completes with `SP_STATUS SIG5|SIG7` and no MI SINT, so `rspq_wait` no longer times out; keep TASKDONE set; reset `rsp_sint_pending` on save-state load.
- `cp0` / `interrupt`: Only update EPC/Cause.BD on the first exception (EXL guard); touch only Cause IP bits in `check_interrupt`; clear `Cause.ExcCode` when an interrupt is delivered.
- `new_dynarec`: Guest link stores now mirror into the guest shadow register; force in-order compilation for libdragon’s LZ4 decoder range `0x80073d20–0x80074380`; reload CSREG after `mtc0 Status`.
- `rdp_core`: Gate the SYNC_FULL DP interrupt on libdragon’s SP SIG1 signal.

### Turnip small-type shader workaround

- Turnip/Mesa Adreno miscompiled Parallel RDP’s 8/16-bit integer arithmetic shader variants, causing sky triangle seams and horizontal texel-row banding.
- Detect Turnip via `VK_EXT_driver_properties` driver name/info (case-insensitive) with a device-name fallback, and disable small type shader variants unless `PARALLEL_RDP_SMALL_TYPES` explicitly forces them on.

### Depth bands, neon colors, garbled audio

- `rsp-parallel` internal RSP DMA now implements unconditional Ares/hardware semantics: latched SP bank, 12-bit offset wrap, full round-up-8 row length without the legacy bank clamp, 8-byte aligned skip between rows only, and final registers reflecting the latched bank / 24-bit DRAM address. Fixes `rdpq_clear_z` DMEM-bank crossings corrupting depth/color rows.
- RSP vector load/store operations in `ls.cpp` aligned with pinned Ares byte/lane semantics:
  - SUV element-field path fixes tiny3d second-vertex colors (neon patches).
  - LQV with nonzero element fields fixes libdragon’s VADPCM mixer predictor; it had written past the vector register and garbled audio.
- Tests and docs updated, including `docs/P01_DMA_POLICY_LEDGER.md` §9.

### Text-box tile flicker + FPS readout

- Turnip v27.0.0-R3 (Mesa 26.99.99) corrupts unrelated GPU allocations when copying from tiled/UBWC VI scanout images, causing intermittent 8×8 tile/column flicker in text boxes while Parallel RDP renders.
- Detect affected Turnip and create final VI scanout targets (scale, downscale, deinterlace) as linear host-cached images, with the original tiled path as fallback and a one-time log if linear creation fails.
- Widen FPS reporting to 60 core swaps and 60 rendered shader frames, and round shader FPS so a 30 Hz-logic/60 Hz-VI game reports steady 60 FPS instead of 57/63 jitter.

### Bed-cutscene geometry dropouts

- Parallel RDP’s asynchronous path (`SynchronousRDP = 0`) races RDRAM/renderer coherency on Turnip and intermittently drops geometry (bed/character) in Junkrunner’s bed cutscene.
- Native plugin default is `SynchronousRDP = 1`, but Android `ParallelRdpPrefs` defaulted `parallelSynchronousRDP` to `False` and overwrote it.
- Default `parallelSynchronousRDP` to `True` in `ParallelRdpPrefs.java` and `profile_emulation.xml`; profiles that explicitly saved `False` keep async mode.

## Verification

On a Retroid Pocket 6 (Android 13, Adreno 740, Turnip `v27.0.0-R3`, `R4300Emulator = 2` Dynamic Recompiler, `mupen64plus-rsp-parallel`, `mupen64plus-video-parallel`):

- **Build:** `./gradlew --no-daemon assembleDebug` passed (all ABIs); `./gradlew --no-daemon testDebugUnitTest` passed.
- **Host RSP tests:** `tools/test-dd-dma-transfer.sh` (policy off/on), `tools/test-dd-policy.sh`, `tools/test-dd-rsp-mac.sh`, `tools/test-dd-dynarec-boundary.sh` passed.
- **Audio:** captured device PCM matches reference MP3 decode at 40–62 dB SNR.
- **Rendering:** clean title/desert/garage/gameplay; no sky seams, depth bands, neon patches, or text-box tile flicker.
- **Text-box flicker:** 8 s and 12 s screen recordings, 0 corrupted frames.
- **Bed cutscene:** 8 s recording, 478 frames, 0 corrupted frames; max dark-region fraction dropped from `0.607` (pre-fix, 34 corrupted frames) to `0.106`; steady 60 FPS.
- **New Game intro:** dialogue text box static/clean; bed cutscene 718 frames analyzed with 0 corrupted frames and steady 0.029 dark-region fraction.
- **Gameplay:** New Game and 3D gameplay at 59–60 FPS sustained; no `FATAL`, `SIGILL`, or `SIGSEGV`.
- **Argosy/RomM user flow:** updated server release v3.2.1 (`junkrunner64-3.2.1.z64`, MD5 `98781be45ef8ea6e5e4acb1371dd7423`), synced library in Argosy, downloaded the v3.2.1 zip via Options → Files → Download, set the per-game emulator to Mupen64Plus Turnip, removed the stale v3.1 zip, and launched directly from Argosy (`content://` FileProvider zip → Mupen extraction → dynarec). Verified 60 FPS title, New Game intro, bed cutscene, and desert gameplay with no crashes.
- **Regression:** Mario Tennis (USA) boots/runs at 56–60 FPS without regressions.
- **Independent read-only reviews:** PASS for each change.

## Notes and known problems

- The old v3.1 ROM has separate pre-existing issues against the dynarec (a `DADDIU` spilled-source translation bug followed by an older libdragon audio/mixer exception). v3.2.1 is the supported release and is fully verified above.
- Parallel on Adreno still needs a custom Turnip driver; the stock driver freezes at the boot logo (pre-existing, as in v343).
- Google Drive backup most likely does not work, as in v343.
- N64DD disk saves and writable-cart persistence were not re-tested on the current binary. Keep backups.
