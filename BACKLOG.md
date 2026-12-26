# BACKLOG

## >RESUME HERE
Waiting on hardware results from the user. Do not change patch code before these arrive.
1. **Radio station in the car** (`radio_station=1`, v2.0.3-test2) and **no visible snow** (v2.0.2): waiting for the user's log. Max Strength / Cardio were removed on request (2026-12-24), Max Focus was put back the same day; do not add them again unless asked.
2. **Mandy on a saved file** works in `PPSA38500-D-mandy-only.xml` but not in the full pack. Next: test `PPSA38500-E-without-npc-and-firstperson.xml`, then bisect the other patches (NPC and First person hook the same function as Mandy).
3. **NPC no clothing** works. The user's upload equals A (absolute addresses) — ask whether B (rip-relative, in v1.0.2) also works. If not, revert NPC to the absolute version.

## Open ideas
- **Radio station, more from Leonida** (ask first): next / previous with R2 / L2 on the wheel, song name in the label, one station per folder, own icon.
- **All-in-one ELF** (fork dviree/GTAVI_CustomPatchyee): release v1.0.1 = Pouya CustomPatch + Autosave (cave 0x08f6aeb0), English AMOLED Web UI, user profile as defaults incl. fps_60/res_1080p/ps5_pro_pssr. ViceTuner removed (broke skip_intro/close_fix, user: "fungerar ej"); Water Sun Fix removed (crashed the game on hardware). User wants OFF: Infinite Stamina, NPC clothing, Smooth steering.
- **Rain fix / Water Sun Fix on a console**: both are in the ELF since v2.0.2-test15, only host tested. Look for `rain_fix: N weather types, ... changed` and `water_sun_fix: on` in viree_vi.log. Water Sun Fix 1.0.0 crashed the user's game in the old all-in-one ELF, so it is off by default.
- **Mission-aware weather** (idea, ask first): let mission weather win over weather_lock / Markov and come back after, as Leonida's Weather row (src/world_rows.h).
- User wants to keep Autosave (XML). Profile configs in `profil/`.
- A merged v1.0.3 once the fixes above are known. Old releases v1.0.0/v1.0.1 should be deleted by the user.
- Emulator test for First person and a hook-site check against original bytes (we have no eboot here).

## Known facts
- Smooth steering (Diner0l, MIT) added; untested on hardware. Its emulator test swaps the ymm14/15 save/restore for xmm forms because Unicorn has no 256-bit AVX.
- Infinite Stamina (HEN, unchanged blob) added in the next release; untested on hardware. Independent of Max Cardio.
- Max Relationship and Max Criminal Profile work on hardware.
- deFIATer's Mandy is v1.0 and lacks the loaded-save fix; ours is VI-Patch 1.1, byte-identical.
- Strength/Cardio failed on hardware both with the original absolute table address and (reported again) with rip-relative.

