# Compatibility

Source review of the two mods that overlap this one. Nothing here was tested in game.

## Overlap with Twilit Essentials: Rewired

`guthib-user/twilit-essentials-rewired` (current source) has `rewired-core/src/aim_movement.cpp`. It hooks the same
function, `daAlink_c::setBodyAngleToCamera`, to do the same stick swap as Aim Movement here.

| Area | Twilit Essentials | Aim Control |
| --- | --- | --- |
| Hook | `setBodyAngleToCamera` pre/post, priority `-1200` | `setBodyAngleToCamera` pre `-2000`, post `+2000` |
| Gate | Its own Rewired controls mode (`kcrux_controls_enabled`) **and** its `aim-movement` setting | `aim_movement` setting |
| Effect | Swaps in the right stick and calls `setSpeedAndAngleAtn()` before the original | Swaps in the right stick, or zeroes it and eases yaw toward the camera. Does not call `setSpeedAndAngleAtn()` |

**Result when both are on.** Aim Control's right-stick swap writes the same values Twilit Essentials writes, so the
body angle is unchanged. The stacking to watch for is:

- Twilit Essentials' `setSpeedAndAngleAtn()` call happens in its own pre-hook. It runs once from that hook, and Aim
  Control does not add a second one. This is the same movement call Dawnlight's Aim Movement makes.
- **Camera-Relative Aim** zeroes the stick. Twilit Essentials' hook, if it runs after Aim Control's, would put the
  right stick back. The priorities in `aim_control.cpp` put Aim Control inside Twilit Essentials' hook, so its
  zeroing wins. Confirm that in game; the priority behavior is from `sdk/include/mods/svc/hook.h`, not a test run.

**Recommendation.** Use one Aim Movement implementation at a time. Turn off Twilit Essentials' Aim Movement, or turn
off this mod's Aim Movement, when you rely on the other. Camera-Relative Aim requires Twilit Essentials' Aim
Movement to be off.

## Other Twilit Essentials hooks

Checked for input or camera conflicts:

- `mDoCPd_c::read` (post), `daAlink_c::setStickData` (post), `daAlink_c::execute` (pre/post): they manage item
  buttons, the fire state and Rewired pad output. They do not read or write the sub-stick, so they do not touch the
  right-stick aiming path.
- No hook on `dCamera_c`, `freeCamera`, `chaseCamera` or `subjectCamera`. Free Camera is not affected by Twilit
  Essentials source.
- Config names: Twilit Essentials uses `aim-movement`, this mod uses `aim_movement`. Config is mod-scoped, so they
  do not collide. The names differ only to avoid confusion.
- Twilit Essentials targets Dusklight `2.0.3`. This mod builds against both `v2.0.2` (template default) and
  `v2.0.3`.

## Overlap with Dawnlight

Dawnlight (`BeZide93/dawnlight`) has an Aim Movement option (`aim-movement` config). It does not hook
`setBodyAngleToCamera` directly. It replaces `daAlink_c::procBowSubject` and the other subject procs, calls
`aim_with_c_stick`, and then calls `setBodyAngleToCamera`. Aim Control's hook runs inside that call, so:

- With Aim Movement on in both, the swap values match, so the effect is the same.
- With **Camera-Relative Aim** on, Aim Control zeroes the sticks inside Dawnlight's call. Dawnlight's right-stick
  aim is then suppressed for that frame. This is the intended result, but it has not been run in game.

Dawnlight's other aim-camera code was not traced for interactions with this hook.

## Free Camera

Base Dusklight's `dCamera_c::freeCamera()` is called only from `chaseCamera` and `rideCamera`. The aim camera,
`dCamera_c::subjectCamera`, does not call it. So Free Camera does not steer the camera while aiming. Camera-Relative
Aim turns Link toward whatever direction the aim camera is pointing. `subjectCamera` reads the C-stick for some inputs,
but I did not trace how much it rotates the aim camera. Whether the camera still responds to the right stick while
Camera-Relative Aim is on needs an in-game check.

## Build compatibility

`v2.0.2` and `v2.0.3` both build. The public mod ABI does not include the game's actor headers, so the mod adds the
host `src/` and `extern/` include directories. That is the same approach Dawnlight uses. Fetch the Dusklight
submodules (`extern/aurora`) before building.
