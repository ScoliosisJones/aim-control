# Testing Aim Control in game

Install the mod in Dusklight and check it in game before publishing a build.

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

## 5. Debugging checklist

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

## 6. Before publishing

- [ ] The mod has been tested in game with the Dusklight version and controller noted.
- [ ] No crash on repeated reload.
- [ ] The mod builds for Linux with the version you plan to publish.
- [ ] `mod.json.in` has the correct author and description. The `id` (`io.github.scoliosisjones.aim_control`) is
      permanent once released, so don't change it after the first release.
- [ ] `README.md` lists the version tested.
- [ ] The repo has no build output or Dusklight checkout committed (the `.gitignore` covers `build*/` and `dusklight/`).
