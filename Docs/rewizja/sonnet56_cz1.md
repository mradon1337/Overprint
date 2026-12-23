# Review: movement, shot validation, weapons, character, controller, animation, view

I found all of this by reading code and engine source. I ran nothing and changed nothing. "Confirmed" means the code path is confirmed, not that I reproduced it in game.

## 1. Findings

| ID | Severity | File:line | What is wrong | Scenario in the game | Suggested fix | Status |
|---|---|---|---|---|---|---|
| F1 | **critical** | `OPLagCompComponent.cpp:157-162` | The position history stops growing when the host's frames are shorter than 4 ms. `Ring[Head]` is overwritten every tick, including its `Time`, so `Now - Ring[Head].Time` is only ever one frame. A new entry appears only after a frame of 4 ms or more. A listen server is not tick-capped (`bClampListenServerTickRate` is off by default, `GameEngine.cpp:1746`). | The host runs at 300+ fps and a friend shoots a running bot with 80 ms ping. `GetPoseAt` interpolates between now and the last slow frame, possibly seconds old, or returns the current pose if there was none. The hitbox is wrong, often by tens of cm. Affects every remote client. `siec.md` item 3 introduced this; its results probably came from a host below 250 fps. | Compare the newest entry with the one before it: advance if `Count < 2 \|\| Ring[Head].Time - Ring[Head-1].Time >= RingMinStep` (wrap the index), then write `Ring[Head] = P`. | confirmed |
| F2 | **high** | `OPWeaponComponent.cpp:540-562`, `441-446`, `672-673` | The shooter's predicted tracer, impact and wall hit use no spread. The server adds spread from its own random seed, and the shooter ignores the multicast apart from body hits. | Run and fire an SMG or rifle (3.5-7°, about 1.2-2.5 m at 20 m). Decals appear at the crosshair, but the real bullets go elsewhere and nobody takes damage. A breakable wall loses blocks somewhere other than the decal. The listen host sees the same, including for bots' shots. It reads as broken hit registration. | Use a seed both sides know (`Counter` plus a replicated player id), and apply `GetSpread()` to the predicted ray. Small server/client spread differences will remain. Or draw the shooter's impacts from the server's result. | confirmed |
| F3 | **high** | `OPWeaponComponent.cpp:633` (also `475`, `517`) | The server rejects any shot while `bReloading`, with no tolerance (draw time has 0.1 s). Incoming RPCs run before component ticks, and the client fires in the same tick its reload ends. | A remote client holds fire through an empty magazine. The first shot after the auto-reload often reaches the server just before its own `FinishReload`. The player sees tracer and impact, but there is no damage. How often depends on frame timing and jitter. | In `ServerFire`, if `bReloading && ReloadEnd - Now < 0.1`, call `FinishReload()` and accept. | confirmed (frequency not measured) |
| F4 | medium | `OPPlayerController.cpp:579-581` | `bBuyMenu` is never closed when the phase ends, on death or on a new round. While it is open, digits buy instead of switching weapons. | Open the shop with B and leave it. In the first 15 s of Live, pressing 2 to draw the pistol buys an SMG (-1400) if you are still in the buy zone. Later, keys 1-5 do nothing for weapon switching until B is pressed again. | Close the menu when buying is no longer allowed (phase, time, zone) and on death. | confirmed |
| F5 | medium | `OPWeaponComponent.cpp:483-484` | Recoil recovery waits `Interval*1.3+0.05`, then falls linearly by index over a table that is nearly flat above index 9. | **Sniper:** every shot leaves the view 3° high for 2 s (longer than the 1.5 s bolt), then it snaps down in 0.1 s. **HeavyRifle full spray:** the view stays 7.7-8.2° up for about 2 s after release, then drops. | Cap the grace at about 0.2-0.4 s, and recover the angle (or clamp the index to 9 on release) with a proportional decay. | confirmed |
| F6 | medium | `OPWeaponComponent.cpp:239-245` | A weapon switch replaces the fire cooldown with the draw time. | Fire the sniper, press 2, then 1: you can fire again after about 0.4 s plus key time instead of 1.5 s. The server allows it too (`SvTokens = 1`). This breaks the 40 RPM in the table. | Keep the next-fire time per weapon slot on client and server, and take `max(cooldown, draw)`. | confirmed |
| F7 | medium | `OPWeaponComponent.cpp:134`, `232-247`, `363` | `Slot` is replicated to the owner with no `OnRep`. `ApplySlot` called by the server (buy, grenade throw, charge) does not reset the client's `NextFireTime`, `bScoped`, `bReloading` or recoil. | (a) Fast switching at high ping snaps back to the older weapon for one round trip. (b) Buy a rifle while scoped with the sniper: the client stays zoomed and right click does nothing until you switch or reload. (c) Fire right after a mid-round buy and the server silently drops shots for about 0.3 s. (d) After a throw, the client moves at the old `RunSpeed` for one round trip, causing small corrections (up to 100 cm/s with the sniper). | `COND_SkipOwner` for `Slot`, plus a reliable `ClientForceSlot` that runs `ApplySlot` on the owner. | confirmed |
| F8 | medium | `OPCharacter.cpp:651` | Crouch camera compensation assumes the capsule centre moved. In the air it does not (`bCrouchMaintainsBaseLocation` is false when falling). | Crouch mid-jump: the eye should drop 25 cm, but the camera first jumps **up** 25 cm, then eases down 50. Uncrouch in the air dips the same way. | Compute `CamSmooth` from the change in world eye height (old camera Z minus new eye Z) rather than `2*ΔHH`. | confirmed |
| F9 | medium | `OPWeaponComponent.cpp:536`; `OPCharacter.cpp:676-677` | Shots start at the instantly crouched eye while the camera is still easing (rate 14, about 25 cm off after 50 ms). | Press crouch and fire at once over cover: the screen shows a clear line, but the bullet starts lower and hits the cover. CLAUDE.md also forbids camera smoothing. | Fire from the camera's current base position (with a matching server tolerance), or shorten or remove the easing. | confirmed |
| F10 | medium | `OPCharacter.cpp:675-677` | Spectating is not really implemented. Only locally controlled pawns update their camera, and engine `GetCameraView` applies view pitch only for a local player. The camera sits on the raw capsule, not `VisualRoot`. | A dead player watches a teammate: pitch is always 0, standing or crouched height is not followed on clients, and movement stutters relative to the interpolated bodies. Clicking also cycles to enemies (`OPPlayerController.cpp:232-245`). | For the view target: attach to `VisualRoot`, set pitch from `GetBaseAimRotation()`, update height. Cycle teammates only. | confirmed |
| F11 | medium (test tool) | `OPPlayerController.cpp:346` | `{ J.bHaveDisp = false; continue; }` sits inside the `//` comment, so the `if` now guards line 347. | `jitJump` is recorded **only** on teleports and hitches, while `jitDev` and `stalls` include them. The unexplained jitter in `siec.md` may be partly this artifact, so re-measure. | Move the braces to their own line. | confirmed |
| F12 | medium | `OPWeaponComponent.cpp:611` with `CharacterMovementComponent` move batching | The fire RPC can overtake the pending movement move (moves are held up to 7.8 ms). The server computes spread from older velocity. | Counter-strafe and click on the stop: the client crosshair is tight, but the server may still see about 70 cm/s, giving about 1° on HeavyRifle instead of 0.1°. | Call `GetCharacterMovement()->FlushServerMoves()` before `ServerFire`, then measure. | **UNSURE** (mechanism read, size not measured) |
| F13 | low | `OPWeaponComponent.cpp:578` | The shot sends a render time computed now, but the bodies on screen were placed with last frame's time (`LagComp` ticks post-physics). | At 60 fps the server rewinds one frame less than what you saw, about 10 cm on a runner. Little effect at high fps. | Store the time used in `UpdateVisual` and send that. | confirmed |
| F14 | low | `OPWeaponComponent.cpp:488` | A press and release inside one frame leaves `bTrigger` false at tick time. | A click during a 100 ms hitch or at low fps fires nothing. Movement keys already handle this case; fire does not. | Treat a pending `bSemiReady` as one shot (or call the fire loop from `SetTrigger`). | confirmed |
| F15 | low | `OPCharacter.cpp:352-363` | The corpse keeps `bUseControllerRotationYaw`. | The listen host dies and moves the mouse (death camera or spectating): their own body spins on the floor, and others can see it. | Set it to false in `StartDeath`. | confirmed by code, not seen |
| F16 | low | `OPCharacter.cpp:678`; `OPPlayerController.cpp:116` | Scope is not cleared on death. | Die while scoped: the death camera stays at FOV 40, and mouse sensitivity stays scoped while dead. | `bScoped = false` on death. | confirmed |
| F17 | low | `OPWeaponComponent.cpp:365-369` | Buying the primary you already hold is allowed and charged. | Pressing 4 twice costs 5400 instead of 2700. | Return false if it is the same weapon. | confirmed |
| F18 | low | `OPLagCompComponent.cpp:176` | Only simulated proxies are interpolated, and CMC smoothing is disabled. | On the host's screen, human clients move in 128 Hz steps (about 4.7 cm when running), while bots move smoothly. | Interpolate remote-controlled pawns' `VisualRoot` on the listen host too. | confirmed by code, not seen |
| F19 | low | `OPTypes.h:56-58` | The torso box runs from floor to shoulders, 42×54 cm. | Shots beside or between the legs deal full torso damage, although CLAUDE.md wants the hitbox to match the model. | Add a narrower leg box. | **UNSURE** (not compared visually) |
| F20 | low | `OPWeaponComponent.cpp:26-28`; `Scripts/package.sh:8` | The released ZIP is a Development build, so `-OPAuto` and `-OPNoSpread` work. `-OPNoSpread` on a client removes its own recoil. | A friend can start the game with an autoplay aimbot. You chose to skip anti-cheat, so this is only for information. | Package Shipping, or compile these flags out of releases. | confirmed |
| F21 | low | `OPWeaponComponent.cpp:465` | The weapon tick has no prerequisite relative to the controller or movement tick. | A shot may use the previous frame's mouse or position, and the recoil kick may show a frame late (despite the comment at line 572). | `AddTickPrerequisite` on the controller, and make the character tick after the weapon. | **UNSURE** |

