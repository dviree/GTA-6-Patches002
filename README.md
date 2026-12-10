<h1 align="center">GTA 6 Patches</h1>

<p align="center">
  <strong>Patches for Grand Theft Auto VI PS5.</strong><br>
</p>

<p align="center">
  <code>PPSA38500</code> &nbsp;&middot;&nbsp;
  <code>v01.002.001</code> &nbsp;&middot;&nbsp;
  <code>PS Patch System</code>
</p>

---

GTA 6 Patches is a set of patches for Grand Theft Auto VI, made for [PS Patch System](https://github.com/illusionyy/ps-patch-system).

---

## Patches

- **Weather fix** *(v3.3, by ZiZc3, TaPiOn- and idarius, from [VI-Patch](https://github.com/ZiZc3/VI-Patch))*: fixes the weather getting stuck in winter (a game bug). The season now follows the story chapter, as Rockstar designed it, so rain, storms and fog come back.

- **Weather fix Classic** *(by ZiZc3)*: the first Weather fix from VI-Patch 1.4. Rain, storms, fog and all seasons come back, without following the story chapters. Use this **or** Weather fix, not both.

- **Remove Regional Censorship**: clears the regional `NoDrugs` (`C001`) flag on the ANZ build, so the game no longer treats drug items as censored. Don't combine with VI-Patch's *Uncensored* patch (same address).

- **Autosave Every 5 Minutes**: automatically triggers the game's built-in autosave (`SARC0015`) every 5 minutes when saving is permitted, retrying every 30 seconds if blocked (such as during missions).
  Based on deFIATer's [Miami Complete Edition](https://github.com/deFIATer/ps-patch-miami-complete-edition) version, with two changes: the cave is at `0x0936a940` (deFIATer's `0x0936b900` collides with VI-Patch's *Unlock hidden settings*, which the VI-Patch payload turns on by default), and it also saves and restores the hooked function's argument registers (`rdi`, `rsi`, `rdx`, `rcx`, `r8`, `r9`, `xmm0`–`xmm7`). Source in [`asm/autosave.s`](asm/autosave.s). Don't enable it twice if you merge with another pack that has it.

- **Mandy replaces Lucia** *(by ZiZc3, from [VI-Patch](https://github.com/ZiZc3/VI-Patch))*: Lucia becomes Mandy, with her own face, body and outfits. Works in a new game and on loaded saves: on a save, Lucia's saved look turns into Mandy a few seconds after loading. Don't combine with VI-Patch's *Vicky replaces Lucia* (same addresses).

- **Max Strength** *(by GeeOhGee and TeeKay87, ported from the [HEN Cheats Collection](https://github.com/TeeKay87/HEN-Cheats-Collection))*: sets Strength to 100 for Jason and Lucia.

- **Max Focus** *(by GeeOhGee and TeeKay87, ported from the [HEN Cheats Collection](https://github.com/TeeKay87/HEN-Cheats-Collection))*: sets Focus to 75 for Jason and Lucia (the value the original cheat uses).
  Same logic as the original cheats (offsets + `0x400000`), rewritten so the hook leaves the game's registers, flags and SSE/AVX state untouched; source in [`asm/statcheat.s`](asm/statcheat.s). Caves at `0x0936b480`–`0x0936b64c`. Don't use the same cheats from a cheat menu at the same time.

> [!NOTE]
> All code caves sit in the page padding after `eboot.bin`'s code (`0x093692dc`–`0x0936c000`) and don't overlap anything in [VI-Patch](https://github.com/ZiZc3/VI-Patch) (XML or payload, per its `caves.map`), [Eizovoid's](https://github.com/Eizovoid/gta-vi-ps5-patches) or [ViralDoom's](https://github.com/ViralDoom/gta-vi-ps5-patches) collections or the HEN Cheats Collection. They do collide with deFIATer's Miami Complete Edition pack, so don't merge with that one.

---

## Building

The code-cave patches (Remove Regional Censorship, Autosave, Max Strength, Max Focus) are built from `asm/` into `src/PPSA38500.xml` by
`python3 tools/build.py` (needs GNU binutils); the cave and hook addresses are set in that script. `python3 tests/emulate.py src/PPSA38500.xml` runs them in an x86-64 emulator (needs `pip install unicorn`).

GitHub Actions (`.github/workflows/build.yml`) does both on every push and uploads the XML as a build artifact. To publish a release with the XML attached, push a `v*` tag, or open **Actions → Build XML → Run workflow** and enter a version such as `v1.1`.

---

## Install

You need a PS5 with **[PS Patch System](https://github.com/illusionyy/ps-patch-system)** running.

1. Copy `src/PPSA38500.xml` to `/data/user/patches/xml_prospero/` (or merge its `<Metadata>` entries into an existing `PPSA38500.xml`)
2. Turn on the patches you want in PS Patch System.
3. Start Grand Theft Auto VI.

> [!IMPORTANT]
> The patches are made for game version **01.002.001** only.

---

## Credits

- **[deFIATer](https://github.com/deFIATer/ps-patch-miami-complete-edition)**: autosave cave relocation
- **[PS Patch System](https://github.com/illusionyy/ps-patch-system)** by illusionyy: the patch loader
- **[VI-Patch](https://github.com/ZiZc3/VI-Patch)** by ZiZc3: the Weather fix patches and Mandy replaces Lucia, reference patch format and layout
- **GeeOhGee** & **[TeeKay87](https://github.com/TeeKay87/HEN-Cheats-Collection)**: Max Strength and Max Focus
- **[SoftCastleCode](https://github.com/SoftCastleCode)**: Mandy on loaded saves
- **[idarius](https://github.com/idarius)** & **[TaPiOn-](https://github.com/TaPiOn-)**: findings behind the Weather fix
