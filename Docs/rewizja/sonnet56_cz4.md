# Review: town dressing, scripts and docs

I ran nothing (no build, game or editor). Everything below comes from reading code, assets and existing logs.

## 1. Findings

| ID | Severity | File:line | What is wrong | Scenario in the game | Suggested fix | Status |
|---|---|---|---|---|---|---|
| 1 | **critical** | `Scripts/make_materials_nature.py:924`, `Scripts/make_materials.py:533` | Nature material instances use parent `/Game/Materials/M_Paint`, which `make_paint_styles()` deletes. `Saved/package.log` lists 12 broken ones: Bark, BarkLight, Fruit, GlazeBlue, GlazeTeal, Soil, StemGreen, StoneWarm, Terracotta, TerracottaOld, WoodBox, WoodDark. | Trunks, pots, soil, window boxes, fruit and stone trim render with Unreal's default material, not their colours. `watch.log` shows the same load errors. | Point `PP` at the right `M_Paint_S<n>`, regenerate the instances, and fail packaging on "does not exist". | Confirmed from logs and assets. I did not see it on screen. |
| 2 | **high** | `Source/Overprint/OPDress.cpp:639` | `static Placed` arch list is cleared only when `Idx == 0`. Slot 0 is a wall slot, so arches never reach that branch. | Play a match, return to the menu, start or join another in the same process. Every arch is within 600 cm of its own old record, so all arches are missing. | Clear the list at the start of `OPDress::Build`. | Confirmed by reading |
| 3 | medium | `Source/Overprint/OPDressNature.cpp:227` | `LemonPot` at 0.42 scale on top of cover is about 118 cm tall and 90 cm wide, with no collision. The lowest decor setting hides it. | Behind a 1 m crate, a High player loses sight of a standing enemy's head in the leaves. A Low player sees it. Bullets pass through. | No tall foliage on playable cover, or keep it under about 20 cm. | Confirmed for size and placement; crown density unsure |
| 4 | medium | `Scripts/publish.sh:7-16` | Epic protection is a deny list of four paths, and the check uses the same list. | An Epic asset copied or derived into any new folder is published to the public repository. I found no current leak. | Allow only known own `Content/` folders and abort on anything else. | Confirmed (design risk) |
| 5 | medium | `Scripts/package.sh:11,14` | Build and UAT failures are swallowed with `|| true`. Cook warnings are not checked. | A failed package leaves the old `Dist`, which looks like a success and can be released. Finding 1 slipped through unnoticed. | Check exit codes and "BUILD SUCCESSFUL", and scan for missing dependencies. | Confirmed |
| 6 | medium | `Scripts/package.sh:5` | The default ref is `origin/main`, but work is on `scalanie`. The release wrapper `Saved/pktest.sh` is untracked and in a gitignored folder. | Running `package.sh` as CLAUDE.md describes ("last commit") can package an old version. The wrapper can be lost. | Default to `HEAD` and move the wrapper into `Scripts/`. | Confirmed |
| 7 | medium | `Scripts/make_materials.py:241` | Floor wall-AO still maps the old 60×48 m area (`6000, 4800`). The map and the AO texture are 112×100 m. | Floor shading near walls lands in the wrong places and is clamped in the outer parts. Visibility depends on how much paving covers the floor. | Pass the map size as a parameter and regenerate. | Confirmed in script; visual impact unsure |
| 8 | medium | `Source/Overprint/OPDressNature.cpp:198-199` | Ivy and bougainvillea stick out about 31–35 cm from walls; the generator notes say 12–26 cm. No collision. | An enemy hugging a wall, seen along it, is partly hidden by leaves. | Scale depth down to about 12 cm. | Confirmed from mesh bounds; how much it hides is unsure |
| 9 | low | `Source/Overprint/OPEnv.cpp:256-269`, `OPKit.cpp:47`, `OPDress.cpp:121` | The Detail parameter is not reapplied when settings change. Materials assigned on the mesh itself never get the Low version. | Switching to Low mid-match keeps costly wall detail until a reload. Low also saves less than expected. | Reapply materials on change and cover all slots. | Confirmed |
| 10 | low | `Scripts/swrun.sh:13,16` | The process filter is hard-coded to `Wk_swiatlo`. | In the main copy the wait loop exits at once, so perf runs overlap and give empty or wrong numbers. | Filter by the current project path. | Confirmed |
| 11 | low | `Scripts/fxrun.sh:3`, `fxs.sh:3`, `kitrebuild.sh:4`, `nettest_an_wk.py:3` | Paths point to old worktrees. | Tests run or analyse a stale copy and report on the wrong code. | Derive paths from the script location, or delete. | Confirmed |
| 12 | low | `Scripts/perfwall.sh` | Overwrites assets in `Content/` with A/B copies. | An interrupted run leaves old materials that may get committed. | Restore with a `trap`, or work in a copy. | Confirmed by reading |
| 13 | low | `Scripts/prune_apply.py:36` | Deletes unreferenced assets with no dry run, based on a hard-coded root list. | A stale root list deletes assets that are still needed. | Delete the one-off script. | Confirmed |
| 14 | low | `Scripts/kit_registry.py:54` | New rows are merged over old ones. | Pieces removed from the generator stay in the `.inc` table for good. | Regenerate the whole table. | Confirmed |
| 15 | low | `Scripts/make_materials_nature.py`, `make_kit_materials.py`, `kit.sh` | Regeneration depends on script order. The noise PNG lives in gitignored `Saved/`, and no wrapper runs `gen_noise_bank.py`. | A fresh clone cannot rebuild the materials from scratch. | One ordered regeneration script. | Confirmed by reading |
| 16 | low | `Source/Overprint/OPBench.cpp` | Bench presets change the live settings, which other code saves. | A bench run may overwrite your saved graphics preset (dev builds). | Restore settings and block saving during a bench. | Unsure |
| 17 | low | `Scripts/package.sh` (`CFG` default) | Releases are Development builds, so dev-only show and bench code ships. | Friends can use developer launch flags. | Package as Shipping. | Confirmed |
| 18 | low | `Source/Overprint/OPDressNature.cpp` (`GCls`) | Holds raw component pointers across world changes. | A possible crash if settings are applied before the new world is dressed. I found no path that does it. | Use `TWeakObjectPtr`. | Unsure |

