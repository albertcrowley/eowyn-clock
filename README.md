# Eowyn wall clock

Target: Elecrow CrowPanel Advance 10.1-inch **hardware V1.3**, ESP32-P4, 1024 x 600 touch display.

A minimal standalone digital clock built with ESP-IDF and LVGL. It shows a large 12-hour clock with seconds and AM/PM, with touchscreen controls to set the hours and minutes. On startup, choose the local time and tap **Start**. Tap **Set time** to adjust it later; **Cancel** leaves the running clock unchanged.

Time starts at zero seconds when you tap **Start**. Set it again after a restart or power-off. This version uses the processor's timer; it has no network synchronization, date, automatic daylight-saving adjustment, or battery-backed timekeeping.

Chimes play through both speaker channels:

| Time | Sound |
| --- | --- |
| On the hour | Two high beeps (1047 Hz) |
| :15 | One low beep (523 Hz) |
| :30 | One middle beep (659 Hz) |
| :45 | One higher beep (784 Hz) |

Every tap of **Start** previews the hour, :15, :30, and :45 sounds in that order. Scheduled chimes begin at the next quarter-hour; setting the time exactly on a quarter does not add an immediate chime to the preview. Cancelling an adjustment leaves the existing schedule alone. Playback runs on its own task so the display and touch controls keep working.

The volume slider controls both channels from 0% (silent) to 100% (full-scale audio amplitude). It starts at 50% after each restart and applies to the preview and scheduled chimes. It remains accessible below the time-setting dialog, so you can adjust it before pressing **Start**. Changes also apply during playback. The setting is not saved across restarts.

## Windows simulator

Double-click **`run-simulator.cmd`** to build and open the desktop clock. Use the mouse as the touchscreen. The simulator runs the same clock UI, timekeeping, chime schedule, stereo tone generator, and 0-100% volume control as the firmware, including the 50% startup volume. Sound uses the PC's normal Windows audio output and system volume.

The launcher uses the native Windows compiler bundled with the installed CLion, existing CMake/Ninja tools, and LVGL 9.2.2 from the project's managed components or Espressif's installer cache. No extra download was needed on this machine. On another Windows machine, install CMake/Ninja and MinGW, and provide `-ToolchainBin` if the compiler is not detected. `-LvglPath` can point to an existing LVGL 9.2.2 checkout; otherwise the script uses the cache or downloads that version.

Run these from a normal PowerShell in the repository root; the ESP-IDF development shell is not required:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\simulator.ps1 -Action run
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\simulator.ps1 -Action build
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\simulator.ps1 -Action test
```

VS Code also has **Simulator: Run**, **Simulator: Build**, and **Simulator: Test** tasks. Close the simulator window before rebuilding after code changes. The executable is `simulator/build/eowyn-clock-simulator.exe`; it can also be launched directly after a successful build. Logs are saved beside it as `simulator.log` and `simulator-smoke.log`.

Desktop tests check all 60 starting minutes, rollover and rescheduling, duplicate suppression, stereo PCM output, silence at 0%, volume scaling, preview tone frequencies and counts, the rendered first frame, and the actual LVGL slider/time-setting callbacks. They run locally without a panel. The simulator tests application behavior; display wiring, physical touch, speaker loudness, and other board peripherals still require the real panel.

## Build and flash the panel

Start the development shell from the repository root:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\dev-shell.ps1
```

In that shell, build the firmware, list ports, and flash using the panel's actual serial port:

```powershell
idf.py build
python -m serial.tools.list_ports -v
idf.py -p COM5 flash monitor
```

Replace `COM5` with the port shown for the panel. Exit the monitor with Ctrl+]. The build produces `build/eowyn_clock.bin`, plus the bootloader and partition table. `idf.py flash` writes all three at their correct offsets. Dependencies are pinned in `main/idf_component.yml` and `dependencies.lock`; the component manager uses Espressif's registry or the installer cache.

The original clock was flashed to the connected panel on COM5, and Al confirmed that it works. The chime update was also compiled and flashed with verified hashes; all five timing tests passed on the panel. Chime playback still needs a listening check on the speakers.

## Timing tests

The test firmware exercises midnight rollover, all four quarter-hour events, duplicate suppression, time adjustments, and delayed polling. Run it in the development shell; this temporarily replaces the clock. Exit its monitor with Ctrl+] and run the final command to restore the clock:

```powershell
idf.py -C tests -p COM5 build flash monitor
idf.py -p COM5 flash monitor
```

## Source layout

