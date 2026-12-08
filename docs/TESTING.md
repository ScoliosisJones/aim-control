# Testing Aim Control in game

Run through this before publishing a build. The mod has been compiled but not run in game, so every item in the
test matrix is still unverified.

## 1. What you need

- A legal Twilight Princess disc image, dumped by you. Dusklight does not include game data.
- Dusklight `v2.0.2` or `v2.0.3`, matching the `DUSKLIGHT_VERSION` you built against.
- A controller with two sticks. Keyboard or mouse aiming won't exercise the right-stick path.
- A save file where Link has the bow, boomerang, hookshot, Iron Boots (iron ball) and the copy rod.
- Test in a clean setup first: no other mods that touch aiming or the camera.

## 2. Build

```bash
cd dusklight-aim-control
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo -DDUSKLIGHT_DIR=/path/to/dusklight
cmake --build build
```

The output is `build/mods/aim_control.dusk`. Use the Dusklight checkout that matches your game version. Its
`extern/aurora` submodule must be present, or the build fails with missing `dolphin/` headers.

## 3. Install into Dusklight

Copy the `.dusk` into the mods folder for your OS:

| OS | Mods folder |
| --- | --- |
| Windows | `%APPDATA%\TwilitRealm\Dusklight\mods` |
| Linux | `~/.local/share/TwilitRealm/Dusklight/mods` |
| macOS | `~/Library/Application Support/TwilitRealm/Dusklight/mods` |

```bash
cp build/mods/aim_control.dusk ~/.local/share/TwilitRealm/Dusklight/mods/
```

Then:

1. Start Dusklight and open the **Mod Manager**.
2. Enable **Aim Control**. Open its panel and check that it shows **Aiming** with three controls: Aim Movement,
   Camera-Relative Aim and Camera Turn Speed.
3. Start a save and load the aiming test area (any open field is fine).
4. After every rebuild, copy the new `.dusk` over the old one and click **Reload** in the Mod Manager. Reload picks up
   the new library. A plain restart also works.

## 4. Confirm it loaded

