# SNAPSHOT

## Layout
- `src/PPSA38500.xml` — shipped pack, 22 patches, all `AppVer="mask"`. Released as `PPSA38500.xml` by the workflow.
- `src/01.002.002/`, `src/imported/` — files the user added on `main`; not part of releases.
- `asm/` — hand-written sources: `autosave.s`, `censorship.s`, `statcheat.s` (defines STRENGTH/CARDIO/FOCUS; optional TRAP_ENTRY/TRAP_SET for diagnostics only).
- `blobs/*.json` — finished machine code taken from other packs: smooth-steering, infinite-stamina, max-relationship, max-criminal-profile, no-clothing-npcs, first-person.
- `tools/build.py` — assembles/relocates every generated patch into the XML, checks area and overlaps.
- `tests/emulate.py` — emulator tests. `diagnostics/` — test XMLs sent to the user (not part of releases).
- `.github/workflows/build.yml` — CI; publishes a release on a `v*` tag or a manual run with a version.

## Patches (cave -> hook)
| Patch | Source | Cave | Hook |
|---|---|---|---|
| Weather fix 3.3 / Classic 1.0 | VI-Patch | 0x0936a400 / none | 0x0191bf25 / 0x018e74xx |
| Full weather fix (181 days) 1.2.1 | Pouya CustomPatch (Classic + forecast stub 0x057bb0f0) | none | byte patches |
| Sky and side-lighting fix 1.2.1 | Pouya CustomPatch (same 5 sites as No Dark Edges, exclusive) | none | byte patches |
| Remove Regional Censorship 1.3 | asm | 0x0936aaf0 | 0x0887b8a4 |
| Autosave Every 5 Minutes 1.3 | asm (exploitizm, deFIATer) | 0x0936baa0 | 0x06974f70 |
| Mandy replaces Lucia 1.1 | VI-Patch | 0x09369700, 0x09369b80, 0x0936ac00 | 0x0153c28c, 0x0707c29b |
| No clothing 2.2 (D-pad Down + R3) | VI-Patch | 0x09369580, 0x09369800, 0x0936a000, 0x0936a39e, 0x0936ae00 | 0x06038f5f, 0x0707c1fb |
| First person 1.0 (R3 + D-pad Right) | VI-Patch | 0x093692e0 | 0x04fbe045 |
| Smooth steering 1.0 | Diner0l (MIT), blob, abs2rip | 0x09369380 | 0x08812d39 |
| Max Strength / Cardio / Focus | asm (HEN Cheats) | 0x0936ae80 / af60 / b630 (outside ViceTuner b400-b62f) | 0x023fb087 / 08e / 09e |
| Max Relationship / Criminal Profile | blobs (Web-Trainer) | 0x0936ad20 / 0x0936a940 | 0x04895f8b / 0x04895f90 |
| Close game fix, Skip intro logos, No Dark Edges, No Motion Blur, No depth of field, No lens flare, No Vignette | VI-Patch/Eizovoid, plain byte patches | none | various |

Removed on request: 60 FPS, 1080p, PS5 preset on PS5 Pro with PSSR, Infinite Stamina, No clothing (Nearby NPCs). Smooth steering was removed and is back (2026-12-19).

## Data used by caves
Own state: Smooth steering 0x0ebc5f00 (0x14 B), NPC list at 0x0ebc7d00 (+0xA8), Mandy state 0x0ebc7ec0, Weather 0x0ebc7f00. Game globals: pad table 0x0e463630 (+0x30 now, +0x34 previous), player 0x0e0dbcb0, ped pool 0x0e0ece80, stat character table 0x0b543d30, stat setter 0x01e4aa80, lock/unlock thunks 0x401050 / 0x401000.

## Releases
v1.0.0 and v1.0.1 exist with the old title "(01.002.001)" and cannot be edited from here. Current release: v1.0.4 (XML + GTAVI_XML_Patch.elf, 2026-12-19).

