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

- **Weather fix** *(by ZiZc3)*: on version 01.002.001 the weather gets stuck on sunny days (a game bug). This brings back rain, storms, hurricanes, fog and the four seasons.

- **Remove Regional Censorship**: clears the regional `NoDrugs` (`C001`) flag on the ANZ build, so the game no longer treats drug items as censored.

- **Autosave Every 5 Minutes**: automatically triggers the game's built-in autosave (`SARC0015`) every 5 minutes when saving is permitted, retrying every 30 seconds if blocked (such as during missions).
  The code cave preserves the hooked function's argument registers (`rdi`, `rsi`, `rdx`, `rcx`, `r8`, `r9`, `xmm0`–`xmm7`); source in [`asm/autosave.s`](asm/autosave.s).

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

- **[PS Patch System](https://github.com/illusionyy/ps-patch-system)** by illusionyy: the patch loader
- **[VI-Patch](https://github.com/ZiZc3/VI-Patch)** by ZiZc3: reference patch format and layout
