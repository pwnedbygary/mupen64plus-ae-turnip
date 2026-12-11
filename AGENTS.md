# AGENTS.md — Mupen64Plus-AE Turnip Edition

> **Repository:** `pwnedbygary/mupen64plus-ae-turnip`  
> **Package ID:** `org.mupen64plusae.turnip.pwnedbygary` (debug builds use `.debug` suffix)  
> **Scope:** Authoritative operating manual for LLM coding agents performing edits, reviews, refactors, upstream cherry-picks, and release preparation in this repository.

---

## 1. Mission & Core Operating Principles

1. **Preserve fork identity and stability.** This repository is a modernized fork of Mupen64Plus-AE featuring custom Turnip GPU driver loading (via `libadrenotools`), N64DD + `WritableROM` persistence, RetroAchievements (`rcheevos`) with hardcore enforcement, an updated `mupen64plus-core`, and a custom Glassmorphic/Neon UI engine. Never regress fork-specific features when pulling upstream fixes or refactoring.
2. **Evidence over assumption.** Read the relevant source files, build scripts, and recent release docs (`docs/`) before proposing or applying edits. Never guess JNI signatures, Gradle properties, `mupen64plus.ini` keys, or native ABI flags.
3. **Minimal, surgical diffs.** Change only what is required for the task. Do not perform unrequested formatting sweeps, renames, or unrelated refactors—especially inside vendored C/C++ trees (`mupen64plus-core`, `adrenotools`, video/RSP plugins).
4. **Strict verification honesty.** Always distinguish what was **compiled**, **unit-tested on host**, **verified under QEMU**, **inspected by code reading only**, and **tested on physical Android hardware**. Never claim device-level verification unless a human or connected device actually ran the test.
5. **Local/shared-device rules.** If the user or environment defines a global shared-device rule (e.g., ADB device locking or shared test hardware coordination), obey it before running any `adb` install, logcat, or instrumentation command.

---

## 2. Repository Map & Toolchain

### Build Prerequisites
- **JDK:** 17
- **Android SDK:** Platform 34 (`targetSdk 34`, `minSdk 23`), Build Tools `34.0.0`
- **NDK:** `26.1.10909125`
- **CMake:** `3.22.1`
- **Target ABIs:** `arm64-v8a` (primary, required for Turnip), `armeabi-v7a`, `x86`, `x86_64`

### Build & Emulator Environment (cachy-pwn)
- **JDK:** Temurin `17.0.21.1` at `~/.local/jdk17`
- **Android SDK:** `~/.local/android-sdk` — Platform 34, Build Tools `34.0.0`, NDK `26.1.10909125`, CMake `3.22.1`
- **Gradle wrapper:** `8.4`
- The repository lives on a **noexec mount**; run builds and emulator work from worktrees under `/tmp/opencode`.
- Debug build command:
  ```bash
  JAVA_HOME=$HOME/.local/jdk17 ANDROID_HOME=$HOME/.local/android-sdk ANDROID_SDK_ROOT=$HOME/.local/android-sdk PATH=$HOME/.local/jdk17/bin:$PATH bash ./gradlew --no-daemon assembleDebug
  ```
- Emulator verification runs locally on cachy-pwn. Report honestly what was compiled, host-tested, emulator-tested, or only read (see §1 and §8).

### Module Architecture

