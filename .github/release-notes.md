Patches for **Grand Theft Auto VI** (PS5, `PPSA38500`), for [PS Patch System](https://github.com/illusionyy/ps-patch-system).

## Download
**`GTAVI_XML_Patch.elf`** (new): the same patches as a PS5 payload plus Markov weather (the weather changes every few minutes in natural steps). Also has ViceTuner's FPS patches (60 FPS, 55 % internal resolution, 120 Hz) as plain patches, so you don't need ViceTuner next to it (don't run both). Load the ELF **before** you start the game (needed for 120 Hz). Config in `/data/gtavi_xml/config.txt`, log in `/data/gtavi_xml/xmlpatch.log`. Use the ELF or the XML, not both. New in the ELF: **Real Snow** from Pouya's CustomPatch v1.6.0-test (snowfall, snow on the ground and snow weather FX; `weather_snow=1`, `snow_intensity=1..3`), a **Crash Guard** that turns snow off if the game crashes within 60 s, **auto update** through PS5 Payload Manager's Payload API when the ELF is installed from our Payload Manager source, and **visible weather**: the weather type is held directly as in Pouya's CustomPatch, with 13 weathers for `weather_lock` (hurricane, thunderstorm, sandstorm, fog …) `weather_hold_hours=48` game hours per weather, a **web UI** on `http://<PS5 IP>:8095/` (radio, song upload, weather, patches, log) **frame generation** (FGNG by HSgod and Lilpez, started with the ELF; its settings on port 8111) and **Custom radio**: your own music while you drive, with VI-Patch's radio player (songs in `/data/vi-patch/radio/`; set the game radio to Off).

**`PPSA38500.xml`** below. Copy it to `/data/user/patches/xml_prospero/` (or merge its `<Metadata>` entries into an existing `PPSA38500.xml`), turn on the patches you want in PS Patch System and start the game.

## Patches
| Patch | Version | By |
|---|---|---|
| Weather fix (story-aware) | 3.3 | ZiZc3, TaPiOn-, idarius ([VI-Patch](https://github.com/ZiZc3/VI-Patch)) |
| Weather fix Classic | 1.0 | ZiZc3 |
| Full weather fix (181 days) | 1.2.1 | Pouyatalebian ([GTAVI CustomPatch](https://github.com/Pouyapn/GTAVI_CustomPatch)), cycle by ZiZc3 |
| Remove Regional Censorship | 1.3 | exploitizm |
| Autosave Every 5 Minutes | 1.3 | exploitizm, based on [deFIATer](https://github.com/deFIATer/ps-patch-miami-complete-edition)'s relocation; preserves the hooked function's registers |
| Mandy replaces Lucia | 1.1 | ZiZc3 ([VI-Patch](https://github.com/ZiZc3/VI-Patch)) |
| No clothing (D-pad Down + R3) | 2.2 | ZiZc3 ([VI-Patch](https://github.com/ZiZc3/VI-Patch)) |
| First person (R3 + D-pad Right) | 1.0 | ZiZc3 ([VI-Patch](https://github.com/ZiZc3/VI-Patch)) |
| Smooth steering | 1.0 | Diner0l ([GTA6-Car-Smooth-Control](https://github.com/Diner0l/GTA6-Car-Smooth-Control), MIT) |
| Max Strength | 1.3 | GeeOhGee, TeeKay87 ([HEN Cheats Collection](https://github.com/TeeKay87/HEN-Cheats-Collection)), ported and hardened |
| Max Cardio | 1.1 | GeeOhGee, TeeKay87, ported and hardened |
| Max Focus (75) | 1.3 | GeeOhGee, TeeKay87, ported and hardened |
| Max Relationship | 1.0 | GTA6-PS5-Web-Trainer (relocated) |
| Max Criminal Profile | 1.0 | GTA6-PS5-Web-Trainer (relocated) |
| Sky and side-lighting fix | 1.2.1 | Pouyatalebian ([GTAVI CustomPatch](https://github.com/Pouyapn/GTAVI_CustomPatch)) |
| No Dark Edges | 1.0 | OverkillLabs3 |
| No Vignette | 1.0 | ZiZc3 |
| PSSR sky flash fix (PS5 Pro) | 1.0 | Maksio2019 |
| No Motion Blur / No depth of field / No lens flare | 1.0 | ZiZc3 |
| Skip intro logos | 1.0 | ZiZc3 |
| Close game fix | 1.0 | Eizovoid |

## Don't combine
- Only one of **Weather fix**, **Weather fix Classic** and **Full weather fix (181 days)**.
- **Remove Regional Censorship** *or* VI-Patch's *Uncensored*.
- **Mandy replaces Lucia** *or* VI-Patch's *Vicky replaces Lucia*.
- Don't run Max Strength / Cardio / Focus from a cheat menu at the same time.
- **Sky and side-lighting fix** *or* **No Dark Edges**, not both.
- **No lens flare** *or* VI-Patch's *No Bloom*.
- The code caves don't overlap VI-Patch (XML or payload, per its `caves.map`), Eizovoid's or ViralDoom's collections or the HEN Cheats Collection, but **do** collide with deFIATer's Miami Complete Edition pack. Don't merge with that one.

## Notes
- Max Strength and Max Cardio sit outside ViceTuner's code caves (`0x0936B400`-`0x0936B62F`), so they work next to ViceTuner. Turn off **Weather fix** when ViceTuner's Weather Fix is on (same hook).
- Every patch uses `AppVer="mask"`, but the addresses only fit the game version they were made for. Don't use the XML or the ELF after a game update until the patches are updated.
- The XML is built from `asm/` by `tools/build.py`, and the code caves pass an x86-64 emulator test (`tests/emulate.py`), but have **not been tested on a PS5**. Try one patch at a time on a spare save first.
