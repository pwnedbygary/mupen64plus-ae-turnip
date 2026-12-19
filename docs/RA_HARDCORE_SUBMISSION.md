# RetroAchievements hardcore verification submission

Status: **draft, not sent.** Checked against the compliance page at `RetroAchievements/docs`
commit `9c7b2a920586b6937b053da0b67c58ac70f39f07` (read 2026-12-19). Full evidence is in
[RETROACHIEVEMENTS_REMAINING_ISSUES.md](RETROACHIEVEMENTS_REMAINING_ISSUES.md).

## Before sending

- [ ] **Eligibility:** the current page requires the emulator, and new forks of an emulator, to
  have been publicly available for at least 6 months. This fork's repository was created
  2026-08-18 and its first release, [v335](https://github.com/pwnedbygary/mupen64plus-ae-turnip/releases/tag/v335),
  was published 2026-08-20, so the earliest date under that wording is **2027-02-20**. Earlier
  revision `361119b677dc` counted the parent emulator: Mupen64Plus-AE has been public since 2012
  (release tags `1.9` and `1.9.2` in May 2012). Ask RAdmin if the parent history counts, or send
  on/after 2027-02-20.
- [ ] Publish a release containing the hardcore compliance changes and replace every `TODO`
  marker below with its version, tag and date.
- [ ] Run the device checks listed in `RETROACHIEVEMENTS_REMAINING_ISSUES.md`, including the
  hardcore fast-forward/slowdown/frame advance checks added on 2026-12-19.
- [ ] Settle the USER items under section F (license obligations and third-party retention
  notes).
- [ ] Consider the current page's guidance to hide or disable hardcore in public releases until
  approved: releases through v344 still show the hardcore checkbox (and the server's "Unknown
  Emulator" warning until approval). This is a maintainer product decision.
- [ ] Send the message below as an on-site direct message to RAdmin:
  <https://retroachievements.org/messages/create?to=RAdmin>. Do not open a GitHub issue or post
  in Discord.

## Draft message

Keep this concise; RAdmin receives many requests.

---
Hi RAdmin,

I'm requesting hardcore verification for **Mupen64Plus-AE Turnip**, a free, open-source Android
Nintendo 64 emulator forked from Mupen64Plus-AE.

- Repository: https://github.com/pwnedbygary/mupen64plus-ae-turnip
- Download: https://github.com/pwnedbygary/mupen64plus-ae-turnip/releases
- Public availability: fork public since 2026-08-18; first public release
  [v335](https://github.com/pwnedbygary/mupen64plus-ae-turnip/releases/tag/v335) on 2026-08-20.
  Parent Mupen64Plus-AE has been public since 2012.
- Console/core: Nintendo 64; `mupen64plus-core` with rcheevos v12.5.0.
- User-Agent: `Mupen64Turnip/TODO (Android TODO)`, for example `Mupen64Turnip/TODO (Android 13)`.
  Minimum hardcore-compliant version: TODO (`vTODO`, released 2026-TODO-TODO).
- Prior User-Agents (disclosure): `Mupen64PlusAE` and `Mupen64PlusAE/3.0 (Android)`, inherited
  from the parent fork before the app used its own `Mupen64Turnip/` User-Agent.
- Privacy policy: https://github.com/pwnedbygary/mupen64plus-ae-turnip/blob/vTODO/PRIVACY.md
- Licenses and notices: https://github.com/pwnedbygary/mupen64plus-ae-turnip/blob/vTODO/LICENSES.md
- Monetization: none; the app is free, with no ads, purchases or paid features.

Hardcore enforcement: save-state loading is blocked (creating states is allowed); cheats,
GameShark and ROM database cheat codes are off; slowdown, frame advance and audio sync are
disabled; resumed and netplay sessions run in casual mode; hardcore is chosen only at session
start. Achievements, leaderboards, challenges, progress, rich presence and offline queueing are
supported. Fast-forward is allowed.
---