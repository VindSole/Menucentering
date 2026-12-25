# Menucentering

An ASI plugin for GTA IV that fixes the pause menu on ultrawide screens.

- Centres the menu tabs, with matching mouse hover and click areas (pause and title screen menus).
- Removes the horizontal stretch from the pause map, keeping blips, zone names, waypoints and area circles in place.

## Requirements
- GTA IV 1.2.0.59
- An ASI loader

## Installation
Copy `Menucentering.asi` into the game's `plugins` folder.

## Notes
- Tested at 3440x1440. 32:9 and windowed mode are expected to work but are untested.
- At 16:9 the map is left unchanged, but the tabs are still centred.
- The plugin writes `Menucentering.log` next to itself; include it when reporting a problem.

## Building
Needs Visual Studio with the v143 toolset and [plugin-sdk](https://github.com/DK22Pac/plugin-sdk), with the `PLUGIN_SDK_DIR` environment variable set and the GTA IV libraries built.
Open `Menucentering.slnx` and build for x86. Release builds go to `output\release`, or straight to the game's `plugins` folder if the `GTA_IV_DIR` environment variable is set to your GTA IV folder.

## Credits
Most of the code was written by [Claude](https://github.com/claude) (Anthropic).
