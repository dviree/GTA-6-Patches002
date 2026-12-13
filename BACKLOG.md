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
- **All-in-one ELF** lives in the fork dviree/GTAVI_CustomPatchyee, branch claude/blissful-euler-cdn784: Pouya's CustomPatch + Autosave + Water Sun Fix (own implementation) + ViceTuner v1.21 thread, English Web UI. Release v1.0.0 in the fork (built by its workflow). Branch e6afa81 (AMOLED theme + wait-for-ViceTuner fix) confirmed working on hardware by the user: skip intro OK with ViceTuner on. Not yet on fork main / no release. Known: ViceTuner force120 cave 0x08f69500 overlaps CustomPatch Mandy/Vicky/no_clothing caves (off in profile). User wants OFF: Infinite Stamina, NPC clothing, Smooth steering.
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
