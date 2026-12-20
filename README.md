# Eowyn wall clock

Target: Elecrow CrowPanel Advance 10.1-inch **hardware V1.3**, ESP32-P4, 1024 x 600 touch display.

A standalone digital clock built with ESP-IDF and LVGL. It shows a large 12-hour clock with seconds and AM/PM, with touchscreen controls to set the hours and minutes. On startup, choose the local time and tap **Start**, or configure Wi-Fi for automatic time. While the clock runs, its controls are hidden. Touch anywhere to open **Options**, which contains **Set time**, **Set colors**, **Wi-Fi**, the volume slider, the beep schedule, and **Done**. Tap **Done**, or leave the screen untouched for 30 seconds, to return to the clock. The inactivity timeout also closes open settings dialogs and discards unsubmitted time edits. **Cancel** returns from time setting to Options without changing the running clock. The initial time-setting dialog stays open until the clock starts manually or receives network time.

Time starts at zero seconds when you tap **Start**. Wi-Fi can also set the time and date automatically using NTP, with Eastern Time and daylight-saving adjustments. After synchronization, the processor's monotonic timer keeps the clock running through network outages. Without Wi-Fi, manual time setting still works; set it again after power-off. There is no battery-backed timekeeping.

## Wi-Fi and automatic time

Open **Wi-Fi** from Options, or from the initial Set time screen. Choose **Configure** and join the `Eowyn-Clock-…` Wi-Fi network on your phone using **`fastcat1`**, also shown on the clock. A browser setup page should open automatically; if it does not, open **http://192.168.4.1**. Scan for a 2.4 GHz network, enter its password, and connect. No phone app is required. The hotspot closes after 10 minutes or 15 seconds after a successful connection. **Stop setup** closes it manually. **Forget Wi-Fi** asks for confirmation before clearing saved credentials and starting a new setup session.

The P4 uses the existing C6 firmware over SDIO. Factory C6 firmware **2.12.3** and real network scans were verified on this panel; the host library is pinned to **2.12.3**, with `esp_wifi_remote` **0.16.1**, on the existing ESP-IDF **5.4.2**. The C6 has not been reflashed.

Credentials are saved only after a successful connection, in an encrypted P4 NVS partition using a read/write-protected HMAC hardware key. The Wi-Fi driver uses RAM-only storage. **On a board without a provisioned hardware key, connection works for the current session and the portal explicitly reports that credentials were not saved.** Normal firmware never creates a key or falls back to plaintext storage. The separate one-time key provisioner requires explicit approval before flashing because it permanently consumes one P4 eFuse key slot. See [networking notes](docs/networking.md).

NTP uses three public servers and applies `EST5EDT,M3.2.0/2,M11.1.0/2`. The date appears below AM/PM after synchronization. Automatic corrections do not play startup previews or catch up missed chimes. Manual **Start** still previews the tones when the current beep mode allows it; the next NTP update may correct a manually set time. Networking, scanning, HTTP/DNS, and flash writes run outside the LVGL thread. The Windows simulator stays offline and tests time synchronization using injected UTC samples.

Chimes play through both speaker channels:

| Time | Sound |
| --- | --- |
| On the hour | Two high beeps (1047 Hz) |
| :15 | One low beep (523 Hz) |
| :30 | One middle beep (659 Hz) |
| :45 | One higher beep (784 Hz) |

When beeps are enabled for the current time, tapping **Start** previews the hour, :15, :30, and :45 sounds in that order. Scheduled chimes begin at the next quarter-hour; setting the time exactly on a quarter does not add an immediate chime to the preview. Cancelling an adjustment leaves the existing schedule alone. Playback runs on its own task so the display and touch controls keep working.

The **Beeps** selector in Options has three settings: **Off**, **9 AM - midnight**, and **All the time** (the startup default). The daytime setting includes the 9:00 AM chime and the 11:45 PM chime, and is silent from midnight through 8:59 AM, using the time set on the clock. This setting applies to previews and scheduled beeps immediately, independently of volume. Quiet hours do not stop the clock or hourly GIF decorations, and missed beeps are not replayed when sound is enabled. The selection resets after a restart.

