I read every file in my part. I changed, built and ran nothing, so all findings come from reading code, and any cost or timing is an estimate.

## 1. Findings, most severe first

| ID | Severity | File:line | What is wrong | Scenario in the game | Suggested fix | Status |
|---|---|---|---|---|---|---|
| F1 | high | `OPLight.cpp:568-601` | All changed walls are merged into one bounding box, then expanded by 12 probes. | Walls break near A and near B. At the next round start both are restored, and the box covers most of the map. That means a near-full light re-bake on all workers, plus up to three large texture uploads with a render-thread flush. This lands in every such buy phase, on host and clients. | Queue one box per wall or cluster. Better for reset: copy back the probe data from the intact bake. | Box merging confirmed. Size of the frame drop UNSURE (not measured). |
| F2 | medium | `OPHUD.cpp:329` vs `OPGameMode.cpp:390` | The HUD offers defusing within 250 cm in 3D. The server requires 150 cm in 2D. | A defender stands about 2 m from the bomb, sees "Przytrzymaj, aby rozbroić", holds E and nothing happens. The round can be lost this way. | Use one shared check with the same 150 cm 2D distance. | Confirmed |
| F3 | medium | `OPPlayerController.cpp:579-581, 605` | `bBuyMenu` is only toggled by the Buy key. Nothing closes it on round start or death, and while it is open it swallows digit keys. | A player leaves the shop open. In the live round they press 1, 2 or 3 to switch weapons and nothing switches. The shop panel also stays on screen. | Close it when buying stops being allowed and on death, and pass digits through then. | Confirmed |
| F4 | medium | `OPPlayerController.cpp:49, 51` | `r.BloomQuality=0` disables bloom. `r.Tonemapper.Quality=0` makes the engine zero the vignette (`SceneView.cpp:2256-2261`). Both override what `OPVisuals.cpp:68-81` sets. | The player picks "Efekty obrazu: Średnie/Wysokie". The menu (`OPMenu.cpp:603`) promises bloom, but neither bloom nor vignette ever appears. | Drive the two cvars from the PostFx level, or remove the settings and the promise. | Confirmed |
| F5 | medium | whole project (no handler) | There are no `OnNetworkFailure` or `OnTravelFailure` handlers, and no `PreLogin` or player limit. | A join by IP fails or the host quits, and the player gets no message. They probably land in a fresh local bot match. An 11th human is also not refused. | Handle both failures with a menu message, and reject in `PreLogin` when 10 humans are in. | Missing handlers confirmed. Engine fallback behaviour and the 11th-player outcome UNSURE. |
| F6 | medium | `OPBreakable.cpp:214-217, 231-233` | `RemovedBits` is modified before `FlushNetDormancy()`. The actor is dormant for almost all of its life, and Unreal expects the flush before the change. | A client could miss the first change to a sleeping wall. It would see an intact wall where the server has a hole. | Call `FlushNetDormancy()` before modifying the bits in both functions. | **UNSURE** that anything is actually lost. The fix is trivial. Late join to an already damaged wall is also untested according to the docs. |
| F7 | low | `OPBreakable.cpp:364`, `OPWeaponComponent.cpp:552, 694` | The client draws and traces walls with their current state. The server checks them at the shooter's render time, which is older. | A player shoots a hole and keeps firing through it. For a short moment the client shows tracers passing while the server still stops them at the removed block. | Ignore blocks removed by this shooter's own shots, or use the time at which the shooter's client could have seen the removal. | Code path confirmed. Practical impact UNSURE (`InterpDelay` is only 30 ms, plus latency). |
| F8 | low | `OPLight.cpp:535-601` | If an upload is postponed by the 100 ms limit, the code still starts the next job and overwrites `UpMin`/`UpMax`. | Walls break in quick succession, and the first region is never uploaded. Lighting there stays stale. | Return while `bUploadDue` is set, or merge the boxes. | Confirmed (logic) |
| F9 | low | `OPSettings.cpp:30, 312` | The static `GMenuOpen` survives a world change. | The Esc menu is open when the connection drops. The next world has the menu closed, but FPS stays capped at the menu limit until it is opened and closed again. | Reset it when the player controller starts. | Confirmed by code, not reproduced |
| F10 | low | `OPVisuals.cpp:49` | `Detail` is set only when a material instance is created. | Changing "Efekty obrazu" does not change wall and floor detail until the map reloads. | Update the existing instances in `RefreshLook`, or use a material parameter collection. | Confirmed |
| F11 | low | `OPSettings.cpp:73-74` | Neither reset function restores `bCamShake`. | A player turns camera shake off, clicks "Przywróć domyślne" and it stays off. | Add it to the matching reset. | Confirmed |
| F12 | low | `OPMap.cpp:79-86`, `Scripts/package.sh:8` | `RunMapCheck` runs in every non-Shipping build, and the package is built as Development by default. | Friends' copies run thousands of sweeps and traces 1.5 s after a solo or host match starts. The loading screen probably hides the stall. | Run it only with `-OPMapCheck`. | Path confirmed. Hitch length UNSURE. |
| F13 | low | `OPMap.cpp:536-548`, `OPPath.cpp:55-67` | Any cell change bumps the grid version, and bots rebuild the whole navigation grid. CLAUDE.md asks for changed cells only. | A wall opens in a fight, the bots rebuild all cells and restart their path search. | Update only the edges around the changed cells. | Deviation confirmed. Cost not measured. |
| F14 | low | `OPGameMode.cpp` (explosion), `OPBreakable.cpp` | Explosions have no per-frame time budget for rebuilding walls, although CLAUDE.md asks for one. | A charge hits several walls and all of them rebuild on the next frame. The walls are small, so this is probably cheap. | Leave it unless a measurement shows a spike. | Confirmed, impact UNSURE |
| F15 | low | `OPHUD.cpp:263` | The match-end banner uses the round result wording. | The final screen reads "KONIEC MECZU – WYGRANA RUNDA" and does not say "you won the match". | Add match result wording. | Confirmed |
| F16 | low | various | Stale comments and dead code, listed below the table. | No effect in game. | Clean up. | Confirmed |

