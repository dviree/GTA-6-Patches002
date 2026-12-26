Patches for **Grand Theft Auto VI** (PS5, `PPSA38500`), for [PS Patch System](https://github.com/illusionyy/ps-patch-system).

## Download
**`VIREE_VI.elf`**: the same patches as a PS5 payload plus Leonida Enhanced Edition's weather and rain fixes and optional Markov weather (the weather changes every few minutes in natural steps). Also has ViceTuner's 120 Hz output as a plain patch. Load the ELF **before** you start the game (needed for 120 Hz). Config in `/data/viree_vi/config.txt`, log in `/data/viree_vi/viree_vi.log`. Use the ELF or the XML, not both. New in the ELF: **Real Snow** from Pouya's CustomPatch v1.6.0-test (snowfall, snow on the ground and snow weather FX; `weather_snow=1`, `snow_intensity=1..3`), a **Crash Guard** that turns snow off if the game crashes within 60 s, **auto update** through PS5 Payload Manager's Payload API when the ELF is installed from our Payload Manager source, and **visible weather**: the weather type is held directly as in Pouya's CustomPatch, with 13 weathers for `weather_lock` (hurricane, thunderstorm, sandstorm, fog …) `weather_hold_hours=48` game hours per weather, a **web UI** on `http://<PS5 IP>:8095/` (radio, song upload, weather, patches, log) and **Custom radio**: your own music while you drive, with VI-Patch's radio player (songs in `/data/vi-patch/radio/`; set the game radio to Off).

**New in v2.0.12:** on the newer game update, Autosave, First person, Remove Regional Censorship and Max criminal profile go in 45 seconds after the game's start instead of at it: some starts closed about 5 seconds in, with FGNG and 120 Hz off too, and only since those four were in from the start. Which one it is, or whether this cures it, is not confirmed on a console yet.

**New in v2.0.11:** shown as `vireevi.elf` under active processes in PS5 Payload Manager. `max_focus_save` could not write in v2.0.10 ("failed for Lucia" in the log): fixed. **120 Hz beside FGNG comes from our own patch** (`refresh_hz`, newer game update): it goes in right after FGNG's part of the game's launch, and FGNG stays at 30 to 60. v2.0.9 and v2.0.10 set FGNG to 40 to 120 instead, and the game closed at the start with it; that setting is put back once. If the game closes within a minute, 120 Hz rests until `refresh_hz` is switched to 60 and back. Not confirmed on a console yet.

**New in v2.0.10:** the old patch **Max Focus (75) is removed** (XML and ELF): it did not work. **`max_focus_save`** (Focus 4/4 in the stats menu, off by default) now waits until the save is loaded and has not changed for 30 s before it writes, checks again right before the write, and rests if the game closes within a minute of it. Not confirmed on a console yet.

**New in v2.0.9:** on the newer game update, First person, Remove Regional Censorship, Autosave Every 5 Minutes and Max Criminal Profile were skipped when FGNG ran beside this ELF: both used the same free places in the game. Ours have moved. **120 Hz beside FGNG:** `refresh_hz=auto` (the default) now sets FGNG from 30 to 60 to **40 to 120** on a PS5 Pro (`120`: on any console, `60`: leaves FGNG alone); before, 120 Hz stayed off when FGNG was set to 30 to 60. Without FGNG our own 120 Hz works as before. **New, off by default: `max_focus_save=1`** sets Focus to 4/4 in the stats menu for Jason and Lucia, which the game saves; `max_focus_save=0` puts your own levels back (keep a copy of your save the first time). Not confirmed on a console yet.

**New in v2.0.8:** the weather comes from **Leonida Enhanced Edition** (by lowbit) by default: its **Weather fix** (`leonida_weather_fix=1`, new: weather a mission left stuck is let go, the season follows the story) together with its **Rain fix**. **Markov weather is now off by default**; a config from an older version is switched over once, set `weather_markov=1` again if you want it (Weather fix then rests, also while `weather_lock` is used). VI-Patch's **Weather fix** and **Weather fix Classic are removed** (XML and ELF). Pouya's **Full weather fix (181 days)** is still there, off by default. The XML has no Leonida fixes: they need the ELF. Not confirmed on a console with this ELF yet.

**New in v2.0.7:** works with **FGNG Community** (by johnnybarroso, the FGNG build that also knows the newer game update). FGNG builds that know more than one game version only read patch files that name the game; the file we hand over now does, so our patches can go in at the game's launch there too, instead of 45 s later. Start FGNG first, then VIREE VI, then the game. Not confirmed on a console yet.

**New in v2.0.6:** the **radio station in the car** can come on: the ELF did not accept the addresses of the game's own station settings, so the hidden station was never found ("hidden station not found in 141 stations" in the log). It also waits up to 5 minutes for the game's station list (was 50 seconds). Not confirmed on a console yet.

**New in v2.0.5:** **Close game fix and 120 Hz work beside FGNG when its Auto-Launch is Off:** the ELF waited 45 s for FGNG although FGNG left that start alone, too late for Close game fix (it must be in within about 6 s). It now goes in at once, and says so when Close game fix came too late. **When FGNG does run, our patches now go in first:** they are handed to FGNG, which puts them in at the game's launch before the game runs (`xml_patches=1` is set in its settings, unless you have XML files of your own in its folder). Also: the **radio station in the car** (`radio_station`) is now on by default when there are songs in the radio folder. A `radio_station=0` already in your config.txt is kept: switch it on in the web UI. Not confirmed on a console yet.

**New in v2.0.4:** **Remote Play vibration fix** by brianbri6 and VibePorter (from Leonida Enhanced Edition): controller vibration over Remote Play. On by default in the ELF (`remote_play_vibration_fix=0` turns it off). Not confirmed on a console yet.

**New in v2.0.3:** Autosave moved to a spot fewer other packs use (it could be skipped with "used by another mod"). **Max Strength and Max Cardio are removed.** New test, off by default: **`radio_station=1`** makes your music a station on the car radio's wheel (VIREE VI, last on the wheel), from Leonida Enhanced Edition by lowbit, built on VI-Patch by ZiZc3. Not confirmed on a console yet.

**New in v2.0.2: new name, VIREE VI** (was GTAVI XML Patch). The ELF is now `VIREE_VI.elf` and has a new id in PS5 Payload Manager, so an older copy does **not** update to it by itself: install VIREE VI once and remove the old entry. Your settings move from `/data/gtavi_xml/` to `/data/viree_vi/` at the first start. `PPSA38500.xml` keeps its file name (PS Patch System needs it).

**Also new in v2.0.2:** the FPS cap and internal resolution (`fps`, `res_pct`) are **removed** from the ELF: the game keeps its own values, 120 Hz output stays. Also new: on the newer game update: the **story-aware Weather fix** (3.3) instead of the month-based one, No clothing 2.2, Mandy replaces Lucia 1.1 (also on loaded saves), Max Criminal Profile (there it is VI-Patch's *No criminal profile*: always Professional) and the confirmed place for Remove Regional Censorship, all from VI-Patch's port to that update. New there: **Autosave Every 5 Minutes**, **Max Strength / Cardio / Focus** and **Real Snow**, with addresses found by comparing the game code of both builds, so every patch in the ELF now has an entry for the newer update; Full weather fix (181 days) now also skips the forecast there. **Fixed on both builds:** `weather_hold_hours` read the wrong place for the game clock, so a weather could stay on; it now reads the game's date and time (address from Leonida Enhanced Edition). If the clock can't be followed, it counts 2 real minutes per game hour, so the weather keeps changing. Not tested on a console with the newer update: keep a copy of your save before you use Autosave there. **Custom radio** was silent: the player waited for VI-Patch's code in the game, which this ELF does not have. It now plays through its own speaker service, and what the player says is in our log 30 s after it starts. On the newer game update it plays on foot too, because the player can't see vehicles there. Not tested on a console. **Real Snow** got four fixes from Dynamic Weather & Seasons (kGierek): flakes use pictures the game really loads, they are gone where they land instead of bouncing, the ground cover is asked for until the game has built it, and slopes, trees and roofs get snow too. Works the same way on both builds. Not tested on a console. The web UI now shows the version of the running game, and under every patch whether it is in the game, skipped (and why), waiting for the game or off. The older build is unchanged and still supported by the same ELF.

**Rain fix and Water Sun Fix (new in v2.0.2, ELF only):** `rain_fix=1` (on): rain days really rain, from [Leonida Enhanced Edition](https://github.com/lowbit/leonida-enhanced-edition) by lowbit. `water_sun_fix=0` (off): the sun's path on water dims behind clouds, by [Diner0l](https://github.com/Diner0l/GTA6-Water-Sun-Fix) (GPL-3.0-or-later). Both can be switched while you play. Not tested on a console yet.

**Smooth steering 1.1 (XML and ELF):** hot-wiring gets the normal stick; before, the stick often missed the right spot with Smooth steering on.

**New in v2.0.1:** on the newer game update also Mandy replaces Lucia, No clothing and Weather fix (from the HEN Cheats Collection's port; Weather fix there is the older VI-Patch version, the season follows the game month). Smooth steering's cave moved to make room. Also there now: Sky and side-lighting fix (ViceTuner's addresses for that update), Remove Regional Censorship (the ELF looks for its code and writes only when it is found exactly once) and the game clock for `weather_hold_hours`.

**New in v2.0.0: the ELF also works on the newer game update.** It looks at the game's code when it attaches and picks the patch table of that build itself; on a build it does not know it writes nothing. On the newer update it writes a patch only where the game holds exactly the code it expects, so a wrong guess changes nothing. Mapped on the newer update: First person, Mandy replaces Lucia, No clothing, Weather fix, Close game fix, Skip intro logos, No Dark Edges, No Motion Blur, No depth of field, No lens flare, No Vignette (VI-Patch's version), PSSR sky flash fix, Weather fix Classic (Full weather fix gives the same 181-day cycle there, without the forecast skip), Smooth steering, Max Relationship, Markov weather / `weather_lock` and 120 Hz. Autosave, Max Strength / Cardio / Focus and Real Snow came there in v2.0.2. Not tested on a console with the newer update. Sources for the newer update: [Leonida Enhanced Edition](https://github.com/lowbit/leonida-enhanced-edition) (lowbit), [ViceTuner](https://github.com/HSgod/ViceTuner) v2.4.1 (HSgod), [gta6-sky-fix-pssr](https://github.com/Maksio2019/gta6-sky-fix-pssr) (Maksio2019), [z777za](https://github.com/z777za) (Max Relationship), [HEN Cheats Collection](https://github.com/TeeKay87/HEN-Cheats-Collection) (k4k0gh0st, TeeKay87: Mandy, No clothing, Weather fix). `PPSA38500.xml` is unchanged: it is still for the older build only.

**New in v1.0.8:** frame generation is out of the ELF (no `frame_gen` setting, nothing handed to FGNG any more). When `ps5-fg-ng.elf` runs, the ELF always waits 45 s after the game starts before it writes, and leaves FPS / 120 Hz to FGNG. This avoids the crash at the game's logo when both wrote at once.

**New in v1.0.7:** the ELF shows as **gta patch dviree** in PS5 Payload Manager's active processes (was `payload.elf`).

**New in v1.0.6:** the ELF **works beside FGNG** (frame generation, `ps5-fg-ng.elf` by Swordpdf, HSgod and Lilpez). Send `ps5-fg-ng.elf` first, then our ELF, with `frame_gen=1` in config.txt: FPS, resolution and 120 Hz are then left to FGNG, our cave patches are handed to FGNG as an XML file in `/data/ps5-fg-ng/patches/`, and the ELF waits 45 s after the game starts before it writes. Don't use Max Strength and Max Cardio together while FGNG runs (no room for FGNG's code). Also new: **better log** (clock on every line, the previous run kept in `xmlpatch-prev.log`, FGNG's own log mirrored), `pro_auto=1` turns on the PSSR sky flash fix on PS5 Pro automatically, the web UI retries its port if an old ELF still holds it, and the Autosave cave moved so FGNG's code fits.

**`PPSA38500.xml`** below. Copy it to `/data/user/patches/xml_prospero/` (or merge its `<Metadata>` entries into an existing `PPSA38500.xml`), turn on the patches you want in PS Patch System and start the game.

## Patches
| Patch | Version | By |
|---|---|---|
| Weather fix and Rain fix (ELF only) | 3.0.0 | lowbit ([Leonida Enhanced Edition](https://github.com/lowbit/leonida-enhanced-edition)) |
| Full weather fix (181 days) | 1.2.1 | Pouyatalebian ([GTAVI CustomPatch](https://github.com/Pouyapn/GTAVI_CustomPatch)), cycle by ZiZc3 |
| Remove Regional Censorship | 1.3 | exploitizm |
| Autosave Every 5 Minutes | 1.3 | exploitizm, based on [deFIATer](https://github.com/deFIATer/ps-patch-miami-complete-edition)'s relocation; preserves the hooked function's registers |
| Mandy replaces Lucia | 1.1 | ZiZc3 ([VI-Patch](https://github.com/ZiZc3/VI-Patch)) |
| No clothing (D-pad Down + R3) | 2.2 | ZiZc3 ([VI-Patch](https://github.com/ZiZc3/VI-Patch)) |
| First person (R3 + D-pad Right) | 1.0 | ZiZc3 ([VI-Patch](https://github.com/ZiZc3/VI-Patch)) |
| Smooth steering | 1.1 | Diner0l ([GTA6-Car-Smooth-Control](https://github.com/Diner0l/GTA6-Car-Smooth-Control), MIT), hot-wiring fix by lowbit ([Leonida Enhanced Edition](https://github.com/lowbit/leonida-enhanced-edition)) |
| Max Relationship | 1.0 | GTA6-PS5-Web-Trainer (relocated) |
| Max Criminal Profile | 1.0 | GTA6-PS5-Web-Trainer (relocated) |
| Sky and side-lighting fix | 1.2.1 | Pouyatalebian ([GTAVI CustomPatch](https://github.com/Pouyapn/GTAVI_CustomPatch)) |
| No Dark Edges | 1.0 | OverkillLabs3 |
| No Vignette | 1.0 | ZiZc3 |
| PSSR sky flash fix (PS5 Pro) | 1.0 | Maksio2019 |
| No Motion Blur / No depth of field / No lens flare | 1.0 | ZiZc3 |
| Skip intro logos | 1.0 | ZiZc3 |
| Close game fix | 1.0 | Eizovoid |
| Remote Play vibration fix | 1.0 | brianbri6, VibePorter ([Leonida Enhanced Edition](https://github.com/lowbit/leonida-enhanced-edition)) |

## Don't combine
- **Full weather fix (181 days)** *or* one of VI-Patch's weather fixes, not both.
- **Remove Regional Censorship** *or* VI-Patch's *Uncensored*.
- **Mandy replaces Lucia** *or* VI-Patch's *Vicky replaces Lucia*.
- **Sky and side-lighting fix** *or* **No Dark Edges**, not both.
- **No lens flare** *or* VI-Patch's *No Bloom*.
- The code caves don't overlap VI-Patch (XML or payload, per its `caves.map`), Eizovoid's or ViralDoom's collections or the HEN Cheats Collection, but **do** collide with deFIATer's Miami Complete Edition pack. Don't merge with that one.

## Notes
- Turn off **Weather fix** when ViceTuner's Weather Fix is on (same hook).
- Every patch uses `AppVer="mask"`, but the addresses only fit the game version they were made for. Don't use the XML or the ELF after a game update until the patches are updated.
- The XML is built from `asm/` by `tools/build.py`, and the code caves pass an x86-64 emulator test (`tests/emulate.py`), but have **not been tested on a PS5**. Try one patch at a time on a spare save first.
