# Mason Launcher

A Minecraft launcher with a simple window: instances on the left, everything about the selected one on the right.

**This is not an official Minecraft product. It is not approved by or associated with Mojang or Microsoft.**

[Русский](README_ru.md)

- Separate instances with their own version, loader, mods and worlds
- Fabric, NeoForge, Forge and Quilt in one click, the right build is picked for the version
- Instances that always use the latest release or snapshot
- Worlds are archived before they are opened in another version of the game
- Sign-in with Ely.by, own auth servers and offline profiles
- Themes with own colors, pictures and sounds, installed from a .zip

## Download

Windows 10 and 11, 64-bit: [the latest release](https://github.com/tetserebriy-dot/MasonLauncher/releases/latest). The launcher updates itself after that.

## Build

CMake, a C++23 compiler and Qt 6 are needed. See [`.github/workflows/mason-windows.yml`](../.github/workflows/mason-windows.yml) for the exact steps of the Windows build.

## Based on

Mason Launcher is a fork of [Freesm Launcher](https://github.com/FreesmTeam/FreesmLauncher), which is a fork of [Prism Launcher](https://github.com/PrismLauncher/PrismLauncher). Most of the code is written by their authors and contributors. Please do not report problems of Mason Launcher to them.

License: GPL-3.0-only, see [LICENSE](../LICENSE) and [COPYING.md](COPYING.md).
