# BACKLOG

## >RESUME HERE
Waiting on hardware results from the user. Do not change patch code before these arrive.
1. **Max Strength / Cardio / Focus show no change** in the fitness app or stats menu. Diagnostics sent:
   - `diagnostics/PPSA38500-F1-hook-reached.xml`: crashes when the Strength hook runs. No crash after sprinting/fighting => hook never reached on the user's build.
   - `diagnostics/PPSA38500-F2-character-found.xml`: crashes when a character entry is found. F1 crash + F2 no crash => table `0x0b543d30` is wrong.
   - `diagnostics/PPSA38500-C-HEN-original-stats.xml`: TeeKay87's original caves, byte for byte.
2. **Mandy on a saved file** works in `PPSA38500-D-mandy-only.xml` but not in the full pack. Next: test `PPSA38500-E-without-npc-and-firstperson.xml`, then bisect the other patches (NPC and First person hook the same function as Mandy).
3. **NPC no clothing** works. The user's upload equals A (absolute addresses) — ask whether B (rip-relative, in v1.0.2) also works. If not, revert NPC to the absolute version.

## Open ideas
- **All-in-one ELF** (fork dviree/GTAVI_CustomPatchyee): release v1.0.1 = Pouya CustomPatch + Autosave (cave 0x08f6aeb0), English AMOLED Web UI, user profile as defaults incl. fps_60/res_1080p/ps5_pro_pssr. ViceTuner removed (broke skip_intro/close_fix, user: "fungerar ej"); Water Sun Fix removed (crashed the game on hardware). User wants OFF: Infinite Stamina, NPC clothing, Smooth steering.
- **Water Sun Fix** (Diner0l/GTA6-Water-Sun-Fix, GPL-3.0): patches 4 GPU shaders found by signature scan at runtime, so it cannot be an XML patch. Only possible as a payload ELF (candidate for our own ELF). Source checks 01.002.001; the user is on 01.002.002, shader bytes unverified there.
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
- Open: move Max Strength/Cardio out of that range if the user wants them with ViceTuner. Free gap 0x0936b992-0x0936ba9f (VI-Patch map) fits one of them.

## Pouya moved (2026-12-19)
- New repo: https://github.com/Pouyapn/GTAVI_CustomPatch (docs + release ELF only, no source). Old Pouyatalebian/GTAVI_CustomPatch is gone.
- v1.2.1 rebuild (sha256 107c8d82...ef43): web_auto_open hotfix, Safe-Skip singleton, notification tag. Same 49 patches/keys; weather and sky bytes identical to our XML. Nothing to port.
