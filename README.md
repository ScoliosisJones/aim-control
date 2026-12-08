# Aim Control

A native [Dusklight](https://github.com/TwilitRealm/dusklight) mod for Twilight Princess that changes how the
sticks behave while Link is aiming a bow, boomerang, hookshot, iron ball or copy rod.

| Setting | Default | What it does |
| --- | --- | --- |
| **Aim Movement** | On | The left stick moves Link while aiming. The right stick aims. |
| **Camera-Relative Aim** | Off | Needs **Free Camera** (Dusklight's `game.freeCamera`). While aiming, Link's facing eases toward the camera's direction. Used only when Aim Movement is off, since the right stick aims whenever Aim Movement is on. |
| **Camera Turn Speed** | 25% | How quickly Link turns toward the camera in Camera-Relative Aim. |

Camera-Relative Aim falls back to Aim Movement when Free Camera is off. Every setting appears in the Mods panel
and is saved per mod.

## Install

1. Download `aim_control.dusk` from the releases, or build it (below).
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
(`extern/aurora` at least). A local build is only valid for your own platform.

## How it works

Both features hook `daAlink_c::setBodyAngleToCamera`, which turns Link from the stick values it finds while aim input is
held. The pre-hook decides what those values should be for the frame, and the post-hook restores the native values
so movement, animation and other callers see the real left-stick state.

- **Aim Movement** substitutes the right stick, the same method used by Dawnlight's Aim Movement.
- **Camera-Relative Aim** zeroes the stick, so it cannot turn Link, and eases Link's yaw toward the camera's
  horizontal view direction, the same target Dawnlight's `face_camera_view_yaw` snaps to.

Only native aim subjects are affected. Horseback riding, events and Hawkeye are left alone, as is lock-on for
Camera-Relative Aim.

## Testing

To install the mod for an in-game test, see [docs/TESTING.md](docs/TESTING.md). It covers the install steps, a
test matrix, the debugging checklist and the checks to do before publishing.

## Compatibility

Read [COMPATIBILITY.md](COMPATIBILITY.md) before installing alongside Twilit Essentials or Dawnlight. Two other mods
already implement Aim Movement, and running them together with this mod can stack stick swaps.

## Status

This mod has been compiled against Dusklight `v2.0.2` and `v2.0.3`. It has not been run in game. Treat the in-game
behavior as unverified until tested on real hardware, especially Camera-Relative Aim during aim with the native aim
camera.
