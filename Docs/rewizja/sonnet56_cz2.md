# Review: round flow, economy, bomb, grenades, bots, pathfinding

I found all of this by reading the code and ran nothing, so "confirmed" means confirmed from the code path and its callers. I found no crash. The weapon table, prices, money values, round timings, side switch and first-to-13 all match `CLAUDE.md`.

## 1. Findings

Paths are in `Source/Overprint/`.

| ID | Severity | File:line | What is wrong | Scenario in the game | Suggested fix | Status |
|---|---|---|---|---|---|---|
| F1 | high | `OPGameMode.cpp:259-270` | On disconnect the engine destroys the pawn before `Logout` runs (`PlayerController.cpp:1494-1496`, then `1647-1649`). `GetPawn()` is null, so `DropBomb` never runs. | A human carrying the bomb quits or times out. The bomb vanishes and attackers cannot plant for the rest of the round. | Drop the bomb in an `AOPPlayerController::PawnLeavingGame` override, before `Super`. | confirmed (engine source) |
| F2 | high | `OPBotController.cpp:505`, `682-685`, `691` | `Follow` sets run, then `Tick` calls `SetWalk(true)` for every `Hold` order, including while still travelling. `Hold` orders also make the bot face `Order.Look` for the whole trip, not the path. | Attackers walk at 52% speed from spawn to staging. Defenders walk to their angles. Retaking bots walk to the stage point while the 35 s timer runs. They look toward the choke, not where they are going. | Force walk only when `bArr`. Apply `Order.Look` only near the destination. | confirmed (whether walking to a hold spot was intended: unsure) |
| F3 | high | `OPGameMode.cpp:284-293`, `OPWeaponComponent.cpp:365-369` | No "already owned" check for primaries. Heavy pistol and utility have one. | You press the rifle key twice in the buy menu and pay 5400 for one rifle. | In `ServerGive`, return false if `Primary == Item`. | confirmed |
| F4 | high | `OPBotBrain.cpp:249-257`, `455-465` | The defuser is re-picked every frame (`\|\| true`), by distance to the **site centre**, not the bomb, with no stickiness. | Bot A is defusing. Bot B, moving to its post spot, passes closer to the site centre. A gets a `Move` order, lets go, and the defuse resets. | Keep the defuser while alive. Choose by path distance to the bomb. | confirmed |
| F5 | medium | `OPBotController.cpp:657-663` | Any visible enemy cancels a defuse, even when there is no time to restart it (`bKeep` is hard-coded false). | 3 s into a defuse with 5 s left, a distant enemy appears. The bot lets go and the round is lost. | If time left is below a fresh 6 s defuse, keep holding. | confirmed |
| F6 | medium | `OPGameMode.cpp:439-443`, `OPBomb.cpp:75-89` | After a defuse, or a win by killing all defenders, the bomb keeps `bPlanted=true`. | You defuse, and the bomb keeps beeping and flashing for the 5 s of round end. | Set `bPlanted=false` in `EndRound`, or add a replicated defused state. | confirmed |
| F7 | medium | `OPHUD.cpp:329`, `OPGameMode.cpp:390` | The defuse hint appears within 250 cm (3D), but the server requires 150 cm (2D). The server check also ignores height and walls. | At 2 m you see "hold to defuse", hold the key, and nothing happens. Behind a thin wall within 150 cm the defuse works. | Use one shared range, plus a height and line-of-sight check. | confirmed |
| F8 | medium | `OPWeaponComponent.cpp:633`, `OPGameMode.cpp:373-393` | Nothing blocks shooting or throwing while planting or defusing, and a defuser can move within the radius. | A defender strafes and shoots while the defuse bar fills. | Block fire and movement while `UseMode` is active. | confirmed (a design choice to make) |
| F9 | medium | `OPBotBrain.cpp:48-53` | A merged sighting updates `Pos` and `Seen` but not `Site`. A continuously watched enemy keeps the site it had when first seen. | An enemy is first seen at mid (`Site=-1`) and walks into B in view. Defenders never rotate on it. | Recompute `I.Site` on merge. | confirmed |
| F10 | medium | `OPBotBrain.cpp:262-263` | `static double LastRot` survives a level reload, but world time restarts at 0. | After a long match you pick "play with bots" again. Defenders do not rotate until the new time passes the old value plus 8 s. | Make it a brain member, reset in `PlanRound`. | confirmed |
| F11 | medium | `OPPath.cpp:333-340`, `OPBotController.cpp:522-527` | Stuck stage 2 raises a cell cost and re-asks, but the 4 s cache ignores cost maps and returns the same path for the same start and goal. | A stuck bot gets its old path back and keeps pushing into the same spot. | Skip or clear the cache on a recovery request. | confirmed |
| F12 | medium | `OPBotController.cpp:529-546` | There is no recovery after stage 3. The stage resets only if the bot moves 30 cm or stops wanting to move for 0.5 s. | If the third measure fails, the bot pushes into the obstacle until the round ends. A bomb carrier never plants. | Loop back to stage 0, or abandon the goal, after a few seconds. | confirmed |
| F13 | medium | `OPPath.cpp:66`, `425-439`, `OPBotController.cpp:534-540` | Learned blocked cells are never cleared, across rounds or matches. One bad horizontal sweep (a step or ramp) is enough to add one. | Over a long hosting session walkable cells disappear. Bots avoid doorways or report "unreachable". | Clear `Learned` at match start and block only on a confirmed wall hit. | confirmed mechanism; frequency unsure |
| F14 | medium | `OPBotController.cpp:713-729`, `OPGrenade.cpp:522-532` | The breaching bot stands in the cell next to the wall while its own charge explodes. Self-damage is allowed. | The breacher places the charge and stays put. It loses roughly 60-90 HP or dies. | Back off about 3 m after placing. | confirmed code path; damage estimated |
| F15 | medium | `OPPath.cpp:52-74` | Every `GridVersion` change rebuilds the whole 112x100 grid and drops the cache. `CLAUDE.md` asks for changed cells only and ≤0.5 ms. `boty.md` puts it at "a few ms". | A wall column opens during a firefight and the listen host gets a spike. | Update only the breakable's cells and their neighbours. | confirmed design; cost not measured |
| F16 | low | `OPGameMode.cpp:669-678` | With `Bots=0`, a mid-round joiner on an empty team counts as a dead team. | You host alone and a friend joins during the round. The round ends at once and you get the point and money. | Count only members who spawned this round. | confirmed |
| F17 | low | `OPGrenade.cpp:537-544`, `489-502` | The charge keeps ticking after exploding, so the beep code runs again. | Beeps are heard for 0.6 s after the blast. | Disable tick in `MulticastExplode`. | confirmed |
| F18 | low | `OPBotController.cpp:649`, `OPBotBrain.cpp:411-414` | The lane is marked as smoked or flashed only after release. | Two bots on one lane throw the same smoke at once. | Reserve the lane when the order is accepted. | confirmed |
| F19 | low | `OPBotBrain.cpp:366-369` | The lurker branch runs before carrier logic. | The lurker picks up a dropped bomb and waits on the other site with it until `GoAt+22` or time pressure. | Skip the lurker rule when carrying. | confirmed |
| F20 | low | `OPBotController.cpp:464`, `477-479`, `83-91` | `bPathFail` is not cleared on a new request or a new round. | After one failed path, the next order can count as "arrived" for a few frames while the answer is pending. | Clear it on `Submit` and in `ResetRound`. | confirmed |
| F21 | low | `OPWeaponComponent.cpp:204-206` | `SetScope(false)` does nothing, but the bots and the menu call it to unscope. | Bots stay scoped after losing the target, and opening the menu leaves you scoped. | Add an explicit unscope call. | confirmed |
| F22 | low | `OPBotController.cpp:98-101` | The smoothing formula always reduces to `min(Dist, Max)`. The comment about slowing near the target is false. | Bot aim turns at constant speed and stops dead on the target. | Fix the formula or delete it and the comment. | confirmed |