**Dead code and stale text**
- `AOPPlayerController::Sensitivity` and `AddSensitivity` are unused.
- `SetScope(false)` in `SetMenuOpen` (`OPPlayerController.cpp:140`) does nothing.
- `FOPAnimInput::PoseTimeScale`, `DeathTipSign`, and `Cyl` in `BuildGear` are unused.
- `bFP ? 1.f : 0.8f` inside `!bFP` (`OPAnim.cpp:322`) can only give 0.8.
- Flash parts are given `M_Flash` and then immediately overridden with the FX muzzle material.
- `OPLightBind` is an empty function that is still called.
- `OPView.h:51` describes `-OPTestLight`, which no longer exists.
- `OPTypes.h` still says "visible blocks".
- `postacie.md` disagrees with the code on crouch drop, pitch split, FP scale and flash material.

**Checked and fine:** the weapon table and grenade and charge prices match CLAUDE.md. Saved moves carry the walk and hold flags correctly through replay. The ray test against the boxes is sound.

## 2. Per file

| File | Verdict | Reason |
|---|---|---|
| `OPTypes.h` | keep | Small and clear; only the leg box (F19) and a comment. |
| `OPMovementComponent.h/.cpp` | keep | Good prediction code with frame-rate-independent substeps. I found no bug of its own. |
| `OPLagCompComponent.h/.cpp` | **fix now** | F1 is a few lines and the most important item here; also F13 and F18. |
| `OPWeaponComponent.h/.cpp` | fix | F2, F3, F5-F7. `ServerFire` and `FireOne` are too long; share the trace between them and move the test logging out. |
| `OPCharacter.h/.cpp` | fix | F8-F10, F15, F16. Gear building and measuring tools belong in separate files. |
| `OPPlayerController.h/.cpp` | fix | F4, F11. About 170 lines of test drivers should move to their own file. |
| `OPAnim.h/.cpp` | keep | Reasonable; only unused fields. |
| `OPView.h/.cpp` | keep, split | The weapon model is fine. The photo studio, about half the file, should be separate. |

