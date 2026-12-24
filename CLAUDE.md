# CLAUDE.md

VIREE VI (was GTAVI XML Patch): PS Patch System XML patches for GTA VI on PS5 (`PPSA38500`). Output: `src/PPSA38500.xml`.

## Working with the user
- The user writes Swedish, is terse and gets irritated when intent is misread. Answer in Swedish, short and concrete.
- Do exactly what was asked. Do not add other VI-Patch patches on your own ("vi ska inte ha alla hans patches").
- Never claim something works on hardware unless the user confirmed it. Emulator tests are not hardware.

## Hard rules
- **Every patch uses `AppVer="mask"`.** Never write a game version (01.002.001 etc.) in the XML, release title or notes.
- Develop and push only on `claude/blissful-euler-cdn784`. No PR unless the user asks (they have asked before: "Gör det åt mig").
- Commit trailers: `Co-Authored-By` and `Claude-Session` lines from the session reminder. No model ids in commits, PRs or code.
- Releases: creating, editing, deleting releases and pushing tags is refused (HTTP 403) from this session. Use the workflow instead:
  `gh api repos/dviree/VIREE-VI/actions/workflows/build.yml/dispatches -X POST --input - <<<'{"ref":"main","inputs":{"version":"vX.Y.Z"}}'`
  The version **must start with `v`**. The workflow only exists on `main`, so merge the branch first.

## Build and test
- `src/PPSA38500.xml` is partly generated. Do not hand-edit generated caves: change `asm/*.s`, `blobs/*.json` or the table in `tools/build.py`, then run `python3 tools/build.py`.
- `python3 tools/build.py --check` fails when the XML is stale. CI runs it.
- Payload ELF (`payload/`): after any XML change run `python3 tools/gen_payload.py` (CI runs `--check`). The newer game update's table: edit `blobs/b3.json`, run `python3 tools/b3.py` (CI runs `--check`); the ELF picks the table by build at attach. The radio station's code in the game: edit `asm/station.c`, run `python3 tools/station.py` (CI runs `--check`). Tests: `python3 tests/emulate_payload.py`, `python3 tests/emulate_station.py`, `gcc -w -Ipayload -Ipayload/core tests/payload_host.c -o /tmp/xp_host -lpthread && /tmp/xp_host`. Build: `make -C payload PS5_PAYLOAD_SDK=<sdk>`.
- `python3 tests/emulate.py src/PPSA38500.xml` (Unicorn + Capstone, `pip install unicorn capstone`). Must print `FAILS: 0`.
- A new patch needs: XML entry (copy the `<Metadata>` header from the source pack, set `AppVer="mask"` and `Title="VIREE VI"`), a row in `tools/build.py` if it is generated, README line, `.github/release-notes.md` row, and ideally an emulator test.

## Address facts
- XML address = RVA + 0x400000. Free code-cave area: `0x093692DC`-`0x0936C000` (page padding after .text).
- Caves must not overlap each other. `tools/build.py` checks this. Compare against VI-Patch `src/caves.map` before choosing a spot.
- No absolute addresses inside caves: use rip-relative (`abs2rip` in build.py converts `mov r64, imm32` to `lea`).
- Source repos are cloned under `/home/user/ext3/` (ZiZc3 VI-Patch, Eizovoid, ViralDoom, deFIATer Miami pack in `miami/`). They may be gone in a new container.

## Memory files
Update `BACKLOG.md` and `SNAPSHOT.md` at the end of every task: move finished items out, add new bugs, keep the RESUME HERE block current.