| Path | Responsibility | Change Sensitivity |
| :--- | :--- | :--- |
| `app/` | Android app, Glassmorphic/Neon UI & 27 themes, Turnip driver manager, RetroAchievements UI/JNA client, gallery, `RomDatabase.java`, preferences | Medium–High |
| `ae-bridge/` | JNI/native bridge between Android layer and `mupen64plus-core` (including video-extension hooks) | High (ABI/JNI boundary) |
| `adrenotools/` | Vendored `libadrenotools` (BSD-2-Clause) and `bcenabler_patch.h` for custom Vulkan driver loading | High (driver crash risk) |
| `build_common/` | Shared Gradle configuration and release version metadata (`versionCode`, `versionName`) | High (release & update checker) |
| `mupen64plus-core/` | Forked N64 emulator core (upstream fixes, N64DD, `WritableROM`, `rcheevos`, 256 MB ROM limit, 16 MB RDRAM) | Critical |
| `mupen64plus-video-parallel/` | ParaLLEl Vulkan renderer (Turnip target, on-disk `VkPipelineCache`, bounded 100 ms scanout fence wait) | High |
| `mupen64plus-video-gliden64/` | GLideN64 video plugin (builds FreeType 2.15.0 from source) | High |
| `mupen64plus-video-gln64/`, `mupen64plus-video-rice/` | Legacy video plugins | Medium |
| `mupen64plus-audio-android/` | Android audio plugin (builds SoundTouch 2.4.1 from source) | Medium |
| `mupen64plus-input-android/`, `mupen64plus-input-raphnet/` | Input plugins | Medium |
| `mupen64plus-rsp-cxd4/`, `mupen64plus-rsp-hle/`, `mupen64plus-rsp-parallel/` | RSP plugins | High |
| `miniupnp-bridge/` | Netplay networking stack (`SDL_net`, `miniupnpc`, `libnatpmp` built from source) | Medium |
| `docs/`, `doc/`, `fastlane/` | Release notes (`RELEASE_V*.md`), device verification logs, store metadata | Low |
| `LICENSES.md`, `replit.md` | Third-party license notices and architecture/dev notes | Medium (keep in sync) |

---

## 3. Non-Negotiable Technical Invariants

Every edit and review **must** preserve these invariants unless the user explicitly instructs changing one:

### 3.1 Emulator Core (`mupen64plus-core`)
- **No fast math on the core:** Keep `-ffast-math` disabled for `mupen64plus-core`. Floating-point NaN comparisons in the interpreters must remain IEEE-compliant.
- **Memory & bounds safety:** All SRAM, FlashRAM, RDRAM, save-state, and `WritableROM` reads/writes/DMA transfers must be bounds-checked. Reject malformed Project64 save states (invalid RDRAM sizes) or M64P save states with unterminated event lists rather than reading/writing past buffers.
- **Save-state compatibility & integrity:** Write version `1.9` save states while maintaining `1.8` load compatibility. Copy save-state fields using alignment-safe, processor-independent operations. Check file write **and** close errors so failed writes never freeze emulation or overwrite a valid Resume auto-save with a truncated file.
- **Fork-specific core capabilities:** Preserve 256 MB ROM support, 16 MB RDRAM, Controller Pak isolation for players 2–4, Transfer Pak Game Boy trailing data preservation (e.g., RTC/clock bytes), and upstream dynamic recompiler uncached-memory handling.
- **N64DD & `WritableROM` separation:**
  - `WritableROM=True` is strictly opt-in per ROM in `mupen64plus.ini` and must remain independent of N64DD activation.
  - Never mutate the user's original ROM file on disk. Persist modified bytes in `<game-name>.cart_ram` with region metadata in `<game-name>.cart_ram.idx`.
  - Merge overlapping or adjacent index intervals while preserving unwritten gaps so original ROM bytes are never zeroed out on reload.
  - Preserve explicit cartridge-first combo boot and per-game N64DD policy.
- **Multi-ABI parity:** Never break 32-bit builds (`armeabi-v7a`, `x86`) when modifying pointer arithmetic, `size_t`/integer widths, or zip/save-state I/O.

### 3.2 Turnip GPU Drivers & ParaLLEl Vulkan
- **Automatic fallback:** Custom Turnip drivers apply to `mupen64plus-video-parallel` on `arm64-v8a` Android 9+ Adreno devices. If `libadrenotools` fails to load a custom driver, the app **must** fall back cleanly to the system Vulkan driver without crashing.
- **Driver package validation:** Enforce standard `AdrenoToolsDrivers` zip validation (`meta.json` + driver `.so`) and reject incompatible drivers on import.
- **Per-game override & caches:** Preserve per-game driver selection (including "force stock driver"), on-disk `VkPipelineCache` persistence, and the bounded 100 ms scanout fence wait (skip frame with rate-limited warning rather than hanging).