- `main/board.c`: V1.3 panel power, EK79007 display, GT911 touch input, and the LVGL display interface.
- `main/clock_model.c`: time-of-day calculation using elapsed microseconds.
- `main/clock_ui.c`: LVGL clock labels and time-setting controls. Add graphical elements here.
- `main/chime.c`: shared stereo tone generation, volume control, and the preview sequence.
- `main/chime_output_esp32.c`: the panel's I2S output, amplifier, and audio worker task.
- `main/chime_schedule.c`: quarter-hour deadlines, independent of audio playback.
- `main/clock_platform.h`: the monotonic time interface, implemented separately for ESP32 and Windows.
- `simulator/`: native Windows display, mouse input, audio output, and desktop build configuration.
- `tests/desktop_test.c`: desktop logic and PCM audio tests.
- `tests/main/test_clock.c`: on-device Unity tests for timekeeping and the chime schedule.
- `main/main.c`: initialization and the single LVGL event loop. Keep LVGL calls on this task when extending the program.

Display timing, power rails, and touch pin assignments follow Elecrow's [V1.2 display example](https://github.com/Elecrow-RD/CrowPanel-Advanced-10.1inch-ESP32-P4-HMI-AI-Display-1024x600-IPS-Touch-Screen/tree/master/example/V1.2/idf-code/Lesson09-LVGL_Lighting_Control), which supports V1.3 hardware. The clock uses LVGL 9.2.2 and Espressif's EK79007 1.0.4 driver, both available in the local installer cache. We implement the small display/touch interface directly, without needing the vendor example checkout.

SDKs, vendor downloads, generated installer configuration, and build artifacts are excluded from Git.

## Setup status

Environment checked on December 18, 2026: ESP-IDF 5.4.2, Python 3.11.15, Git 2.56.1, GCC 14.2.0, CMake 3.30.2, Ninja 1.12.1, and VS Code 1.151.0 are installed. VS Code has the ESP-IDF 2.3.0 and C/C++ 1.35.6 extensions. Python dependency validation passed.

The ESP32-P4 `hello_world` application, bootloader, and partition table built successfully. The application binary is `.tools/smoke-test/build/hello_world.bin` (209,504 bytes). Nothing was flashed. This generic test uses default flash settings and is not a board-configured display application.

The EIM-installed GCC tree had directory entries extracted as empty files, preventing compilation. The cached compiler ZIP matches the SDK manifest's SHA-256; it was extracted correctly to `.tools/riscv-toolchain`. The activation helper and development shell prefer that repaired compiler and include EIM's Git on PATH. EIM logging was moved into the workspace, and setup now directly executes verification so failures propagate.

The full Elecrow example checkout is still missing because command-line GitHub downloads are blocked in the Codex session; it is not required to build this clock. The panel was subsequently identified on COM5 (CH340K USB serial), flashed successfully, and its initial clock display and touch controls confirmed by Al. Wi-Fi remains unverified.

## Windows setup

Run from this directory in a normal 64-bit PowerShell with internet access:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\setup.ps1
```

The script downloads the checksum-verified Espressif Installation Manager 0.23.4 and installs ESP-IDF 5.4.2, ESP32-P4 and ESP32-C6 toolchains, Python dependencies, CMake, Ninja, flashing/debugging tools, and missing prerequisites through EIM. EIM may prompt for elevation when installing prerequisites. SDK and editor files go under `.tools`; prerequisite installers and EIM also maintain files outside the workspace.

It checks out Elecrow's V1.2 ESP-IDF examples under `.vendor/elecrow`, builds an ESP32-P4 `hello_world` smoke test, and installs portable VS Code with Espressif ESP-IDF and Microsoft C/C++ extensions. It does not flash a device. Use `-SkipEditor` if you prefer another editor. Downloads and compilation require several GB of free disk space.

After setup:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\dev-shell.ps1
```

Open the portable editor:

```powershell
.\.tools\vscode\bin\code.cmd .
```

Use the development shell above for the repaired compiler; the original compiler under `C:\Espressif` remains malformed, and the VS Code extension's own build environment has not been verified. USB driver requirements will be checked against the connected device.

To fetch the remaining vendor examples and run verification without reinstalling the SDK, execute this in the development shell:

```powershell
& .\scripts\verify-toolchain.ps1
```

Use `-SkipVendorDownload` for an offline compiler check.

## Compatibility

- Elecrow explicitly maps V1.3 hardware to V1.2 software; V1.3 adds certification markings without circuit changes.
- Elecrow requires ESP-IDF 5.4.2 or later; this setup pins 5.4.2 as an initial vendor baseline. Later SDK upgrades need verification on this early P4 hardware.
- The vendor lists LVGL 9.1 for V1.2 software; this application's display interface uses LVGL 9.2.2 with the same panel timing and pin assignments.
- ESP32-C6 tools are included for the companion wireless module. Its firmware is not changed by setup.

Sources: [Elecrow board repository](https://github.com/Elecrow-RD/CrowPanel-Advanced-10.1inch-ESP32-P4-HMI-AI-Display-1024x600-IPS-Touch-Screen), [EIM CLI reference](https://docs.espressif.com/projects/idf-im-ui/en/latest/cli_commands.html), [EIM 0.23.4 release](https://github.com/espressif/idf-im-ui/releases/tag/v0.23.4), [VS Code portable mode](https://code.visualstudio.com/docs/setup/portable).
