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
- Add "Infinite Stamina (Player Only)" from the HEN Cheats Collection if the user means the stamina bar and not the Cardio skill.
- A merged v1.0.3 once the fixes above are known. Old releases v1.0.0/v1.0.1 should be deleted by the user.
- Emulator test for First person and a hook-site check against original bytes (we have no eboot here).

## Known facts
- Max Relationship and Max Criminal Profile work on hardware.
- deFIATer's Mandy is v1.0 and lacks the loaded-save fix; ours is VI-Patch 1.1, byte-identical.
- Strength/Cardio failed on hardware both with the original absolute table address and (reported again) with rip-relative.