### 3.3 RetroAchievements (`rcheevos`)
- **Hardcore enforcement is strict:** In hardcore mode, deny save states, state slots, GameShark/cheats, fast-forward, frame advance, and audio sync. Resumed games and netplay must drop to casual mode.
- **No false UI feedback:** When hardcore mode denies an action (or a user cancels a confirmation dialog), skip overwrite prompts, perform no state mutation, and never toast/announce a save or load that did not occur.
- **Native/JNA parity:** Any signature change in `upstream/src/api/ra_glue.c` or `api_export.ver` must be mirrored immediately in the Java JNA bindings.

### 3.4 ROM Database & Cover Art
- **Revision bump required:** Whenever `mupen64plus.ini` is edited, increment the bundled database revision so existing installations re-extract and refresh it on next launch.
- **Cover art naming contract:** Preserve the `GoodName` normalization rule in `RomDatabase.java` (text before first `" ("`, trimmed, stripping `'`, `.`, `!`, collapsing non-`[A-Za-z0-9_]` runs to `_`) so lookups against `pwnedbygary/mupen64plus-ae-turnip-coverart` stay intact.

### 3.5 UI, Theming & Lifecycle
- **No stacked recreation crashes:** `Gallery` and `Game` activities handle orientation changes in place. Never trigger stacked `activity.recreate()` loops on theme quick-switch or rotation; keep system-bar draw-behind behavior and avoid stale service broadcasts.
- **Theme consistency:** New dialogs, popups, and menu rows must respect the active runtime theme (27 presets + custom accents, Glass Opacity, Card Glow) and update immediately on preset change.
- **Gamepad accessibility:** Dialogs and settings screens (including the color picker) must remain operable via controller (`A`/`Start` confirm, `B` cancel).
- **Title layout:** Preserve `StaticLayout`/`FontMetricsInt` programmatic measurement so multi-line romhack titles render without clipping.

### 3.6 Privacy, Permissions & Licensing
- **Zero telemetry / clean logs:** No ads, no analytics, and **never** log user email addresses, IP addresses, session tokens, passwords, or device names.
- **Optional hardware declarations:** Keep Wi-Fi, fake touch, sensors, and portrait orientation declared as optional in `AndroidManifest.xml` (`android:required="false"`), and guard Wi-Fi/netplay code paths against devices without Wi-Fi (e.g., Ethernet-only Android TV).
- **License hygiene:** Whenever adding, removing, or upgrading a vendored/source-built library (e.g., FreeType, libpng, SoundTouch, SDL_net, miniupnpc, libnatpmp, rcheevos, libadrenotools) or bundled artwork, update `LICENSES.md` in the same change.

---

## 4. Idempotence Standards

All agentic workflows, code paths, scripts, and file edits in this repository must be **idempotent**—running the same step, migration, build, or state transition twice must produce the same result as running it once without duplicating data, corrupting files, or failing unexpectedly.

### 4.1 Agent Workflow & Patch Idempotence
- **Re-runnable edits:** Before adding an include, Gradle dependency, manifest permission, `mupen64plus.ini` entry, or license block, check whether it already exists. Update in place rather than appending duplicates.
- **Re-runnable helper scripts:** Any shell or Python script written for codegen, ROM database updates, or asset checks must:
  - Create directories with `mkdir -p` / `exist_ok=True`.
  - Write outputs atomically (write to temp file in same directory, then rename) so interrupted runs never leave half-written files.
  - Produce deterministic output (stable sorting, consistent line endings) so re-running yields a zero-diff `git status`.