**Dead code and stale text:**
- **Bots:** `BestIntel`, the `PreAim` level value and `PreAimPoint`/`bHavePreAim` (so that difficulty setting does nothing), `bGate`/`GateCell`, `bGateWait`, and the no-op lines at `OPBotBrain.cpp:56`, `248`, `356`, `406` and `OPBotController.cpp:341`, `462`, `659`, `685`.
- **Grenades and bomb:** the flash `Pop`/`PopStart`/`Tick` path, the charge `Blast` sphere, and `AOPBomb::Blast`, which is never created.
- **Path:** the empty loop at `OPPath.cpp:552` and `bBreak && false` at line 249.
- **Docs:** `boty.md` says learned cells are lost between rounds, and the `OPPath.h` comment on `BlockCell` says they last until a map change. Both are wrong (F13).

**Oversized functions:** `AOPBotController::Tick`, `FOPTeamBrain::Update` and `FOPNav::Analyze`, each about 120-190 lines. Splitting `Tick` into throw, combat, move/look and use steps would have made F2 much easier to see.

## 2. Verdict per file

| File | Verdict | Reason |
|---|---|---|
| `OPGameMode.h/.cpp` | fix | Clear and correct on economy, timings and side switch; needs F1, F3, F6-F8, F16. |
| `OPGameState.h/.cpp` | keep | Small and correct. |
| `OPBomb.h/.cpp` | fix | F6 and one dead member. |
| `OPGrenade.h/.cpp` | keep, small fixes | Smoke and flash logic is sound; F17 and dead visuals. |
| `OPBotController.h/.cpp` | fix, then split | F2, F5, F12, F14, F20-F22. |
| `OPBotBrain.h/.cpp` | fix | F4, F9, F10, F18, F19 and leftover lines. |
| `OPPath.h/.cpp` | keep, targeted fixes | Good A* with time budget; F11, F13, F15. |
| `Docs/stan/boty.md` | fix | The learned-cell note is wrong. |

## 3. Five changes that help the player most

1. **Bots run to their positions (F2).** It changes the pace of every round, and it is a few lines.
2. **No double charge for a weapon you own (F3).** One line.
3. **The bomb survives a disconnect (F1).** It matters as soon as you host for friends.
4. **Reliable bot retakes (F4, F5).** Sticky defuser near the bomb, and no letting go when there is no time left.
5. **Bomb feedback (F6, F7).** Silence after a defuse, and a hint that matches the real range. After these, F11 and F12 for stuck bots.

## 4. Not read or not checked

- **Not run:** no build, match or network test, and no timings (including the F15 rebuild cost).
- **Only partly read, as callers:** `OPMap.cpp`, `OPPlayerController.cpp`, `OPHUD.cpp`.
- **Not read:** the lag compensation implementation beyond `GetRenderTime`, the map layout and breakable spawning, `OPLoading`, `OPFx`, `OPSound`.
- **Unsure:** `DistSite` is computed outward from the site centre over one-way drop edges, so it may differ from the real walking distance toward the site. I did not check whether this map has drops where it matters.
- **Unsure:** replication of grenade flight and late-join smoke position was not tested with a client.