<h1 align="center">VIREE VI</h1>

<p align="center">
  <strong>Patches for Grand Theft Auto VI PS5.</strong><br>
</p>

<p align="center">
  <code>PPSA38500</code> &nbsp;&middot;&nbsp;
  <code>AppVer mask</code> &nbsp;&middot;&nbsp;
  <code>PS Patch System</code>
</p>

---

VIREE VI is a set of patches for Grand Theft Auto VI, made for [PS Patch System](https://github.com/illusionyy/ps-patch-system).

---

## Patches

### Gameplay

- **Full weather fix (181 days)** *(v1.2.1, by [Pouyatalebian](https://github.com/Pouyatalebian/GTAVI_CustomPatch), cycle by ZiZc3)*: Pouya's weather fix from GTAVI CustomPatch, as plain byte patches: a 181-day weather cycle plus `GetForecastForDate` turned into `xor eax,eax; ret`, so the weather no longer gets stuck and the forecast gives no errors. The seasons do not follow the story. For rain that really rains, the ELF also has Leonida's Rain fix (`rain_fix`).
- **Sky and side-lighting fix** *(v1.2.1, by [Pouyatalebian](https://github.com/Pouyatalebian/GTAVI_CustomPatch))*: Pouya's sky fix, on in his Recommended settings together with Full weather fix. The 5 sky and side-shadow loads read safe `.rodata` constants (1.0 ×4 / 0.0 ×4) instead. Patches the same 5 instructions as No Dark Edges, so use one or the other.

- **Remove Regional Censorship**: clears the regional `NoDrugs` (`C001`) flag on the ANZ build, so the game no longer treats drug items as censored. Don't combine with VI-Patch's *Uncensored* patch (same address).

- **Autosave Every 5 Minutes**: automatically triggers the game's built-in autosave (`SARC0015`) every 5 minutes when saving is permitted, retrying every 30 seconds if blocked (such as during missions).
  Based on deFIATer's [Miami Complete Edition](https://github.com/deFIATer/ps-patch-miami-complete-edition) version, with two changes: the cave is at `0x0936a600` (`0x0936a800`, where it was before, is also used by other packs, and then it was skipped; deFIATer's `0x0936b900` collides with VI-Patch's *Unlock hidden settings*; our earlier `0x0936baa0` left FGNG frame generation too little room in the code padding), and it also saves and restores the hooked function's argument registers (`rdi`, `rsi`, `rdx`, `rcx`, `r8`, `r9`) and SSE state. Source in [`asm/autosave.s`](asm/autosave.s). Don't enable it twice if you merge with another pack that has it.

- **Mandy replaces Lucia** *(by ZiZc3, from [VI-Patch](https://github.com/ZiZc3/VI-Patch))*: Lucia becomes Mandy, with her own face, body and outfits. Works in a new game and on loaded saves: on a save, Lucia's saved look turns into Mandy a few seconds after loading. Don't combine with VI-Patch's *Vicky replaces Lucia* (same addresses).

- **No clothing** *(v2.2, by ZiZc3, from [VI-Patch](https://github.com/ZiZc3/VI-Patch))*: hold **D-pad Down** and press **R3** to take the clothes off; do it again to put them back on. Works on Jason, Lucia, Mandy and Vicky, and story scripts no longer re-dress Lucia while undressed. The same patch is in deFIATer's Miami pack at relocated addresses; this is VI-Patch's original layout, which fits the other patches here.
- **First person** *(v1.0, by ZiZc3, from [VI-Patch](https://github.com/ZiZc3/VI-Patch))*: press **R3 + D-pad Right** to switch between first and third person. VI-Patch's original code and addresses, unchanged.
- **Smooth steering** *(v1.1, by [Diner0l](https://github.com/Diner0l/GTA6-Car-Smooth-Control), MIT; hot-wiring fix by [lowbit](https://github.com/lowbit/leonida-enhanced-edition))*: hot-wiring and the game's other stick games get the normal stick; in a vehicle the left stick steers gently around the centre and harder towards the edge (curve `x·(0.4 + 0.6·x²)`); full lock is unchanged and nothing changes on foot. The original code, moved to `0x09369380` (its own spot collides with Max Criminal Profile), with its four absolute addresses rewritten as rip-relative `lea`s. It keeps 0x14 bytes of state at `0x0ebc5f00`.

- **Max Focus** *(by GeeOhGee and TeeKay87, ported from the [HEN Cheats Collection](https://github.com/TeeKay87/HEN-Cheats-Collection))*: sets Focus to 75 for Jason and Lucia (the value the original cheat uses). Source in [`asm/statcheat.s`](asm/statcheat.s). Don't use the same cheat from a cheat menu at the same time.

- **Max Relationship** *(from GTA6-PS5-Web-Trainer, via deFIATer's Miami pack)*: sets the relationship score to its maximum.

- **Max Criminal Profile** *(from GTA6-PS5-Web-Trainer, via deFIATer's Miami pack)*: sets your profile to Professional.
  Both are the original machine code, moved to free space (`0x0936ad20` and `0x0936a940`) because the Miami pack's addresses collide with VI-Patch's *No clothing* and *Gyro aim*.

### Performance & visuals

These are the same bytes as in [VI-Patch](https://github.com/ZiZc3/VI-Patch) for 01.002.001 (first taken from deFIATer's Miami pack).

- **No Dark Edges** *(OverkillLabs3)*: removes the heavy darkening at the screen edges (the post FX gradient filter, not the vignette).
- **No Vignette** *(ZiZc3)*: removes the dark corners when driving fast or aiming. Works together with No Dark Edges.
- **PSSR sky flash fix (PS5 Pro)** *(v1.0, by [Maksio2019](https://github.com/Maksio2019/gta6-sky-fix-pssr))*: on a PS5 Pro with PSSR the sky no longer flashes. One byte: the game's PSSR exposure flags go from 1 to 3 (auto exposure), so PSSR measures the exposure itself. Does nothing on a base PS5 or with TAA. Off by default in the ELF (`pssr_sky_flash_fix_ps5_pro=1`).
- **No Motion Blur** *(ZiZc3)*: fully disables motion blur.
- **No depth of field** *(ZiZc3)*: turns off the depth of field blur.
- **No lens flare** *(ZiZc3)*: removes lens flares from the sun and lights. Don't combine with VI-Patch's *No Bloom* (same addresses).
- **Skip intro logos** *(ZiZc3)*: skips the Rockstar logo movie.
- **Close game fix** *(Eizovoid)*: fixes the hang and the `CE-108255-1` error when you close the game after loading a save. It must be in within about 6 s of the game start: load the ELF before the game.
- **Remote Play vibration fix** *(brianbri6 and VibePorter, via [Leonida Enhanced Edition](https://github.com/lowbit/leonida-enhanced-edition))*: controller vibration over Remote Play. On by default in the ELF (`remote_play_vibration_fix=0` turns it off). Leonida lists it as only partly tested on the newer game update; not tested on a console by us.

> [!NOTE]
> All code caves sit in the page padding after `eboot.bin`'s code (`0x093692dc`–`0x0936c000`) and don't overlap anything in [VI-Patch](https://github.com/ZiZc3/VI-Patch) (XML or payload, per its `caves.map`), [Eizovoid's](https://github.com/Eizovoid/gta-vi-ps5-patches) or [ViralDoom's](https://github.com/ViralDoom/gta-vi-ps5-patches) collections or the HEN Cheats Collection. They do collide with deFIATer's Miami Complete Edition pack, so don't merge with that one.

---


## ELF payload (VIREE_VI.elf)
The same patches as the XML, as a PS5 payload, plus **Markov weather**: every few minutes the weather moves to the next cycle (Sunny, Rain, Fog, Storm) by a Markov chain, so it changes in natural steps. While it runs it also replaces the weather a mission asks for.

- Load `VIREE_VI.elf` with your ELF loader before you start the game. Don't use it together with the XML in PS Patch System.
- Config: `/data/viree_vi/config.txt` (created on first run; 1 = on, 0 = off; restart the game after a change). Log: `/data/viree_vi/viree_vi.log`.
- On by default (the maintainer's own settings): Leonida's Weather fix and Rain fix, Remove Regional Censorship, Autosave, Max Focus, Close game fix, Remote Play vibration fix, Skip intro logos, No Dark Edges, No Motion Blur, No depth of field, No Vignette, Max Relationship, Max Criminal Profile, Smooth steering. Everything else is off until you turn it on.
- 120 Hz output taken from ViceTuner v1.32 (HSgod), as plain byte patches (no ViceTuner code runs): `refresh_hz=auto` (HDMI 120 Hz if the TV supports it, else 60 Hz; `120` does the same; `60` turns it off). Load the ELF before you start the game: it freezes the game for a moment at launch to put ViceTuner's sceVideoOutOpen wrapper in place. The FPS cap and internal resolution settings (`fps`, `res_pct`) are gone: the game keeps its own values. If you use ViceTuner or FGNG for those, set `refresh_hz=60` next to ViceTuner; next to FGNG the ELF does not hook the screen itself but sets FGNG's Frame Rates from 30 to 60 to 40 to 120 (`auto`: PS5 Pro only, `120`: any console, `60`: left alone).
- Turn off ViceTuner's Weather Fix when you use `weather_markov` (same hook; the ELF then leaves the weather alone).
- **Real Snow** (ported from Pouya's GTAVI CustomPatch v1.6.0-test, on by default): snowfall, snow on the ground, grass and roads, and snow weather FX. `weather_snow=1` on, `0` off; `snow_intensity=1` light, `2` normal, `3` heavy (default). Both can be changed while you play (read every 5 s); turning it off puts every game value back. Starts 20 s after the game is attached. Log lines: `snow: ON`, `snow: ground stage 1/2/3`.
  The flakes, the repeated request for the ground cover and the fuller cover are from [Dynamic Weather & Seasons](https://github.com/kGierek/dynamic-weather-seasons) 0.9.1 (kGierek, GPL-3.0): flakes borrow the hail's pictures (the game does not load those of its own snow) and are gone where they land instead of bouncing, and slopes, trees and roofs get snow too. Not tested on a console yet.
- **Max Focus in the save** (`max_focus_save=1`, off by default, ELF only): Focus 4/4 for Jason and Lucia in the stats menu, about a minute after the game starts. The game saves it. Your own levels are kept first in `/data/viree_vi/max_focus_backup.txt` (no file, no change); `max_focus_save=0` puts them back, then save the game. Focus trained while it was on is not kept. Strength and Cardio are never written. Place found by [GronedWaffel](https://github.com/GronedWaffel/Caminos-GTA-6-Mod-Menu) (Caminos), own code (`payload/focus.h`). Not confirmed on a console.
- **Weather fix** (`leonida_weather_fix=1`, on by default; from [Leonida Enhanced Edition](https://github.com/lowbit/leonida-enhanced-edition)): weather a mission or script left locked is let go (10 game minutes after a save, or after a whole game day), timed weather that is over is cleared, and the season follows the story. Data writes only. It rests while `weather_markov=1` or `weather_lock` choose the weather. ELF only.
- **Rain fix** (`rain_fix=1`, on by default; from [Leonida Enhanced Edition](https://github.com/lowbit/leonida-enhanced-edition)): rain days really rain. The seasons' rain weather has a rain level but points at clouds without cover, so the forecast says rain and it stays dry; those weather types get the game's own RAIN or OVERCAST clouds. Data only, put back when you turn it off. ELF only, both game builds. While snow is on it snows instead. Not tested on a console by us.
- **Water Sun Fix** (`water_sun_fix=0`, **off** by default; [GTA6-Water-Sun-Fix](https://github.com/Diner0l/GTA6-Water-Sun-Fix) by Diner0l, GPL-3.0-or-later, search from Leonida): the sun's path on water dims when clouds cover the sun. It patches four shaders in the GPU's memory, found by their exact bytes, so it can't be an XML patch and takes a minute or so to show. Nothing is written unless all four are found. If the game dies within 60 s of it going on, the next start turns it off. Not tested on a console by us; an earlier version crashed the maintainer's game. Both can be changed while you play.
- **Auto update** (`auto_update=1`): if you installed the ELF from our source in itsPLK's PS5 Payload Manager (0.6.5+, Settings → Payload API on), the ELF asks the manager's Payload API for a new version when no game is running (at start, then every 6 hours), lets the manager download and check it, starts the new copy and exits. `auto_update=0` turns it off.
- `weather_hold_hours=48` (default): each weather lasts 48 hours on the game clock (read from the game, about 96 real minutes; sleeping or skipping time counts). `0` = the old `weather_interval_min` real minutes. If the game changes the weather, Markov re-asserts it up to 3 times per game hour.
- `weather_lock=hurricane` keeps that weather; `off` lets Markov choose. Names: sunny, clouds, overcast, dark_overcast, misty, fog, drizzle, shower, rain, thunder, thunderstorm (storm), hurricane, sandstorm. Can be changed while you play.
- The weather is set the GTAVI CustomPatch way: the weather type is written every second and the game's own forced/script weather is cleared. If the weather table can't be read, the old mailbox method is used.
- While snow is on, Markov weather waits (a weather change right after snow went on crashed the game once).
- **Web UI**: open `http://<PS5 IP>:8095/` on your phone or PC (on iPhone: Safari → Share → Add to Home Screen gives an app icon). On the PS5 the ELF adds a **VIREE VI** tile to the Media tab (web app `GTXP00001`, the same way ViceTuner adds its tile) that opens the web UI. Radio controls and song upload, weather and snow (applied within 5 s), every patch switch and the log. `web_ui=0` turns it off. Under every patch it says whether it is in the game, skipped (and why), waiting for the game or off.
- **Custom radio** (`custom_radio=1`): plays your own music (MP3, FLAC, OGG, WAV) while you drive, with VI-Patch's radio player (`vi-radio.elf`, embedded unchanged, the same player GTAVI CustomPatch v1.6.0 uses). Put songs in `/data/vi-patch/radio/` (subfolders = playlists, `cover.jpg` = picture) or a `radio` folder on USB, or upload them in the web UI. The player starts 15 s after the game, through the ELF loader on port 9021. `radio_mode=car` plays only in vehicles, `always` (and on the newer game update in any case) everywhere; `radio_volume=0..100`. It plays next to the game: set the game radio to Off (or use the station below). Log lines: `radio: player started`; the player's own log is `/data/vi-patch/radio/radio.log`.
- **Radio station in the car** (`radio_station=1`, on by default when there are songs, **not confirmed on a console**): your music becomes the station **VIREE VI**, last on the game's radio wheel, played by the game's own radio. From [Leonida Enhanced Edition](https://github.com/lowbit/leonida-enhanced-edition) by lowbit, built on [VI-Patch](https://github.com/ZiZc3/VI-Patch) by ZiZc3: a hidden station of the game (Thrillbilly Mud Club Radio) is unlocked and gets your music. Switch it on or off in the web UI (Radio); it needs `custom_radio=1` and songs, `radio_mode` is not used. Next / previous song: in the web UI. With several folders the first one plays. If another mod already uses the game's radio nothing is changed and the music plays the usual way. If the game closes within 60 s of the station coming on or of its first song, the station is turned off at the next start. Don't combine it with VI-Patch's or Leonida's own Custom radio.
- **Beside FGNG** (`ps5-fg-ng.elf`, FrameGen NextGeneration by Swordpdf, after LPZ Framegen by HSgod and Lilpez, sent as its own payload; [FGNG Community](https://github.com/johnnybarroso/ps5-fgng-gta6-ppsa01547) by johnnybarroso for the newer game update): this ELF has no frame generation of its own. While FGNG runs, the patches that are on are handed to it as `/data/ps5-fg-ng/patches/viree_vi.xml` (and `xml_patches=1` is set in its settings, unless you have XML files of your own there): FGNG puts them in while the game is stopped at its launch, before the game runs. One FGNG refuses (its own code or patch is on that place) is written by this ELF 45 s later. When FGNG leaves a start alone (its Auto-Launch is Off), this ELF goes in at once, 120 Hz too. 120 Hz output is otherwise FGNG's: `refresh_hz` sets its 40 to 120 mode, from the next game start. FGNG's log is copied into ours. `pro_auto=1` (default) turns on the PSSR sky flash fix on a PS5 Pro. Tried with FGNG's own planner on a PC, not confirmed on a console.
- **Newer game update**: at each attach the ELF tells the game builds apart by their code (Leonida Enhanced Edition's windows, the PSSR site) and uses the patch table of that build (`payload/patches_b3.h`, generated by `tools/b3.py` from `blobs/b3.json`). On the newer update a line is written only where the game holds exactly the expected bytes (a cave: zeros), so nothing is written over code it does not know; on an unknown build nothing is written at all. Mapped there: First person, Mandy replaces Lucia, No clothing, Weather fix (story-aware), Close game fix, Skip intro logos, No Dark Edges, No Motion Blur, No depth of field, No lens flare, No Vignette (VI-Patch's version), PSSR sky flash fix, Weather fix Classic, Full weather fix (with the forecast skip), Smooth steering (Leonida's port of Diner0l's code, moved to our cave, state in a zero-xref .bss spot), Max Relationship (z777za's code, moved to our cave), Markov weather (weather block from ViceTuner's CWeather address; written only once the weather table is found there; no mailbox; the game clock is read as a full date and time at Leonida's address and only trusted when the date is valid; if the hour stands still for 10 minutes the ELF counts 2 real minutes per game hour instead), 120 Hz (ViceTuner v2.4.1's build profile). Mandy, No clothing and Weather fix from VI-Patch's port (ZiZc3, TaPiOn-, idarius), at its cave places; their hook bytes from the HEN Cheats Collection's port (k4k0gh0st, TeeKay87). Sky and side-lighting fix uses ViceTuner's addresses for that update. Max Criminal Profile is VI-Patch's No criminal profile there (crimes no longer lower it, always Professional). Remove Regional Censorship sits at the place VI-Patch's port uses for Uncensored. Autosave and Max Strength / Cardio / Focus are our own code assembled with that update's addresses, and Real Snow uses its addresses too; those were found by comparing the game code of both builds (`tools/match_builds.py`). Every patch in the ELF now has an entry there. Not tested on a console with the newer update.
- **Crash Guard**: when snow goes on, the ELF writes `/data/viree_vi/applying.guard` and removes it after 60 s. If the game died before that, the next start turns `weather_snow` off in the config and says so in a notification (`CrashGuard 60s` in the log). Set it back to 1 to try again.

## Building

The code-cave patches are built into `src/PPSA38500.xml` by `python3 tools/build.py` (needs GNU binutils and `pip install capstone`): Remove Regional Censorship, and Autosave from `asm/`, and Max Relationship and Max Criminal Profile by relocating their original machine code from `blobs/`. The cave and hook addresses are set in that script. `python3 tests/emulate.py src/PPSA38500.xml` runs them in an x86-64 emulator (needs `pip install unicorn`).

GitHub Actions (`.github/workflows/build.yml`) does both on every push and uploads the XML as a build artifact. To publish a release with the XML attached, push a `v*` tag, or open **Actions → Build XML → Run workflow** and enter a version such as `v1.1`.

---

## Install

You need a PS5 with **[PS Patch System](https://github.com/illusionyy/ps-patch-system)** running.

1. Copy `src/PPSA38500.xml` to `/data/user/patches/xml_prospero/` (or merge its `<Metadata>` entries into an existing `PPSA38500.xml`)
2. Turn on the patches you want in PS Patch System.
3. Start Grand Theft Auto VI.

> [!IMPORTANT]
> Every patch uses `AppVer="mask"`, so it is applied to any game version.

---

## Credits

- Rain fix: [Leonida Enhanced Edition](https://github.com/lowbit/leonida-enhanced-edition) by lowbit. Water Sun Fix: [Diner0l](https://github.com/Diner0l/GTA6-Water-Sun-Fix) (GPL-3.0-or-later), with lowbit's search.
- Newer game update: [Leonida Enhanced Edition](https://github.com/lowbit/leonida-enhanced-edition) by lowbit (ported VI-Patch lines, build windows, Smooth steering port), [ViceTuner](https://github.com/HSgod/ViceTuner) v2.4.1 by HSgod (120 Hz / weather addresses), [gta6-sky-fix-pssr](https://github.com/Maksio2019/gta6-sky-fix-pssr) by Maksio2019 (PSSR site), [z777za](https://github.com/z777za/GTA6-PPSA01547-01.003.001-SHN) (Max Relationship), [HEN Cheats Collection](https://github.com/TeeKay87/HEN-Cheats-Collection) (k4k0gh0st, TeeKay87: Mandy, No clothing, Weather fix).

- **[deFIATer](https://github.com/deFIATer/ps-patch-miami-complete-edition)**: autosave cave relocation
- **[PS Patch System](https://github.com/illusionyy/ps-patch-system)** by illusionyy: the patch loader
- **[VI-Patch](https://github.com/ZiZc3/VI-Patch)** by ZiZc3: the 181-day cycle in Full weather fix and Mandy replaces Lucia, reference patch format and layout, and the radio player `vi-radio.elf` (with **[lowbit](https://github.com/lowbit)**; decoders from dr_libs by mackron and stb_vorbis by Sean Barrett)
- **[Leonida Enhanced Edition](https://github.com/lowbit/leonida-enhanced-edition)** by lowbit: the radio station in the car (`asm/station.c`, `payload/station.h`), on top of ZiZc3's work in VI-Patch
- **brianbri6** & **VibePorter**: Remote Play vibration fix
- **Criminal**, **Raul**, **[HSgod](https://github.com/HSgod/ps5-fpsunlocker-gta6)**, **[OverkillLabs3](https://github.com/OverkillLabs3)**, **[Eizovoid](https://github.com/Eizovoid/gta-vi-ps5-patches)**: the performance and visual patches
- **GeeOhGee** & **[TeeKay87](https://github.com/TeeKay87/HEN-Cheats-Collection)**: Max Focus
- **GTA6-PS5-Web-Trainer**: Max Relationship and Max Criminal Profile
- **[SoftCastleCode](https://github.com/SoftCastleCode)**: Mandy on loaded saves
- **Swordpdf** (FGNG, github.com/Swordpdf/ps5-fgng), **HSgod** & **Lilpez** (LPZ Framegen): FGNG frame generation, which this ELF works beside
