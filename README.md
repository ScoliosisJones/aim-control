# Aim Control

Aim Control is a native [Dusklight](https://github.com/TwilitRealm/dusklight) mod for Twilight Princess. It changes how
the sticks behave while Link aims a bow, boomerang, hookshot, Iron Boots iron ball or copy rod.

| Setting | Default | What it does |
| --- | --- | --- |
| **Aim Movement** | On | The left stick moves Link while aiming, and the right stick aims. |
| **Camera-Relative Aim** | Off | Needs **Free Camera**. Link's facing and pitch ease toward the camera's view while aiming. Works with or without Aim Movement. |
| **Camera Turn Speed** | 50% | How fast Link turns toward the camera. Range 50–100%. |

Bow arrows fly along the camera's center, both horizontally and vertically. Gyro, mouse and touch aim work as they do in
Dusklight, with their sensitivity and inversion settings.

Every setting appears in the Mods panel and is saved per mod.

## Install

1. Download `aim_control.dusk` from the releases, or build it (see below).
2. Put it in your Dusklight mods folder:

| OS | Path |
| --- | --- |
| Windows | `%APPDATA%\TwilitRealm\Dusklight\mods` |
| Linux | `~/.local/share/TwilitRealm/Dusklight/mods` |
| macOS | `~/Library/Application Support/TwilitRealm/Dusklight/mods` |

3. Enable **Aim Control** in the in-game Mod Manager.

## Build

This project is built from the [Dusklight mod template](https://github.com/TwilitRealm/mod-template).

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo -DDUSKLIGHT_DIR=/path/to/dusklight
cmake --build build
```

The result is `build/mods/aim_control.dusk`. `DUSKLIGHT_VERSION` in `CMakeLists.txt` pins the Dusklight release
(currently `v2.0.2`). Build against the same version your Dusklight runs.

The mod includes Dusklight's internal game headers, so the Dusklight checkout must contain its submodules
(`extern/aurora` at least). A build is only valid for the platform it was built on.

On Windows, build from a Developer PowerShell for Visual Studio 2022 with the x64 toolchain.

## How it works

Aim Control hooks Dusklight's own aiming code and only changes its input. Link's yaw and pitch are still set by
Dusklight.

- **Aim Movement** replaces each aiming item's native action for the frame. The left stick drives movement and the
  right stick drives aim, through Dusklight's normal aim step.
- **Camera-Relative Aim** eases Link's yaw and pitch toward the camera's view before that aim step. The player's own
  input (stick, gyro, mouse, touch) still adds on top, with its sensitivity and inversion.
- **Arrows** launch along the camera's center ray, with a line check against walls.

Horseback riding, events and Hawkeye are left alone, as is lock-on for Camera-Relative Aim.

## Testing

To install the mod for an in-game test, see [docs/TESTING.md](docs/TESTING.md). It covers the install steps, the
debugging checklist and the checks to do before publishing.

## Compatibility

Read [COMPATIBILITY.md](COMPATIBILITY.md) before installing alongside Twilit Essentials or Dawnlight. Both also change
aiming, and running them together with this mod can stack stick changes.

## Status

Tested in game on Windows with Dusklight `v2.0.2`, covering Aim Movement, Camera-Relative Aim, arrow aim and gyro aim.