Open the Dusklight log (it is written to the `logs` folder inside Dusklight's cache directory) and search for
`Aim Control`. You should see:

- `Aim Control initialized` once on load.
- `Aim Control mode: right-stick aim` the first time you aim a subject item with Aim Movement on.

If neither appears, go to the checklist below.

## 5. Test matrix

Set the three settings, then aim each item. Mark each row pass or fail with what you saw.

| # | Settings | Action | Expected |
| --- | --- | --- | --- |
| 1 | Aim Movement on, others default | Aim bow, hold left stick | Link walks in the left-stick direction while the bow stays up |
| 2 | Same | Move the right stick while aiming | Link turns with the right stick, and the bow aim follows |
| 3 | Same | Aim boomerang, hookshot, Iron Boots iron ball, copy rod | Each behaves as in 1 and 2 |
| 4 | Aim Movement **off** | Aim bow, move left and right sticks | Native aiming: right stick does not turn Link |
| 5 | Aim Movement on, release aim | Walk and run without aiming | Normal movement; no aim log line |
| 6 | Camera-Relative on, **Free Camera off** | Aim bow | Falls back to right-stick aim (same as row 2) |
| 7 | Camera-Relative on, **Free Camera on** (Aim Movement on and off) | Aim bow, move the camera with the right stick | Link's facing eases toward the camera's direction, with or without right-stick aim |
| 8 | Camera-Relative on, Free Camera on | Change Camera Turn Speed from 1% to 100% | Slow to fast turns; no snapping at 100% |
| 9 | Camera-Relative on, Free Camera on | Lock onto an enemy (Z) while aiming | Native facing; the mod does not turn Link |
| 10 | Any | Ride Epona, aim bow from horseback | Native horse aim; the mod does not act |
| 11 | Any | Hawkeye (Hawk Arrow) | Native aim; the mod does not act |
| 12 | Any | Toggle the setting while aiming | Change takes effect within a frame; no stuck stick |
| 13 | Any | Save, quit to title, reload save | Settings persist; aiming still works |
| 14 | Any | Disable the mod in Mod Manager, then re-enable | Behavior matches the enabled state; no crash on either change |

Also do the combined test: enable Aim Control with Twilit Essentials' aim movement on and with Dawnlight's Aim Movement
on, one pair at a time. Record whether the link turns twice as fast, jitters, or moves in the wrong direction.
See [COMPATIBILITY.md](../COMPATIBILITY.md).

## 6. Debugging checklist

Work down the list. Stop at the first item that fails and fix it before going further.

**Build**

- [ ] `cmake --build build` finishes with no errors.
- [ ] `build/mods/aim_control.dusk` exists and is a zip containing `mod.json` and `lib/<platform>/mod.so`.
- [ ] `mod.json` in the bundle has the right `version` and `id`.
- [ ] The Dusklight checkout used for `-DDUSKLIGHT_DIR` is the version your game runs.

**Load**

- [ ] The `.dusk` is in the correct mods folder for your OS.
- [ ] Aim Control appears in the Mod Manager list.
- [ ] Aim Control is enabled.
- [ ] After a rebuild, you clicked **Reload** (or restarted).
- [ ] The log contains `Aim Control initialized`. If not, check the log for a load error from the loader.
- [ ] The Mods panel shows the three Aiming controls.

**Aiming**

- [ ] You are using a controller with a right stick. Keyboard aiming does not use this path.
- [ ] Aim Movement is on in the Mods panel.
- [ ] The log shows `Aim Control mode: right-stick aim` once you aim a subject item.
- [ ] The item is one the mod supports: bow, boomerang, hookshot, iron ball or copy rod.
- [ ] You are not on Epona, in an event, or using Hawkeye (those are excluded on purpose).

**Camera-Relative**

- [ ] Free Camera is on in Dusklight's settings. The mod reads `game.freeCamera`. If that lookup fails, the mod
      stays in right-stick mode.
- [ ] Camera-Relative Aim is on in the Mods panel.
- [ ] You are not locked onto a target. Lock-on keeps native facing.
- [ ] The log shows `Aim Control mode: camera-relative aim`. If it shows right-stick aim instead, one of the two
      checks above failed.

**Conflicts**

- [ ] Twilit Essentials' aim movement is off, or you are testing it on purpose.
- [ ] Dawnlight's Aim Movement is off, or you are testing it on purpose.
- [ ] No other mod hooks `daAlink_c::setBodyAngleToCamera`. Disable mods one at a time to find any that do.

**Symptoms**

| Symptom | First thing to check |
| --- | --- |
| Link turns while walking without aiming | Mode log shows aim mode outside aiming; check the aim subject check and the item |
| Movement stops or goes the wrong way while aiming | Stick values not restored; check the post-hook is running (add a log line at the top of `after_body_angle`) |
| Link keeps turning after you release the right stick | Stick values not restored, or another mod's swap is reapplying |
| Camera-Relative does nothing | Free Camera off, or lock-on is active |
| Turns twice as fast with another aim mod | Two Aim Movement implementations stacked; disable one |
| Crash on load or reload | The log's last lines before the crash; try a clean build of the same Dusklight version |
| Crash when disabling the mod | Hooks or config handles used after unload; check `mod_shutdown` and the hook registration |

## 7. Before publishing

- [ ] Every row in the test matrix has a result, with the Dusklight version and controller noted.
- [ ] No crash in the test matrix or on repeated reload.
- [ ] The mod builds for Linux with the version you plan to publish.
- [ ] `mod.json.in` has the correct author and description. The `id` (`io.github.scoliosisjones.aim_control`) is
      permanent once released, so don't change it after the first release.
- [ ] `README.md` lists the version tested.
- [ ] The repo has no build output or Dusklight checkout committed (the `.gitignore` covers `build*/` and `dusklight/`).
