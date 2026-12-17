# DS4 Color

A small experimental GoldHEN game plugin to change the DualShock 4 light bar color. Default is red. No soldering or USB-C changes required.

**Status: alpha.** PS4 hardware behavior, firmware 14.02 support, and the build recipe are not yet verified. This is not controller firmware and does not permanently store colors in the DS4. It runs inside games, not the PS4 home screen.

## How it works

Games already open a controller handle to read input. The plugin hooks the two normal input-read functions, calls the original function, and periodically requests a custom LED color using that same handle. Input data and return values are left alone. No button, vibration, or stick changes are intended.

The refresh is limited to four times per second per handle. This is not an exclusive lock: games or system software may briefly or continuously override the color. Multiple controllers in a game may be affected. Do not use with PSVR.

## Color

Edit ds4_color.txt using a text editor. The file contains one line of RGB hex digits:

| Color | Value |
|---|---|
| Red | FF0000 |
| Green | 00FF00 |
| Blue | 0000FF |
| Purple | A020F0 |
| Orange | FF8000 |
| Dimmer red | 800000 |

The color is read at game launch. An invalid or missing file defaults to red.

## Build

Open the Actions tab, select the build workflow and run it manually if needed. A successful build should provide a ds4-color-experimental artifact containing the PRX and config file. Do not install a failed or missing build.

For local Linux development, install the OpenOrbis toolchain and GoldHEN SDK, set OO_PS4_TOOLCHAIN and GOLDHEN_SDK to their directories, then run:

    make test
    make -C "$GOLDHEN_SDK" PRINTF=1 DEBUGFLAGS=1
    make

The output should be build/ds4_color.prx. The host tests only validate the hex parser, not the console hooks.

## First test on a PS4

1. Back up /data/GoldHEN/plugins.ini via FTP.
2. Transfer ds4_color.prx to /data/GoldHEN/plugins/ and ds4_color.txt to /data/GoldHEN/.
3. Add /data/GoldHEN/plugins/ds4_color.prx under the CUSA section for one known stable game in plugins.ini. If that section already exists, append the line to it. Do not use [default] for the first test.
4. Disable GamePad Helper or other controller-hook plugins for that game to avoid conflicts.
5. Enable plugin loading in GoldHEN, launch the game, and check the color, buttons, sticks and vibration.
6. Close the game before changing the config or disabling the plugin. GoldHEN must be running again after a reboot.

This uses experimental in-process detours. The original SDK trampoline and restoration behavior may vary with firmware; the input stubs and live unloading are not validated. If the game crashes or input behaves abnormally, close the game, remove the plugin entry, and restore the INI backup. If the console crashes, reboot normally and disable plugin loading before relaunching. Avoid testing with unsaved game progress.

## Source layout

- source/main.c: plugin lifecycle, controller hooks and LED refresh.
- source/color.h: small RGB hex parser, independent of the PS4 SDK.
- tests/test_color.c: host-side parser tests.
- Makefile: Linux cross-build and host test commands.
- .github/workflows/build.yml: automated build.

## References and credits

- [GoldHEN Plugin SDK](https://github.com/GoldHEN/GoldHEN_Plugins_SDK) for the hook API.
- [GoldHEN GamePad Helper](https://github.com/GoldHEN/GoldHEN_Plugins_Repository/tree/main/plugin_src/gamepad_helper) for reference on gamepad hook and plugin conventions.
- [OpenOrbis PS4 toolchain](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain) for the pad API and cross-compiler support.