The volume slider in Options controls both channels from 0% (silent) to 100% (full-scale audio amplitude). It starts at 50% after each restart and applies to the preview and scheduled chimes. Changes apply immediately, including during playback, and remain in effect when Options closes. The setting is not saved across restarts.

**Set colors** in Options offers eight swatches each for the clock background and text, with checkmarks for the current choices and a live preview. Changes apply immediately to the clock's digits and AM/PM label. **Back** returns to Options; the same 30-second inactivity timeout returns to the clock and keeps color changes. The controls retain their own readable colors regardless of the clock colors. Colors reset to the dark background and white text on restart. The palette UI is isolated in `main/clock_color_picker.c` so a different picker can replace it later.

The animated `images/kitty1.gif` decoration appears for 10 seconds when you press **Start** and on each hourly chime, including when the volume is zero. It loops in a reserved upper-right corner, scaled to fit 150 x 150 pixels, above the time display. The decoder pauses when the decoration disappears. Quarter-hour chimes do not show the decoration.

The decoration's frame is 10% of the displayed image's longer side (15 pixels for the current GIF). Its inner color averages 20 samples around the first frame's perimeter, accounting for transparency, and fades linearly to the current clock background at the outer edge. Changing the clock background updates the fade automatically. The frame stays clear of the time display.

Both builds embed the original GIF automatically through `cmake/EmbedGif.cmake`; no image conversion tool, SD card, or runtime file copy is needed. Replacing the GIF and rebuilding regenerates its embedded data. GIF support and the cached decoder are enabled in both targets. The cached decoder avoids the default LVGL 9.2.2 decoder's [known boundary-check bug](https://github.com/lvgl/lvgl/pull/7675), without patching the dependency or changing the GIF. An older local `sdkconfig` must enable both `CONFIG_LV_USE_GIF=y` and `CONFIG_LV_GIF_CACHE_DECODE_DATA=y` before building the panel firmware.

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

Desktop tests check all 60 starting minutes, rollover and rescheduling, duplicate suppression, stereo PCM output, silence at 0%, volume scaling, preview tones, beep modes, date rollover, Eastern DST transitions, and corrections without preview playback. UI tests cover controls, inactivity timeouts, color selection, Wi-Fi/reset dialogs, and injected time synchronization. Decoration checks cover GIF loading and frame changes, automatic hiding, the rendered gradient frame, and separation from the time label. Protocol tests cover credential length rules and malformed DNS datagrams. These tests do not replace phone provisioning, actual NTP connectivity, or encrypted-storage reboot checks on the panel.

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

Replace `COM5` with the port shown for the panel. Exit the monitor with Ctrl+]. The build produces `build/eowyn_clock.bin`, plus the bootloader and partition table. `idf.py flash` writes all three at their correct offsets. Direct dependencies are pinned in the component manifests; the component manager updates the lock file when resolving new dependencies. The networking partition table expands the application to 3 MB and reserves 64 KB for encrypted credentials, so flash the partition table when upgrading.

This machine can build with downloaded Wi-Fi archives while command-line registry downloads are unavailable:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File scripts/prepare-network-dependencies.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File scripts/build-firmware.ps1 -LocalDependencies
```

The offline path also requires the existing managed LVGL/display/CMake-utility components. For a normal online build, use `scripts/build-firmware.ps1` without `-LocalDependencies`, or the usual ESP-IDF shell. An old generated `sdkconfig` must be regenerated from `sdkconfig.defaults` for the new SDIO, SNTP, and partition settings; keep a backup if it contains local changes.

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
- `main/clock_decoration.c`: timed corner decorations using LVGL's GIF decoder.
- `images/kitty1.gif`: the embedded sample animation.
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

The full Elecrow example checkout is still missing because command-line GitHub downloads are blocked in the Codex session; it is not required to build this clock. The panel was subsequently identified on COM5 (CH340K USB serial), flashed successfully, and its initial clock display and touch controls confirmed by Al. The networking work verified factory C6 firmware 2.12.3, real SDIO scans, and on-device HTTP portal handlers; phone/router/NTP and encrypted reboot validation are tracked in [networking notes](docs/networking.md).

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