**Maintenance problems (all low):**
- **Duplicated code:** `WallTopAt`, the face helpers and `H01` each exist three times. Opening-to-wall assignment is duplicated. There are about seven near-identical contact-sheet scripts, two mesh libraries, and copied plaster and brick shader code.
- **Dead code and files:** `patch1-5.py`, `gplm_test.py`, the `inspect*` scripts, unused functions and `if False` branches in `make_kit.py`, `if (!bLow || true)` and the disabled frieze in `OPDress`, and the unused `MF_OPAmbient`.
- **Size:** `DressUnit` is about 266 lines.
- **Swapped headers:** `perfview.sh` and `perfmarks.sh` have each other's header comments.

**Outdated docs:**

| Doc | Problem |
|---|---|
| `ustawienia.md` | Says Standalone is not built, cites an untracked script, and gives a 120 s loading limit (now 300 s). |
| `swiatlo.md` | Light shaft is 0.07, code has 0.035. Cloud amount says 38%, the script gives 16%. AO is described as both removed and present. |
| `zielen.md` | Says 28 m chunks, code uses 50 m. |
| `ubranie.md`, `efekty.md`, `postacie.md`, `siec.md` | Old branch, status or script information. |
| `modele.md` | Second half has broken encoding. |
| `PLAN.md` | Does not list several of the status docs. |

## 2. Per-file verdicts

**Source**

| File | Verdict | Reason |
|---|---|---|
| `OPDress` | fix | Arch bug; long functions and dead branches. |
| `OPDressMarks` | keep | No gameplay bug found; size parsing is fragile and logging is noisy. |
| `OPDressNature` | fix | Foliage fairness and raw pointers. |
| `OPKit` | keep | Sound; only the Low-material gap. |
| `OPKitNature` and pieces `.inc` | keep | Fine; documented sizes do not match mesh bounds. |
| `OPKitShow` | keep | Dev tool. |
| `OPBench` | keep | Minor leftovers; check the settings save. |

**Scripts**

| Files | Verdict | Reason |
|---|---|---|
| `publish.sh`, `package.sh` | fix | Findings 4–6. |
| `build.sh`, `buildwk.sh` | fix | Duplicated, and piping to `grep` loses the exit code. |
| `make_materials_nature.py`, `make_materials.py` | fix | Findings 1 and 7. |
| `make_kit_materials.py` | fix | Order dependency. |
| `make_kit.py` | fix | Much dead code; deletes each asset before recreating it. |
| `make_kit_more.py`, `make_kit_nature.py`, `kit_pieces_*`, `nature_geo.py`, `kit_lib.py`, `mat_light.py`, `map_layout.py`, `map_design.py` | keep | No significant problem found. |
| `make_fx_materials.py`, `make_char_materials.py`, `gen_noise_bank.py`, `reimport_noise.py` | keep | Usable. |
| `kit_registry.py` | fix | Stale rows. |
| `nettest*.sh`, `nettest_an.py`, `watch.sh`, `kit.sh`, `materials.sh` | keep | Work, with hard-coded paths. |
| `swrun.sh` and its perf wrappers, `perfwall.sh` | fix | Findings 10 and 12. |
| `patch*.py`, `prune*.py`, `inspect*`, `gplm_test.py`, `mat_stats.py`, worktree scripts, extra sheet scripts | delete or merge | One-off, stale or duplicated. |

**Docs**

| Files | Verdict | Reason |
|---|---|---|
| `README.md`, `LICENCJA.txt` | keep | Fine. |
| `Docs/stan/*.md` | fix | See the outdated-docs table. |

## 3. Five changes with the biggest benefit for the player
1. Fix the missing material parent (finding 1). It restores the intended colours on a lot of the town.
2. Clear the arch list on each build (finding 2).
3. Keep foliage from hiding players, the same on every graphics setting (findings 3 and 8).
4. Make packaging fail loudly on errors and missing assets (findings 5 and 6), so broken versions do not reach your friends.
5. Make the Low preset really cheaper and apply it immediately (finding 9).

## 4. Not read or not checked
- `OPKitTable_arch.inc` and `OPKitTable_props.inc`: searched only (generated).
- `map_layout.json` and `map_slots.json`: too large to read.
- `patch1-5.py`: first 25 lines only. `modele_tabela.md`: first 30 lines only.
- Draw-call, memory and frame-time figures come from the docs and comments. I measured none of them.
- I did not check git history for Epic files already pushed, or the GitHub repository itself.