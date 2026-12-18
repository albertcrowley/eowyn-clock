# Eowyn wall clock

Target: Elecrow CrowPanel Advance 10.1-inch **hardware V1.3**, ESP32-P4, 1024 x 600 touch display.

This repository currently contains the Windows development setup and verification scripts. The custom clock firmware has not been implemented yet. SDKs, vendor downloads, generated installer configuration, and build artifacts are excluded from Git.

## Setup status

Environment checked on December 18, 2026: ESP-IDF 5.4.2, Python 3.11.15, Git 2.56.1, GCC 14.2.0, CMake 3.30.2, Ninja 1.12.1, and VS Code 1.151.0 are installed. VS Code has the ESP-IDF 2.3.0 and C/C++ 1.35.6 extensions. Python dependency validation passed.

The ESP32-P4 `hello_world` application, bootloader, and partition table built successfully. The application binary is `.tools/smoke-test/build/hello_world.bin` (209,504 bytes). Nothing was flashed. This generic test uses default flash settings and is not a board-configured display application.

The EIM-installed GCC tree had directory entries extracted as empty files, preventing compilation. The cached compiler ZIP matches the SDK manifest's SHA-256; it was extracted correctly to `.tools/riscv-toolchain`. The activation helper and development shell prefer that repaired compiler and include EIM's Git on PATH. EIM logging was moved into the workspace, and setup now directly executes verification so failures propagate.

Elecrow examples are still missing because command-line GitHub downloads are blocked in the Codex session. Display, touch, Wi-Fi, USB drivers, and hardware remain unverified. Serial enumeration showed only Bluetooth COM3 and COM4.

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

Use the development shell above for the repaired compiler; the original compiler under `C:\Espressif` remains malformed, and the VS Code extension's own build environment has not been verified. Hardware-specific display, touch, LVGL and C6 networking components will come from the V1.2 examples when we create the application. The generic smoke build verifies the compiler, not those components or the hardware. USB driver requirements will be checked against the connected device.

To fetch the remaining vendor examples and run verification without reinstalling the SDK, execute this in the development shell:

```powershell
& .\scripts\verify-toolchain.ps1
```

Use `-SkipVendorDownload` for an offline compiler check.

## Compatibility

- Elecrow explicitly maps V1.3 hardware to V1.2 software; V1.3 adds certification markings without circuit changes.
- Elecrow requires ESP-IDF 5.4.2 or later; this setup pins 5.4.2 as an initial vendor baseline. Later SDK upgrades need verification on this early P4 hardware.
- The vendor lists LVGL 9.1 for V1.2 software. Use matching board support, display, touch and Wi-Fi configuration from that branch.
- ESP32-C6 tools are included for the companion wireless module. Its firmware is not changed by setup.

Sources: [Elecrow board repository](https://github.com/Elecrow-RD/CrowPanel-Advanced-10.1inch-ESP32-P4-HMI-AI-Display-1024x600-IPS-Touch-Screen), [EIM CLI reference](https://docs.espressif.com/projects/idf-im-ui/en/latest/cli_commands.html), [EIM 0.23.4 release](https://github.com/espressif/idf-im-ui/releases/tag/v0.23.4), [VS Code portable mode](https://code.visualstudio.com/docs/setup/portable).