## 3. Five changes with the biggest benefit

1. **F1:** repair the position history. Without it, hit registration for friends depends on the host's frame rate.
2. **F2:** make the shooter's tracers and impacts match where the bullets really go.
3. **F3 + F6 + F7:** one pass on keeping weapon state the same on client and server (reload tolerance, cooldown per slot, forced switches).
4. **F5:** fix recoil recovery, especially the sniper.
5. **F8 + F9:** fix the crouch camera so the view and the shot origin agree.

After F1, repeat the 100 ms network test with the host above 300 fps, with F11 fixed first.

## 4. Not read or not checked

- I did not run the game, a build or a network test, and saw no screenshots.
- Read fully: all files in my part, plus `OPGameMode.cpp`, `OPGameState.h/.cpp`, `OPBreakable.h` and `OPSettings.cpp` as context.
- Read only in excerpts: `OPBreakable.cpp`, the bot files, `OPHUD.cpp`, `OPFx.cpp`, `OPGrenade.cpp`, `OPSound.cpp`, `OPLight.cpp`, the config files and `package.sh`.
- `Docs/stan/PLAN.md` I only searched; of the status docs I read `siec.md` and `postacie.md`.
- Not checked: whether `M_Suit`, `M_Prop` and the animation assets match what the code expects, and performance numbers.