## ELF (fork dviree/GTAVI_CustomPatchyee) – status 2026-12-13
- v1.0.3 = Pouya v1.2.1 unchanged + English UI + Autosave (default on). AMOLED, profile, fps defaults, ViceTuner, Water Sun Fix and 120 Hz were removed.
- Not yet confirmed on hardware. Do not combine unlimited_cash_20k + no_money_decrease (crash, Pouya's code).

## ViceTuner + XML (confirmed by the user on hardware, 2026-12-14)
- Weather works with ViceTuner weather_fix=Storm once Weather fix 3.3, Weather fix Classic, Max Cardio and Max Strength are OFF in the XML.
- Reason: ViceTuner 2.3.x hooks 0x0191bf25 (same as Weather fix 3.3) and uses caves at XML 0x0936B400-0x0936B62F (Max Strength 0x0936b480, Max Cardio 0x0936b560 overlap; weather cave 0x0936b570, pad cave 0x0936b600).
- Done 2026-12-19: Max Strength -> 0x0936ae80, Max Cardio -> 0x0936af60 (old NPC clothing cave). Untested on hardware.

## Pouya moved (2026-12-19)
- New repo: https://github.com/Pouyapn/GTAVI_CustomPatch (docs + release ELF only, no source). Old Pouyatalebian/GTAVI_CustomPatch is gone.
- v1.2.1 rebuild (sha256 107c8d82...ef43): web_auto_open hotfix, Safe-Skip singleton, notification tag. Same 49 patches/keys; weather and sky bytes identical to our XML. Nothing to port.

## Real Snow + Crash Guard (2026-12-20, branch, not tested on hardware)
- payload/snow.h: Pouya v1.6.0-test WeatherDirector snow, RE with angr (pouya ELF fns 0xbfc5 director, 0xef9e SnowVeh, 0xfb18, 0xfcb5). Default on, level 3 (user asked 2026-12-20). Starts 20 s after attach, ticks every 500 ms, config re-read every 5 s.
- Crash Guard: guard file armed at attach when snow is on, cleared after 60 s; leftover guard -> weather_snow=0 + config save. A normal quit within 60 s also counts as a crash (same as Pouya).
- 2026-12-20 user: "Snön fungerar inte" (only our ELF). Cause: weather_snow=0 in the config (no snow lines in the log). test2 forced 0xd42c034=1.0 every tick and restarted ground stages on a new SnowManager; with snow on the game CRASHED (user, test2). test4 reverts both (Pouya-exact again), keeps the "snow: status" line.
- Crash log (test2): snow on live at 1242 s, ground 1-3 ok, type 9 of 26; Markov re-requested Fog at 1255.96, game died at 1256.16. Next start died after 12 s before snow ran, CrashGuard still turned snow off (false positive). test5: Markov paused while snow is on; CrashGuard armed when snow goes on, not at attach. Unknown yet whether snow alone crashes.

- 2026-12-24 test17: flakes/bounce/re-check/fuller cover from Dynamic Weather & Seasons, host-tested only. Open: a new SnowManager while snow is on (loading a save?) is only logged, ground snow is not started again (test2, which did that, crashed); flakes can be black at night (needs a shader swap); a bare circle near the camera in Vice City is possible (the PC mod moves a constant, address unknown here).

## Weather hold (2026-12-20)
- User: "Gör så att varje väder håller i sig minst 48 timmar i spelet". test7: weather_hold_hours=48 (default), game clock u32 at 0x0dce66e0 (Pouya reads it, 0..23); fallback 2 real min per game hour. Retries reset each game hour.
- test7 on hardware: attached to a running game, no weather_markov line in 32 min. test8 logs why Markov waits (mission/script override values) and "hook already in place".
- test7 hardware: Markov "start with Fog" accepted try 1 but the user saw SUNNY. The mailbox only changes the cycle name. test9: direct method from Pouya (weather-type table [0xd796a38], count 0xd796a00, stride 56; preset hashes; every second clear 0xd796d68/d30/d4c/f98, set d50=1 and d10={idx,idx,0.0}). 13 presets for weather_lock (storm = thunderstorm). Mailbox only as fallback when the table can't be read. Missions are overridden like Pouya. NOT confirmed on hardware.

## Weather lock (2026-12-20)
- User: "Sätt på hurricane" then "Eller ge mig storm". test6: weather_lock=off/sunny/rain/fog/storm via the Markov mailbox. Hurricane needs Pouya's preset table (13 presets at his .data.rel.ro 0x35ab0, 0x18 each: name, weather-type hash; Hurricane 0x320d0951, matched against weather-type table [0xd796a38] stride 56; applied by writing 12 B {idx,idx,0.0} to 0xd796d10 and clearing 0xd796d30/0xd796d4c/0xd796f98/0xd796d68, 0xd796d50=1). Not ported yet.

## Payload manager repo (requested 2026-12-20)
- User: "Gör en repo för payload manger med en Api som kan auto update för payload manager" + screenshot of itsPLK PS5 Payload Manager "Payload API".
- ELF: payload/update.h uses Payload API v1 (127.0.0.1:8084, info/status/update/launch, header X-PLDMGR-Request: 1), id gtavi-xml-patch. Host-tested with a fake manager.
- Source repo (to create, public): payloads.json built hourly from the latest GTA-6-Patches002 release (sha256), GitHub Pages copy. Draft: scratchpad/srcrepo. After push: add_repo, enable Pages (build_type workflow), run the workflow.
- The ELF with auto update is not released yet; v1.0.4 in the catalog has no API code (the manager's Update button still works).

## ELF payload GTAVI_XML_Patch (2026-12-19, not tested on hardware)
- payload/: applies the XML's patches at runtime (patches.h generated by tools/gen_payload.py) + Markov weather.
- Markov weather: mailbox cave asm/weather_mailbox.s at 0x0936A400 (shares Weather fix 3.3's cave; weather_fix is skipped when markov is on), hook 0x0191BF25, mailbox bss 0x0EBC7F40. Calls set-weather 0x057BACD0(set, cycle) under lock 0x0EAB6F10, like ViceTuner (hardware-confirmed mechanism). Cycles Sunny/Rain/Fog/Storm (ViceTuner hashes), interval 10 min, 3 re-asserts 15 s apart, respects mission overrides.
- Pouya v1.6.0-test Weather Director (Markov over city presets, Real Snow, NOP seasonal call 0x0191e09e) analysed; ours is a simpler own implementation.
- Tests: tests/emulate_payload.py, tests/payload_host.c (both FAILS: 0). CI builds the ELF and attaches it to releases.

- 2026-12-19: ELF crashed next to separate ViceTuner 1.32 (hardware). ViceTuner v1.32 (tag 42db5cf) is now built into the ELF (payload/vt/, one added line VT_SESSION_DONE), config vt_* keys -> /data/gtavi-unlockfps/fps.txt (user's values: fps 60, res 55, 120 Hz, motion_blur 0, close_fix 0, daemon 1). Patch pass waits for VT done (or its log for a separate ViceTuner), max 30 s. Max Strength/Cardio off by default. Untested on hardware.
- 2026-12-19 (later): user rejected the embedded ViceTuner program ("hämta bara koden baka in inte" -> "Bara FPS-patcharna"). payload/vt/ removed, also the ViceTuner log-wait. ViceTuner v1.32 sites are now plain patches in payload/main.c (VT_FPS: fps writers 0x3f73e51/0x40d2be1 + fwTimer 0x3f73ecd/0x41ec831; VT_RES: TAA2U 0x62eadc0, PSSR 0x62e6bc5, scale from ViceTuner's compute_resolution; VT_MB: 0x4067792/0x64bbf36) with stock-byte check, plus its live globals. Config fps=60 res_pct=55 vt_motion_blur_off=1. 120 Hz (sceVideoOutOpen GOT hook + boot freeze) not included. Untested on hardware.
- 2026-12-19 (later 2): user: "Ta bort motion blur koden", "Jag ska ha 120hz". VT_MB removed. 120 Hz ported from ViceTuner v1.32 into payload/main.c (hz_*): game SIGSTOPped at launch (scan every 50 ms while waiting), sym table 0x0a3eda00, wrapper cave 0x08f69500 (XML 0x09369500-0x0936956F, now RESERVED in tools/build.py), GOT 0x0a3eaa00 (+scan), status 0x0dc86600; on status 1 the 6 divider sites + framelock 0xff. Config refresh_hz=120. All patches are now applied while the game is frozen at launch. Untested on hardware.
- 2026-12-19: Smooth steering (Diner0l v1.0, MIT, repo unchanged since 2026-12-09) back on request ("Kan man hämta in smooth driving"). Same relocated version as before: cave 0x09369380-0x093694b8, hook 0x08812d39, state 0x0ebc5f00. On by default in the ELF. Emulator tests restored.
- 2026-12-19: throttle build reverted. The user wants only the released repo version (steering only): "Jag sa bara denna". Don't add the --throttle variant again.
- 2026-12-19: refresh_hz default is now auto (as ViceTuner 1.32: auto and 120 both try 120 Hz with 60 Hz fallback); 0/60 = off. Existing configs keep their value. Branch only, not released (v1.0.4 has refresh_hz=120).

## Web UI + Custom radio (2026-12-21)
- User: "Gör en Web ui och bygg in radion i våran". test10: web UI thread on port 8095 (payload/web.h, page payload/web_ui.html -> web_ui.h via gen_payload.py). Custom radio = VI-Patch vi-radio.elf (559144 B, unmodified, payload/third_party/vi_radio_elf.h) sent to the loader on 127.0.0.1:9021 15 s after attach; radio.txt written (mode, volume, autostart=1). Player standalone: own vehicle detection (mode=car), speaker service in ShellUI.
- NOT the in-wheel "Custom" station: VI-Patch's station needs ~1000 lines (own memory block, wave inject cave, UI table, name capture, wheel callbacks). Possible later step.
- Not tested on hardware: loader on 9021 present on the user's setup? Player started ("radio: player started")? Sound? Web UI reachable?

## Frame generation (2026-12-21)
- 2026-12-21: user rejected the separate payload ("baka in coden"). Now FGNG 1.0.0 source (Swordpdf/ps5-fgng tag v1.0.0 = 7360192) is compiled into our ELF (payload/third_party/fgng, Makefile FG_*, its main renamed fgng_main, run in a 4 MB thread from fg.h). core.img + 5 stubs taken from the official 1.0.0 release ELF (symbols ng_*_bin; PSBC build not possible here); pause pictures and webui made by FGNG's python tools. A standalone rebuild of FGNG with these blobs gave the same size as the release (1518800 B). Version 1.0.1-test1 (e47d61f) is not public, so 1.0.0. pro_auto=1: on a PS5 Pro (direct memory >= 12.75 GiB, FGNG's test) the PSSR sky flash fix is applied. NOT tested on hardware.
- test2 on hardware (2026-12-21): web UI white and "patches fungerar inte". Cause: FGNG plans its 4 pieces in the .text padding at the launch stop, before our ELF writes; it put its launch blob at 0x8f69300 over smooth steering etc., so our cave patches were skipped. Also our Pro test read "console not known" (direct memory is not the console's before a game runs).
- test3 fix: (1) the ELF hands its cave patches to FGNG as /data/ps5-fg-ng/patches/gtavi_xml_patch.xml (FGNG changed: that file is always wanted, and the plan keeps XML entries clear before empty VI-Patch places; third_party/fgng/CHANGES.txt); FGNG writes them at the launch stop and plans around them. (2) Autosave cave moved 0x0936BAA0 -> 0x0936A800: with FGNG's built-ins and our 6 default caves there was no room for its 912-byte upscaler piece (checked with FGNG's own ng_place_plan on the host: now launch 0x8f69500, upscaler 0x8f69b00, flip 0x8f6ae40, menu 0x8f6b9c0). (3) xp_is_pro falls back to /data/ps5-fg-ng/state/console.txt. Max Strength/Cardio (0x8F6AE80/0x8F6AF60) are where FGNG's flip stub goes: with frame_gen=1 they leave no room -> own block (Pouya 1.6) needed before they can be on together.
- 2026-12-21 user: "gör så att våran patch är kompatibel med fgng" -> FGNG NOT built in any more (third_party/fgng removed). test6: frame_gen=1 = work beside a running ps5-fg-ng.elf (ps5_proc_named): no fps/res/hz, no freeze, attach 45 s after the game appears, cave patches handed to FGNG as XML + xml_patches=1 in its settings.txt, our ELF does not write cave patches itself (check only: APPLIED(by FGNG) / NOT IN), FGNG blackbox mirrored into our log. Better log: xmlpatch-prev.log kept, unclean last run's last lines carried over, clock on each line, start summary. Planner (FGNG 1.0.0 on the host): default caves + autosave at 0x0936A800 fit at its first level; with Max Strength + Max Cardio FGNG plans over ours and refuses those.
- test3 on hardware (2026-12-21 10:55): CONSOLE CRASH right after FGNG's launch stop (blackbox ends at "launch: stopped", launch blob 0x936b740 = what FGNG's planner gives on the host with the user's config incl. first_person/max_strength/max_cardio, so the plan was right). Our ELF attached at once with frame_gen=1 and wrote (DMAP/mdbg) while FGNG held and changed the game. test4: with frame_gen=1 the ELF waits 45 s after the game appears before attaching (the timing that worked with FGNG standalone + test12). Unconfirmed cause. User set frame_gen=0 meanwhile; after the crash they ran test12 + standalone FGNG 1.0.1-test1.
- Web UI white (port?): not explained yet; FGNG's page renders on the host with no API. Ask which page after test3.
- Earlier: user sent ps5-fg-ng-1.0.1-test1-e47d61f.elf (FGNG, HSgod + Lilpez) and said it worked well. Embedded unchanged (fgng_blob.S .incbin), sent to the loader at ELF start; frame_gen=1 default skips our fps/res/hz and the launch freeze. Its web page port 8111 (default from its settings table).
- Risk: FGNG puts its code in the .text padding and looks for free room; our Max Strength / Cardio / Focus caves (0x8F6AE80, 0x8F6AF60, 0x8F6B630) are inside LPZ Framegen's range 0x8F6A600..0x8F6BD31. Next step: own block (Pouya 1.6 / VI-Patch method: mmap at RVA 0xE800000 by a one-shot loader on the pad site 0x8412402) and move them there.
- v1.0.6 released from the branch (test6 + web port retry). Still to confirm on hardware: frame_gen=1 cooperation (cave patches APPLIED(by FGNG)).
- Crash with v1.0.6 ELF + FGNG reported 2026-12-21 (game, not updated), later worked. Need xmlpatch-prev.log + FGNG blackbox to find the cause.
- Newer game update: everything is mapped (v2.0.2-test4); needs a hardware test (autosave and snow first). Game clock fixed (Leonida's address). Maybe a separate XML for the newer build.

## Ideas offered, not chosen (2026-12-24)
- Button to save both logs, crash guard for all patches, greyed-out conflicts, groups in the patch list, English web UI, snow + Markov both on by default although only one works at a time.
- OfficerMeido/VI-Patch branch Mandy-Outfits-and-breast-settings (fork at 1.9.5, own version 1.9.16): Mandy keeps clothes over a load / character switch, body textures kept on a clothing change, Mandy outfit + hair rows, breast sliders. Older build only. Its caves overlap ours (0x0936a940, 0x0936b400-0x0936b992). User only asked what it does.

## Pouya v1.6.0-v1.6.4 checked (2026-12-24)
- Function-by-function compare of the release ELFs against v1.6.0-test: snow code the same (only his config offsets moved), same weather addresses, game clock still the wrong 0x0dce66e0, no newer-build addresses found. Nothing to port for what we have.
- New there: vehicle spawner, Full Restore and Reveal Map shortcuts, safer browser auto-open; v1.6.4 tries 3 loader spots for his own memory block (new 0x8f6bc00 / 0x8412407). No source published. Not added; the user has not asked for them.
- 2026-12-24: hand-over to FGNG is back (all patches that are on, 2.0.5-test3). Wait for the user's log: FGNG lines + `APPLIED(already)` = in from the start. Payload Manager showed v2.0.2 as latest (its cached catalog) while repo.json said v2.0.4.
- [ ] v2.0.9: console log with FGNG Community on the newer update: 15 of 15 patches in (four caves moved 2026-12-26)
- [ ] Newer update: No clothing and Mandy replaces Lucia (off by default) share places with FGNG
- [ ] max_focus_save (hardened after the crash report 2026-12-26): no crash, raise and undo on a console (log lines `max_focus_save: ... set to Focus 4/4` / `back to Focus`)
- [ ] CRASH v2.0.9 at the game's start (2026-12-26, newer update, Pro): start 1 with FGNG mode 1 (40 to 120): game gone 7 s after the launch, 0 frames shown; start 2 FGNG left alone, 15/15 of ours in + our own 120 Hz active, log ends 2.5 s later without "exited". New against the working v2.0.8 run: 120 Hz, and the four moved patches (first_person, censorship, autosave, max_criminal_profile). Test sent: refresh_hz=60 + FGNG mode=0, four patches on. If fine: 120 Hz is the cause -> auto must not set FGNG's mode. If not: the four.