- **Clean build hygiene:** Never rely on stale `.gradle/`, `build/`, or `.cxx/` state. Do not commit generated artifacts (especially `.cxx/` under `adrenotools/` or native modules).

### 4.2 Runtime & Storage Idempotence
- **ROM database extraction:** Refreshing `mupen64plus.ini` on version bump must cleanly replace the extracted database without duplicating entries or wiping user per-game overrides.
- **`WritableROM` index merging:** Applying overlapping or repeated writes to `<game-name>.cart_ram.idx` must converge to canonical merged non-overlapping intervals; re-loading the same `.cart_ram` + `.cart_ram.idx` onto the original ROM must produce byte-identical memory every time.
- **Turnip driver import & extraction:** Re-importing the same driver zip or re-extracting on startup must overwrite cleanly into a deterministic internal path (or validate hash/version and no-op) without leaving orphaned `.so` files or duplicate driver list entries.
- **Vulkan pipeline cache:** Reading a missing, stale, or driver-mismatched `VkPipelineCache` must gracefully recreate it without failing launch.
- **Save-state & config writes:** Write to a temporary file and atomically replace on verified `fflush`/`fsync`/`close` (or preserve the prior valid file on error) so a failed write never corrupts existing user data.
- **Broadcasts, listeners & lifecycle hooks:** Register/unregister receivers and lifecycle callbacks symmetrically so repeated `onResume`/`onConfigurationChanged`/theme-switch cycles never register duplicate listeners or trigger duplicate work.

---

## 5. Step-by-Step Editing Workflow

Follow this sequence for every non-trivial task:

1. **Discover & Scope**
   - Inspect `git status` and recent `git log -n 10 --oneline` to understand current branch state and commit style.
   - Read all target files **and** their immediate callers/bindings (e.g., Java caller + JNI wrapper in `ae-bridge/` + C implementation in `mupen64plus-core/`).
   - Check `docs/` for relevant release notes or known issues (e.g., `docs/RETROACHIEVEMENTS_REMAINING_ISSUES.md`, latest `docs/RELEASE_V*.md`).
2. **Plan Before Writing**
   - Identify affected ABIs, Gradle modules, JNI/JNA boundaries, save/state formats, and `mupen64plus.ini` or `LICENSES.md` impacts.
   - Verify whether any existing host tests cover the area or if new regression checks should be added.
3. **Implement Surgically**
   - Apply minimal, idiomatic edits matching the surrounding code style (Java in `app/`, C/C++ in native modules, Groovy/CMake in build files).
   - Remove any temporary diagnostic tracing, verbose debug hooks, or snapshot dumps before finalizing (never ship investigation scaffolding in production code).
   - Keep `versionCode`, `versionName`, and `fastlane/` metadata untouched unless the task explicitly asks for a release bump.
4. **Verify Locally**
   - Run the narrowest relevant build/test first, then broader verification:
     ```bash
     # Debug APK build (all configured ABIs)
     ./gradlew assembleDebug

     # Host JVM unit tests (if present/applicable)
     ./gradlew testDebugUnitTest

     # Lint / static checks when modifying app resources or manifest
     ./gradlew lintDebug
     ```
   - Inspect `git diff` and `git status` to confirm zero untracked build artifacts (`.cxx/`, `.apk`, temporary logs) and zero unintended edits.
5. **Report Clearly**
   - Summarize what changed and why.
   - List exact commands run and their outcomes.
   - Explicitly state what was **not** tested (e.g., physical Adreno GPU Turnip loading, two-device netplay, UPnP router path, or save/reopen on device).

---

## 6. Code Review Checklist (Self-Review & PR Review)

Before finishing any edit or approving a diff, audit against every applicable item:

### Correctness & Native Safety
- [ ] **Bounds & integer safety:** No buffer overflows, unchecked `memcpy`, signed/unsigned truncation, or unaligned accesses in C/C++ across 32-bit (`armeabi-v7a`, `x86`) and 64-bit (`arm64-v8a`, `x86_64`).
- [ ] **Compiler flags:** `-ffast-math` remains **off** for `mupen64plus-core`.
- [ ] **JNI / JNA contract:** Every native symbol name, parameter type, struct layout, and `api_export.ver` entry matches Java callers exactly.
- [ ] **Error handling:** File I/O (`fopen`/`fwrite`/`fclose`), Vulkan/driver init, and network calls handle failure without freezing emulation or corrupting saves.

### Fork Features & Compatibility
- [ ] **Turnip fallback:** Custom driver failure falls back to system Vulkan cleanly; per-game "force stock driver" still works.
- [ ] **RetroAchievements:** Hardcore mode blocks states, cheats, fast-forward, and frame advance; denied actions produce no false confirmation and no state mutation.
- [ ] **Saves & ROMs:** Original ROMs are never modified; `WritableROM` index merging preserves gaps; v1.8 save states still load; `.debug` vs. release package IDs stay isolated.
- [ ] **ROM database:** Any `mupen64plus.ini` edit includes a database revision bump and preserves cover-art `GoodName` normalization.

### UI, Privacy & Release Hygiene
- [ ] **UI & lifecycle:** No stacked `recreate()` calls; rotation handled in place; dialogs themed and gamepad-navigable.
- [ ] **Privacy:** No emails, IPs, tokens, or device names logged; no analytics/ads introduced.
- [ ] **Hardware features:** Optional hardware flags in `AndroidManifest.xml` remain optional.
- [ ] **Licensing & repo cleanliness:** `LICENSES.md` updated for any dependency/asset change; no `.cxx/` artifacts, keystores, or secrets staged.
- [ ] **Release alignment (release commits only):** `versionCode`, `versionName`, git tag, `build_common/`, `docs/RELEASE_V*.md`, and `fastlane/` all match so the GitHub update checker never offers a stale or self-referential update.

---

## 7. Upstream Cherry-Picking Protocol

When backporting commits from upstream `mupen64plus-core` or plugins:

1. **Record provenance:** Include the upstream commit SHA and summary in the commit message or PR description.
2. **Audit against fork deltas:** Check every hunk against this fork's customizations (save naming, `rcheevos`, N64DD cart-first boot, `WritableROM`, 256 MB ROM limit, 16 MB RDRAM, `ae-bridge` hooks).
3. **Check save-state and netplay impact:** If a backport alters save-state structs or core timing/determinism, document the exact version compatibility (`1.8` vs. `1.9`), memory footprint delta, and netplay version requirement in `docs/RELEASE_V*.md`.
4. **Never blindly accept upstream build-system changes** that re-enable `-ffast-math`, drop 32-bit Android ABIs, or replace source-built libraries with prebuilt binaries.

---

## 8. Prohibited Actions

Agents must **never**:
- Commit `.cxx/`, `build/`, APKs, keystores, signing passwords, or RetroAchievements credentials/tokens.
- Run destructive git commands (`git reset --hard`, `git push --force`, `git clean -fdx`) without explicit user approval.
- Modify or delete user save files, ROMs, or release signing identities.
- Ship temporary diagnostic hooks, frame-dumping code, or verbose per-frame logging in release branches.
- Claim a change was "verified on device" or "works on Turnip/Adreno" when only host compilation or static review was performed.
- Silently disable tests, suppress compiler warnings globally, or bypass hardcore-mode guards to make a change pass.
- Run more than one Qwen4 job concurrently against a single PolyStrata server (see §9).
- Mix requested `AGENTS.md` updates into a `fix/...`/`feat/...` issue branch; such updates get their own `docs/...` branch and commit.

---

## 9. Agent Orchestration & Local Models

- **Division of labor:** the orchestrating agent plans, dispatches work, judges proof, commits, pushes, and talks to the user. Local Qwen4 agents do the grunt work (implementation) and the independent review work.
- **Providers:**
  - `strata` — cachy-llm PolyStrata at `http://192.168.1.254:8080/v1` (**preferred**)
  - `strata-local` — cachy-pwn PolyStrata at `http://127.0.0.1:8080/v1` (acceptable; used for work that must run on that machine)
  - Model: `qwen4-35b-a3b-gsq-rco-iq3_xxs`
