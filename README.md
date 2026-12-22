# Eowyn wall clock

Target: Elecrow CrowPanel Advance 10.1-inch **hardware V1.3**, ESP32-P4, 1024 x 600 touch display.

A standalone digital clock built with ESP-IDF and LVGL. It shows a large 12-hour clock showing hours, minutes, and AM/PM, with touchscreen controls to set the hours and minutes. On startup, choose the local time and tap **Start**, or configure Wi-Fi for automatic time. While the clock runs, its controls are hidden. Touch anywhere to open **Options**, which contains **Set time**, **Set timer**, **Set colors**, **Sounds**, **Wi-Fi**, the volume and brightness sliders, the beep schedule, and **Done**. Tap **Done**, or leave the screen untouched for 30 seconds, to return to the clock. The inactivity timeout also closes open settings dialogs and discards unsubmitted time edits. **Cancel** returns from time setting to Options without changing the running clock. The initial time-setting dialog stays open until the clock starts manually or receives network time.

## Start here for development

- For UI, sound, timer, or animation changes, start with the [Windows simulator](#windows-simulator). Run its test action from the repository root before building for hardware.
- Use the [source layout](#source-layout) to find the owning module, and the [sprite workflow](#updating-hour-long-sprites) when changing artwork.
- For panel changes, use the [firmware build and flash instructions](#build-and-flash-the-panel). The normal build does not require hardware. Follow the [networking notes](docs/networking.md) before touching the C6 or the separate one-time key provisioner.

The pixel UI uses large square-cell digits over a subtle grid, with smaller pixel lettering for controls. Its generated fonts are committed in `main/clock_pixel_fonts.c`; regenerate them with `scripts/generate-pixel-fonts.py` after editing the glyph definitions.

Time starts at zero seconds when you tap **Start**. Wi-Fi can also set the time and date automatically using NTP, with Eastern Time and daylight-saving adjustments. After synchronization, the processor's monotonic timer keeps the clock running through network outages. Without Wi-Fi, manual time setting still works; set it again after power-off. There is no battery-backed timekeeping.

## Countdown timer

Open **Set timer** in Options and use the + and - buttons above and below each digit to set a duration from 00:01 to 99:59. **Start timer** starts the countdown and returns to the clock, where the large display shows the remaining minutes and seconds in place of the time. AM/PM is hidden while counting down; the regular clock returns when the timer expires or is cleared. The remaining time also appears in Options. While it runs, the Options button changes to **Cancel timer**; tap it to cancel the countdown. Back discards unsubmitted edits. The timer uses monotonic time, so Wi-Fi time corrections do not change its duration.

When the timer expires, the selected sound plays every two seconds for one minute, and a **Stop** button appears. Stop ends the alarm immediately. Timer alarms use the volume slider, including silence at 0%, and sound regardless of the scheduled beep setting. Restarting the device clears the timer.

## Wi-Fi and automatic time

Open **Wi-Fi** from Options, or from the initial Set time screen. Choose **Configure** and join the `Eowyn-Clock-…` Wi-Fi network on your phone using **`fastcat1`**, also shown on the clock. A browser setup page should open automatically; if it does not, open **http://192.168.4.1**. Scan for a 2.4 GHz network, enter its password, and connect. No phone app is required. The hotspot closes after 10 minutes or 15 seconds after a successful connection. **Stop setup** closes it manually. **Forget Wi-Fi** asks for confirmation before clearing saved credentials and starting a new setup session.

The P4 uses the existing C6 firmware over SDIO. Factory C6 firmware **2.12.3** and real network scans were verified on this panel; the host library is pinned to **2.12.3**, with `esp_wifi_remote` **0.16.1**, on the existing ESP-IDF **5.4.2**. The C6 has not been reflashed.

Credentials are saved only after a successful connection, in an encrypted P4 NVS partition using a read/write-protected HMAC hardware key. The Wi-Fi driver uses RAM-only storage. **On a board without a provisioned hardware key, connection works for the current session and the portal explicitly reports that credentials were not saved.** Normal firmware never creates a key or falls back to plaintext storage. The separate one-time key provisioner requires explicit approval before flashing because it permanently consumes one P4 eFuse key slot. See [networking notes](docs/networking.md).

NTP uses three public servers and applies `EST5EDT,M3.2.0/2,M11.1.0/2`. The date appears below AM/PM after synchronization. Automatic corrections do not play startup previews or catch up missed chimes. Manual **Start** still previews the tones when the current beep mode allows it; the next NTP update may correct a manually set time. The networking worker handles Wi-Fi, HTTP/DNS, and credential writes outside the LVGL thread. The Windows simulator stays offline and tests time synchronization using injected UTC samples.

**Sounds** is available on the initial time-setting screen and in Options. Choose Original, Classic chimes, Arcade, Music box, Birdsong, Cat chat, Gentle digital, Fairy bells, or Retro game with Previous/Next, and use Preview to hear the hour and three quarter-hour sounds. These are synthesized sounds. Preview respects volume (including 0%) but is available even when scheduled beeps are off or outside quiet hours. The choice takes effect immediately. Fairy bells is the default on first boot. The panel saves sound, volume, brightness, beep schedule, and display colors in general NVS when Options closes or after roughly 750 ms without another settings change. Those preferences are restored at boot and use a separate partition from encrypted Wi-Fi credentials. The Windows simulator keeps preferences only while its process is running. Scheduled playback still follows the beep schedule. All sets use two sounds on the hour and one distinct sound at each quarter.

The original chimes play through both speaker channels:

| Time | Sound |
| --- | --- |
| On the hour | Two high beeps (1047 Hz) |
| :15 | One low beep (523 Hz) |
| :30 | One middle beep (659 Hz) |
| :45 | One higher beep (784 Hz) |

When beeps are enabled for the current time, tapping **Start** previews the hour, :15, :30, and :45 sounds in that order. Scheduled chimes begin at the next quarter-hour; setting the time exactly on a quarter does not add an immediate chime to the preview. Cancelling an adjustment leaves the existing schedule alone. Playback runs on its own task so the display and touch controls keep working.

The **Beeps** selector in Options has three settings: **Off**, **9 AM - midnight**, and **All the time** (the first-boot default). The daytime setting includes the 9:00 AM chime and the 11:45 PM chime, and is silent from midnight through 8:59 AM, using the time set on the clock. This setting applies to previews and scheduled beeps immediately, independently of volume. Quiet hours do not stop the clock or hourly decorations, and missed beeps are not replayed when sound is enabled.

The volume slider in Options controls both channels from 0% (silent) to 100% (full-scale audio amplitude). It defaults to 50% and applies to the preview and scheduled chimes. Changes apply immediately, including during playback, and remain in effect when Options closes.

**Set colors** in Options offers eight swatches each for the clock background and text, with checkmarks for the current choices and a live preview. Changes apply immediately to the clock's digits and AM/PM label. **Back** returns to Options; the same 30-second inactivity timeout returns to the clock and keeps color changes. The controls retain their own readable colors regardless of the clock colors. The arcade palette contains black, white, red, blue, green, yellow, cyan, and magenta. The default colors are a black background and yellow text. The palette UI is isolated in `main/clock_color_picker.c` so a different picker can replace it later.

Hours and minutes occupy the top of the screen. AM/PM and the synchronized date sit beneath the digits. A randomly selected four-frame character dance loops below them for 10 seconds on startup and every quarter-hour, including when beeps are disabled or volume is zero. In Options, **Test animations** returns to the clock and plays a 30-second accelerated preview of an hour-long scene. Each press plays all hour-long scenes in reverse order: black-and-white cat, sleeping dragon, broom-riding girl, Kiki flying, then orange cat, with 30 seconds per scene. Scenes with a finale show it during their preview. Scheduled character animations do not interrupt the test. Each character has a contrasting background, revealed below the clock using an upward slide, a 2-by-2 checkerboard sweep, a wave, or staggered rows that begin at the bottom and travel left to right. Modes are shuffled in groups of four so each appears once per group. The reveal takes 1.2 seconds. Characters begin at a random horizontal grid position, then randomly stay still or move at a slow or fast pace. They choose a direction with room and turn at the screen edge if needed. During any hour-long scene, quarter-hour character animations are suppressed while the scheduled sounds continue. At each hourly boundary there is a 25% chance of an hour-long scene, with equal odds for each available scene. One scene features a sleeping orange cat with gently drifting Zs and a ball of yarn rolling from left to right in proportion to the current minute and second. At the next hour the cat wakes and bats the yarn off the left edge; the next hour is then independently selected. Hour-long scenes do not change the hourly or quarter-hour sound schedule. All hour scenes use a 4-pixel pitch (3 lit pixels, 1 gap), with 56-by-56-cell sprites; quarter-hour characters retain their original grid. The black-and-white cat sits and grooms between short walks every five minutes, stretches occasionally, and walks off at the hour. The dragon breathes, gathers treasure, blows smoke and sparks, and wakes with a sneeze at the hour. The flying scenes move across the screen over the hour; the broom-riding girl uses a newly generated four-frame sprite sheet. The preview temporarily replaces the normal scene, which continues tracking the time. A manually reset clock ends the current scene.

Each quarter-hour sprite uses four 28 x 28 transparent frames, advancing every 220 ms (an 880 ms loop). The poses alternate lifted and lowered heads with raised, extended, and lowered paws. Each source pixel is one 7 x 7 lit cell on the existing 9-pixel grid, for a 252 x 252 image. Each pose shares a fixed canvas and foot baseline, preserving grid alignment while the head and arms move. Transparent cells reveal the selected background grid; there is no surrounding frame. Drawing and animation use the normal LVGL refresh without a GIF decoder or decoded frame cache. The original GIF files and embedding helper remain available for later experiments, but are not included in the application binary.

The generated dance sheet is `images/kitty-dance-source.png` (four equal quadrants in reading order); the original single pose remains in `images/kitty-pixel-source.png`. Run `powershell -ExecutionPolicy Bypass -File scripts/convert-kitty-sprite.ps1` to regenerate the committed palette data in `main/clock_kitty_sprite.c`. The additional sheets are converted with `scripts/convert-dance-sprites.ps1` to RGB565 frames in `main/clock_dance_sprites.c`; black pixels are lifted to dark gray for visibility. Normal builds need neither the image generator nor the converters. See `images/kitty-dance-source.md` for generation details.

Brightness defaults to 100% and can be set from 5% to 100% in Options. The minimum keeps the display usable. The simulator shows the control but cannot adjust a physical backlight.

## Windows simulator

Double-click **`run-simulator.cmd`** to build and open the desktop clock. Use the mouse as the touchscreen. The simulator runs the same clock UI, timekeeping, chime schedule, stereo tone generator, and 0-100% volume control as the firmware, including the 50% default volume. Sound uses the PC's normal Windows audio output and system volume.

The launcher uses the native Windows compiler bundled with the installed CLion, existing CMake/Ninja tools, and LVGL 9.2.2 from the project's managed components or Espressif's installer cache. No extra download was needed on this machine. On another Windows machine, install CMake/Ninja and MinGW, and provide `-ToolchainBin` if the compiler is not detected. `-LvglPath` can point to an existing LVGL 9.2.2 checkout; otherwise the script uses the cache or downloads that version.

Run these from a normal PowerShell in the repository root; the ESP-IDF development shell is not required:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\simulator.ps1 -Action run
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\simulator.ps1 -Action build
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\simulator.ps1 -Action test
```

VS Code also has **Simulator: Run**, **Simulator: Build**, and **Simulator: Test** tasks. Close the simulator window before rebuilding after code changes. The executable is `simulator/build/eowyn-clock-simulator.exe`; it can also be launched directly after a successful build. Logs are saved beside it as `simulator.log` and `simulator-smoke.log`.

Desktop tests check all 60 starting minutes, rollover and rescheduling, duplicate suppression, stereo PCM output, silence at 0%, volume scaling, preview tones, beep modes, date rollover, Eastern DST transitions, and corrections without preview playback. UI tests cover controls, inactivity timeouts, color selection, Wi-Fi/reset dialogs, and injected time synchronization. Decoration checks cover rendered sprite movement, automatic hiding, grid alignment on black and blue backgrounds, and separation from the time label. Protocol tests cover credential length rules and malformed DNS datagrams. These tests do not replace phone provisioning, actual NTP connectivity, or encrypted-storage reboot checks on the panel.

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

The original clock was flashed to the connected panel on COM5, and Al confirmed that it works. The chime update was compiled and flashed with verified hashes, and all five timing tests passed on the panel. This is historical validation. New changes still need their own checks.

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
- `main/clock_decoration.c`: quarter-hour sprite selection, animation reveals and movement, plus the hourly scene selection.
- `main/clock_hour_scene.c` and `.h`: hour-long scene timing, sprite rendering, finales, and the accelerated preview order.
- `main/clock_motion.c`, `main/clock_reveal.c`, and `main/clock_dance_sprites.c`: quarter-hour movement, transitions, and generated art.
- `main/clock_timer.c` and `main/clock_calendar.c`: countdown state and conversion of synchronized UTC to Eastern Time.
- `main/chime.c`: shared stereo tone generation, volume control, and the preview sequence.
- `main/chime_output_esp32.c`: the panel's I2S output, amplifier, and audio worker task.
- `main/chime_schedule.c`: quarter-hour deadlines, independent of audio playback.
- `main/clock_platform.h`: monotonic time and preference storage interfaces. The ESP32 implementation stores the versioned preferences record in general NVS. The Windows implementation stores it in memory.
- `components/clock_network/`: network worker, captive portal, and encrypted credential store. The Windows build substitutes `simulator/clock_network_windows.c`.
- `main/CMakeLists.txt` and `simulator/CMakeLists.txt`: list shared C sources separately. Add new shared source files to both.
- `simulator/`: native Windows display, mouse input, audio output, and desktop build configuration.
- `tests/desktop_test.c`, `tests/network_protocol_test.c`, and `simulator/ui_smoke_test.c`: desktop logic/audio, network protocol, and UI tests.
- `tests/main/test_clock.c`: on-device Unity tests for timekeeping and the chime schedule.
- `main/main.c`: initialization and the single LVGL event loop. Keep LVGL calls on this task when extending the program.

Display timing, power rails, and touch pin assignments follow Elecrow's [V1.2 display example](https://github.com/Elecrow-RD/CrowPanel-Advanced-10.1inch-ESP32-P4-HMI-AI-Display-1024x600-IPS-Touch-Screen/tree/master/example/V1.2/idf-code/Lesson09-LVGL_Lighting_Control), which supports V1.3 hardware. The clock uses LVGL 9.2.2 and Espressif's EK79007 1.0.4 driver, both available in the local installer cache. We implement the small display/touch interface directly, without needing the vendor example checkout.

SDKs, vendor downloads, generated installer configuration, and build artifacts are excluded from Git.

### Updating hour-long sprites

Edit the source PNG in `images/`, then run its matching `scripts/convert-hour-*.ps1` converter from the repository root. These scripts regenerate the checked-in RGB565 arrays in `main/clock_hour_*.c`. The regular builds compile those arrays directly. Commit the source art and generated C together. Preserve transparency, aspect ratio, and a shared baseline for grounded poses.

For the black-and-white cat, the four sheets are `images/hour-pet-cat-{walk,groom,sit,stretch}.png`. The walk sheet is a 3-by-2 grid. Each other sheet has two poses side by side. Run `powershell -NoProfile -ExecutionPolicy Bypass -File scripts/convert-hour-pet-cat.ps1` after changing them. For new scenes, add the scene at the end of the enum before the count in `main/clock_hour_scene.h` so it appears first in the preview.

## Setup history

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