## ELF payload (payload/, branch only)
GTAVI_XML_Patch.elf: XML patches from generated `payload/patches.h` + Markov weather (mailbox cave 0x0936A400) + ViceTuner v1.32 FPS patches as plain bytes in `payload/main.c` (fps=60, res_pct=55, refresh_hz=120 with ViceTuner's sceVideoOutOpen wrapper at 0x09369500, reserved in build.py). No ViceTuner code inside. Config /data/gtavi_xml/config.txt.

## RESUME HERE
- After test3 (branch, no ELF sent yet): clock guard in wx_tick (hour still for 10 min -> 2 real minutes per game hour, logged; log line 'game clock: moves' = the address is right). tools/check_layout.py asks on the NAS for: forecast function on 003 (002: 0x053bb0f0, patch 31c0c3), snow object offsets, clock 0x0dc02a30. Waiting for the user's output; then add the forecast line to full_weather_fix_181_days in b3.json, fix snow offsets if they moved, build test4.
- v2.0.2-test3 (branch, NOT released, ASK first): 003 now also has autosave (cave 0x08eca800), Max Strength/Cardio/Focus (0x08ecb000/b100/b200) and snow. b3.json `assemble` entries = our asm/*.s with 003 addresses. G_STATE 0x0bf9ff60 confirmed: the game's own autosave handler calls F_SLOT and writes [G_STATE+0x10/14/18] there; CHARTAB 0x0b09fc20. User sent the same autosave cave himself (byte-identical, 293 B). Snow addresses: two separate matches agree, SN_COVER only from ours (1 ref, same distance to the weather block as on 002); object offsets inside SnowManager etc. assumed unchanged. Clock 0x0dc02a30 still inferred. Host tests only, no 003 console test (user is on 002).
- 2026-12-23 user matched 002 vs 003 himself: autosave hook 0x064892d0 (48 matches), F_SAVE 0x06489250 (rdi used; the note below that it ignores rdi was a misread offset), F_SLOT 0x06489d90 (70). D1 likely 0x0bfba7c8 (same offset in the queue object the hook uses). Still needed from tools/match_builds.py: CHARTAB, G_STATE, G_TIME, B1, B2, D2, P, clock, snow.
- User fetched the 002 eboot.bin from the mounted game over FTP: /volume1/games/eboot-reference-002/ps5-reference-eboot.bin (195555354 B). match_builds.py now takes two eboots; the dump ELF is not needed. Waiting for match.txt.
- User's own search (2026-12-23) for 003: SETSTAT = 0x019d09a0 CONFIRMED by its code (clamps esi, writes [rdi+0x2c]; a caller does our cave's cmp/je/call). With the stats hook only CHARTAB is missing for Max Strength/Cardio/Focus. Unconfirmed: autosave hook 0x064892d0 with F_SAVE 0x06489250 (prologue fits, distance near the neighbours; F_SAVE there ignores rdi, so doubtful), hook 0x06489190 is not a function start. CHARTAB 0x0b09f5e0 has no reads: wrong. Nothing written to the table yet; needs text-002.bin + match_builds.py.
- User's 003 eboot.bin (NAS) checked with tools/check_eboot.py 2026-12-23: 71 of 71 table places OK (all hooks, FPS/res/120 Hz sites, build windows). Stats hook on 003 = 0x01fab7c7 (one hit). Setter, CHARTAB, autosave, clock 0x0dc02a30 (no direct refs found) and snow NOT confirmed. Next: user (on 002) runs GTAVI_Code_Copy.elf (payload/dump.c, `make dump`, not released) -> /data/gtavi_xml/text-002.bin, then tools/match_builds.py text-002.bin eboot-003.bin on the NAS. Waiting for its output.
- v2.0.2-test2 (branch, NOT released; user: "No criminal profile kan vi baka in"): 003 max_criminal_profile = VI-Patch's No criminal profile (caves 0x08ecab60/ab80/aba0; orig bytes from Leonida, identical patch bytes). ASK before release.
- v2.0.2-test1: user pasted VI-Patch's XML for 003 (33 patches) + link to cippy-9/Miami-Patch (vi-lite, nothing we lack). Taken: Weather fix 3.3 story (hook orig computed: 833d7b0ea60900 at 0x014cb4ce, cave 0x08eca400), No clothing 2.2 (extra caves 0x08eca000/a39e/ae00, hook 0x05b2f35f), Mandy 1.1 (extra cave 0x08ecac00), censorship at 0x083f26a4 (now a relocate entry, scan code removed). Not taken (not ours): Vicky, freecam, gyro, gore, bloom, ultrawide, No criminal profile etc. Autosave/stats/Max Criminal Profile: checked again with 362 old/new address pairs, still not derivable. ASK before release.
- v2.0.1 RELEASE (user: "Uppdatera", 2026-12-23) = test2: 003 also Pouya sky fix (ViceTuner VT_SKY_FIX_SITES_003), censorship (apply_censor3: scans 0x083f2000..0x083f3800 for 89f981c900100000, needs exactly 1 hit; cave 0x08ecaaf0), game clock 0x0dc02a30 (inferred: neighbours on both sides moved by -0xe3cb0; read only). Makefile strips a leading v from XP_VERSION ("vv" was only in local test builds; released ELFs were right). Not hardware tested.
- v2.0.1-test1 (branch, not released): 003 table + Mandy, No clothing, Weather fix from HEN Cheats PPSA01547_01.003.001_41f5ceab.json (kept at HEN's cave places 0x8ec9380..0x8ec9fe7 + weather 0x8ec9400; their caves embed data, so not relocated). Smooth steering 003 cave moved to 0x08ecae80. HEN weather fix = month-based older VI fix (Leonida's story fix is a GPL runtime, not ported). Not hardware tested.
- v2.0.0 (user: "fixa en ny version för 003", "Denna release blir 2.00"): ELF detects the build at attach (xp_build_detect: Leonida windows -> 3; PSSR site or Skip intro place -> 2; else 0 = nothing written). Newer-build table payload/patches_b3.h from blobs/b3.json via tools/b3.py (orig-verified writes). FPS/res/120 Hz/weather addresses switch by build. Not mapped on 003: Weather fix story, censorship, autosave, Mandy, no clothing, Max Strength/Cardio/Focus, Max Criminal Profile, Pouya sky fix, snow, game clock. XML still old build only. NOT tested on hardware (user is on the old build).
- v1.0.8-test1 (branch, user: "stäng av fg i våran elf" + always wait for FGNG): frame_gen key and XML hand-over removed (old gtavi_xml_patch.xml unlinked at start; FGNG's xml_patches=1 left as is). FGNG running -> always 45 s wait, no fps/hz, our caves written by us (busy cave skipped). Cause of the 14:42 crash (FGNG blackbox): game died 3.4 s after FGNG's core go at the logo, frame_gen=0 so our ELF wrote at once. Not hardware tested. Not released.
- v1.0.7 RELEASE (user: "Release", 2026-12-21): process name "gta patch dviree" (thr_set_name, like FGNG). Not confirmed on hardware. User reported a crash with our ELF + FGNG on v1.0.6, then "nu fungerar den"; cause unknown, no log received yet.
- v1.0.6 RELEASE (user: "Publish test 6", 2026-12-21): test6 + test7 web port retry, merged to main via PR, workflow dispatched. Hardware: test6 ran beside FGNG with all 16 patches APPLIED (frame_gen=0 at the time). frame_gen=1 mode (XML handoff, 45 s wait) NOT confirmed on hardware. Next: own block for Max Strength/Cardio/Focus like Pouya 1.6; open offer: CrashGuard for cave patches/FGNG.
- v1.0.4 released (PR #6 merged). Hardware log 2026-12-19: all 16 ELF patches APPLIED, HDMI 120 Hz active, Markov weather requests accepted (try 1/3), Smooth steering applied; game runs with max_strength/max_cardio on when ViceTuner is not running.
- Real Snow (payload/snow.h, ported from Pouya v1.6.0-test by reverse engineering: snowfall, ground SnowManager stages 1-3, weather-type FX) + Crash Guard (/data/gtavi_xml/applying.guard, 60 s) added on the branch. Host-tested only; NOT tested on hardware, not released.
- User asked for a separate repo: source for itsPLK's PS5 Payload Manager + Payload API auto update. ELF side done (payload/update.h, catalog id gtavi-xml-patch, auto_update=1). Source repo content drafted in scratchpad/srcrepo (payloads.json, build_source.py, hourly workflow + Pages); new-repo form offered (must be PUBLIC), push it once the user names the repo.
- test9 (branch): weather now set directly (Pouya method, 13 presets, weather_lock=hurricane etc.). Waiting for the user: does the weather change visibly? Is snow visible?
- v1.0.5 RELEASED (PR #7 merged, workflow run 50776814359, repo.json updated by the workflow). Branch: 1.0.6-test6 = FGNG NOT built in; our ELF works beside the standalone ps5-fg-ng.elf (detects it, hands cave patches to it, waits 45 s, no fps/hz), better logging (prev log kept, FGNG log mirrored). RESUME HERE: wait for the test6 result. Earlier test4 = 45 s wait; test3 (built in) crashed the console; test3 = FGNG 1.0.0 compiled INTO our ELF (thread, frame_gen=1), our cave patches handed to FGNG as XML so it plans around them, autosave cave moved to 0x0936A800, pro_auto. test2 on hardware: our caves skipped (FGNG took their places). RESUME HERE: wait for the user's test3 result (patches APPLIED? web UI?); next: own block for Max Strength/Cardio/Focus like Pouya 1.6.
- v1.0.5 release asked by the user 2026-12-21 (everything on the branch: weather direct, web UI, radio, tile, PSSR sky fix). Catalog = repo.json on main (id gtavi-xml-patch-002), updated by the release workflow. Next: frame generation (FGNG ELF from the user), own block for Max Strength/Cardio/Focus like Pouya 1.6.
- test12 (branch): PS5 Media tab tile GTXP00001 (payload/tile.h, AppInstUtil like ViceTuner), snow/Markov exclusive in the web UI. test11: home-screen icon + manifest for the web UI. test10: web UI (port 8095) + Custom radio (VI-Patch player, standalone, not in the radio wheel). Waiting for hardware result.
- Open offers: version guard in the ELF (before any game update), No Camera Shake, No Bloom. Ask before merge/release.