- **Single-slot servers:** each PolyStrata server runs **one request at a time** (`total_slots = 1`; `strata-poly` v1 refuses `--batch > 0` together with `--basinkv`). Run strictly ONE Qwen4 job per server at a time. One job on cachy-llm and one on cachy-pwn may run concurrently; never more than one in flight per machine. Extra requests only queue on the slot, thrash the conversation cache, and stall every job — do not spawn parallel agents on the same server.
- **Context limits & stalls:** if a worker nears its context limit or stalls, interrupt it (`session.interrupt`) and start a fresh session with the task restated and an instruction to keep context lean. Worktree state persists across sessions.
- **Branch & worktree discipline:** every agent that edits files works on its own `fix/...` or `feat/...` branch in its own worktree — never on `master` or another issue's branch. Requested updates to this `AGENTS.md` file get their own `docs/...` branch and commit, separate from issue branches — never mixed into a `fix/...`/`feat/...` branch.
- **Independent review before every commit:** per `docs/DEVELOPMENT_PROCESS.md`, a separate Qwen4 agent performs a read-only review of the exact snapshot (base revision, intended paths, diff, and file hashes). The commit message records the verdict and the snapshot hashes. Stage explicit paths only; push non-force.
- **Worker contract (avoid loops):**
  - Hand each worker a bounded, verifiable task: exact files, line anchors and the exact patch or code snippet when the change is mechanical. Never ask a worker to explore the codebase.
  - Tell the worker to open only the named files, read each at most once, make the edit before any further reading, and run the listed commands; if it cannot apply the edit, it must stop and report BLOCKED instead of re-reading.
  - Give a hard budget and a stop rule, for example at most 15 tool calls, and stop and report if no file has been edited after the first 10.
  - Split multi-file synthesis into one-file chunks; keep open-ended design in the orchestrator (or a stronger model) and use Qwen4 for bounded application, verification and review.
  - Prefer a patch file or script the worker applies and verifies over open-ended editing.
  - Watch the first turns: if the worker repeats "let me read/examine" without worktree changes, interrupt it and restart with a smaller, exact spec.
  - Keep worker context small and restart in a fresh session when context pressure appears.

- **Worker safety rails:**
  - Work only in the assigned directory or worktree; never the main checkout, the user's files, or another task's branch.
  - Do not commit or push unless the task explicitly says so.
  - No `sudo`, package installs, or system/service changes beyond the exact commands assigned.
  - No destructive git (`reset --hard`, `clean`, `checkout --force`, branch deletion) unless explicitly assigned.
  - Delete nothing outside your own `/tmp/opencode` directory.
  - No adb/emulator actions except the assigned instance.
  - No secrets, credentials or tokens; no unlisted downloads.
  - If a step looks destructive, ambiguous or outside the listed commands, stop and report instead of improvising; every report lists the exact commands run and their output.

## 10. Issue-Fix Workflow

For GitHub-issue-driven work:

1. Cut **one feature branch per issue** from `master` (`fix/...` or `feat/...`).
2. Fix the issue, verify it, and obtain the independent review (§9).
3. Commit on a **PASS** verdict and push (non-force).
4. After all fixes land: build the debug APK and verify the fixes in a **local Android emulator on cachy-pwn** (see §2, Build & Emulator Environment).
5. State honestly what was compiled, host-tested, emulator-tested, or only read.

## 11. Branch Cleanup (Spring Cleaning)

After verification is complete:

- Inventory **every** local and remote branch.
- Delete branches that are merged, outdated, or have no unique work to be committed.
- **Keep** `master`/`main` and any branch with unique unmerged work; report those branches.
- The user has authorized this cleanup; do not delete branches with unique unmerged work without asking.
