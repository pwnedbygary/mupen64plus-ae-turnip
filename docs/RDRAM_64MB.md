# Opt-in 64MB RDRAM (homebrew)

## What it does
The core can expose 63MB of usable RDRAM for homebrew ROMs, behind a per-ROM opt-in. The N64 RDRAM address space is 64MB: 0x00000000-0x03EFFFFF is usable DRAM and 0x03F00000-0x03FFFFFF remains the RDRAM register block. Default retail games keep their 4MB/8MB RDRAM behavior.

## How to enable
Add `RDRAM64=True` to the ROM's entry in the `mupen64plus.ini` database the emulator reads (the per-ROM database in the app's data folder, matching the ROM by its existing GoodName/CRC/MD5 entry). The core parses the key like `WritableROM` and inherits it through `RefMD5`. Remove the key to return the ROM to the default 4/8MB behavior. No bundled database entry is shipped for homebrew; users add their own.

## Limits (why this is staged)
- **Interpreter only.** The dynamic recompilers map 8MB of RDRAM; the core forces a pure interpreter for a 64MB ROM and logs a warning. Expect much lower performance.
- **Save states are refused.** The M64P state format carries a fixed 8MB RDRAM payload; saving or loading a state with 63MB RDRAM is rejected with a log message.
- **Netplay is refused.** RDRAM size is not negotiated between peers, so a 64MB session cannot start on netplay.
- **RSP and plugin buffers stay below 16MB.** The RSP core DMA mask widens with the mode, but the RSP HLE/Parallel-RSP and video plugins assume 16MB/power-of-two sizes; the GFX plugin is told 64MB through `GFX_INFO.RDRAM_SIZE` so its masks stay valid, while the RSP plugins should keep their code/data below 16MB. RetroAchievements memory reads are capped at 16MB. The reported size comes from `g_rdram_gfx_size`, which `init_rdram()` sets before `gfx.romOpen()`; v341 briefly reported 0 here, which is fixed in v342.
- **Memory footprint.** The memory base reserves a 64MB RDRAM slot unconditionally, adding ~48MB to the fallback compressed base allocation (the 512MB full base is unchanged in size). Low-memory 32-bit devices may fail the compressed allocation.

## Verification
Host coverage: the existing big-ROM, save-state, RA-memory and cart-save bounds suites pass, including the new 63MB layout and save-state refusal checks (`tools/test-big-rom-bounds.sh`, `tools/test-savestate-load.sh`, `tools/test-ra-memory.sh`, `tools/test-cart-save-bounds.sh`). The v342 fix adds a host check that `init_rdram()` reports 8MB, 64MB and 4MB to the GFX plugin; it runs as part of `tools/test-big-rom-bounds.sh`. Emulator verification: on a local Android 14 (x86_64) emulator with a debug build, a libdragon test ROM with `RDRAM64=True` passed cross-checked reads and writes at 8, 16, 32 and 63 MB (`RDRAM64 RESULT: 4/4`); the same ROM at the default 8 MB, with a forced interpreter profile, failed all four (`0/4`). Not run on physical hardware.