F16 covers:
- **Loading limit:** `OPLoading.h:19` and `ustawienia.md` say 120 s, but the code uses 300 s.
- **Look levels:** `OPVisuals.h:34` and `OPVisuals.cpp:64` mention contact AO that is off, and the header says the menu hookup is still to be done.
- **Wall tops:** the "+4 m" comment at `OPMap.cpp:270` no longer matches the code.
- **Dead code:** the unused `AOPMap::Sun` member, a duplicate declaration at `OPFx.h:50-51`, and unused `FTimeRow`/`Q0` in `OPMapCheck.cpp`.
- **Config:** `/Game/Kit` is listed twice in `DefaultGame.ini:19, 23`.
- **Duplicated logic:** `OPLight` repeats the breakable-run logic of `AOPMap::SpawnBreakables`.

## 2. Per file

| File | Verdict | Reason |
|---|---|---|
| `OPBreakable` | fix | Sound design; reorder the dormancy flush (F6) and consider F7. |
| `OPMap` | keep | Minor: full navigation rebuild, dead member, stale comment. |
| `OPMapCheck` | keep | Useful dev tool; it should only run when asked for. |
| `OPMapSlots.cpp` | keep | No problems found. |
| `OPLight` | fix | Dirty-region handling (F1, F8); `Build` and `Tick` are large. |
| `OPEnv` | keep | Works; has fallback paths that look unused (UNSURE) and is worth trimming. |
| `OPLoading` | keep | Only the stale 120 s comment. |
| `OPSettings` | fix | F9 and F11. |
| `OPMenu` | keep | Behaves correctly; about 260 lines of test code should move to their own file. |
| `OPHUD` | fix | Defuse hint (F2) and match-end text. |
| `OPSound` | keep | No significant problems. |
| `OPFx` | keep | Good pooling; only a duplicate declaration. |
| `OPVisuals` | fix | Detail level does not apply live; stale comments. |
| `Config/*.ini` | keep | Matches the input and network targets; one duplicate line. |

## 3. Five changes with the most benefit for the player

1. Restore the intact light data on round reset and update per wall, which removes the likely buy-phase frame drop (F1, F8).
2. Make the defuse hint use the server's distance (F2).
3. Close the shop automatically and stop it swallowing weapon keys (F3).
4. Show a clear message on a failed join or a lost host, and limit the player count (F5).
5. Make "Efekty obrazu" do what it says: bloom, vignette and live detail changes (F4, F10).

The dormancy reorder (F6) is a two-line change and worth doing alongside these.

## 4. Not read or not checked

- **No runtime checks:** I did not build or run the game, or measure any timings. Replication, late join, F9 and the F1 frame cost need a test.
- **Outside my part:** `OPGameMode`, `OPPlayerController`, `Overprint.cpp` and `OPUi.h` I read in full. Weapon, grenade, pathfinding, lag compensation, character, state, bomb and dressing code I only sampled or did not open.
- **Not opened:** the generated `.inc` files, `OPMapConst.h`, the Python scripts (`map_layout.py`, `mat_light.py`), content assets and materials.
- **Cooking:** `/Game/Light` is not in the always-cook list. It is probably pulled in by material references, but I did not verify that.