# Aim Control

![Aim Control](res/banner.png)

Aim Control is a mod for [Dusklight](https://github.com/TwilitRealm/dusklight) that reworks aiming in Twilight Princess.
Its goal is a free-aiming feel inspired by the Ocarina of Time remake. It applies to the bow, boomerang, hookshot,
Iron Ball and copy rod.

## Features

| Setting | Default | What it does |
| --- | --- | --- |
| **Aim Movement** | On | The left stick moves Link while aiming, and the right stick aims. |
| **Camera-Relative Aim** | Off | Needs **Free Camera**. Link's facing and pitch ease toward the camera's view while aiming. Works with or without Aim Movement. Applies to the bow, boomerang, hookshot and copy rod. |
| **Camera Turn Speed** | 50% | How fast Link turns toward the camera. Range 50–100%. |

Bow arrows fly along the camera's center, both horizontally and vertically. Gyro, mouse and touch aim keep working with
their sensitivity and inversion settings.

## Known limitations

- **Iron Ball:** Camera-Relative Aim is not available for the Iron Ball yet. Its camera aims from the ball's position,
  not from the camera's view, so the Iron Ball uses Dusklight's native aim. Aim Movement still applies to it. Tracked in
  [issue #1](https://github.com/ScoliosisJones/aim-control/issues/1).

## Install

1. Download `aim_control.dusk` from the latest release.
2. Put it in your Dusklight mods folder:

| OS | Path |
| --- | --- |
| Windows | `%APPDATA%\TwilitRealm\Dusklight\mods` |
| Linux | `~/.local/share/TwilitRealm/Dusklight/mods` |
| macOS | `~/Library/Application Support/TwilitRealm/Dusklight/mods` |

3. Enable **Aim Control** in the in-game Mod Manager. Its settings appear under **Aiming**.

Requires Dusklight `v2.0.2`.

## Compatibility

Twilit Essentials and Dawnlight each have their own aim movement. Use one at a time. Running them together with Aim
Control stacks their stick changes.
