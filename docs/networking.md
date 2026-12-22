# Networking implementation notes

## Verified project and board facts

- Existing framework: ESP-IDF 5.4.2, C, LVGL 9.2.2. Keep this framework and SDK.
- Processor: ESP32-P4 silicon v1.3, 16 MB flash, 32 MB PSRAM, COM5.
- Elecrow hardware V1.3 has no circuit changes from V1.2. Use V1.2 software.
- V1.2 SDIO: D0 GPIO17, D1 GPIO16, D2 GPIO15, D3 GPIO14, CLK GPIO18, CMD GPIO19, C6 EN GPIO32. The older one-bit tutorial maps D0 differently and must not be copied.
- Elecrow's V1.2 guide uses ESP-Hosted ~2.7.0 and esp_wifi_remote ^0.16.1. These expose the standard ESP-IDF esp_wifi APIs to P4 applications.
- Locally cached ESP-Hosted 3.1.0 requires ESP-IDF >=5.5 and is unsuitable here. Version 2.7.0 supports IDF >=5.3. Compatible archives have been downloaded without changing the SDK.
- The initial read-only P4 inspection found Secure Boot and flash encryption disabled and all six key slots empty. KEY0 was provisioned afterward, as recorded below.

## Compatibility gate (passed)

`diagnostics/wifi_probe` is a standalone P4 diagnostic. It uses RAM-only Wi-Fi configuration, queries the C6 firmware version, and scans without joining a network or changing the C6 firmware. It intentionally has no OTA calls. Its SDK defaults use the V1.2 pin mapping and a conservative 20 MHz four-bit SDIO bus.

The installed P4 application was backed up to the ignored `.tools/panel-before-network.bin` before hardware testing. The factory C6 reports **2.12.3**. The initial 2.7.0 host diagnostic returned nine networks but reported a version warning; a matching **2.12.3** host diagnostic returned eight networks without that warning. Both used **esp_wifi_remote 0.16.1** on IDF 5.4.2. The C6 firmware was not changed. Hardware logs are in `.tools/c6-probe-2.7.log` and `.tools/c6-probe-2.12.log`.

The full network-enabled clock has also booted on the panel, initialized SDIO, and started the setup AP/DHCP server alongside the display/audio subsystem. The original application and partition table backups remain available. The application partition now spans 3 MB; the encrypted credential partition occupies 64 KB at `0x310000`.

## Library assessment

| Candidate | Assessment |
| --- | --- |
| Espressif ESP-Hosted + esp_wifi_remote | Manufacturer-selected transport for the P4/C6 link; verified and pinned to 2.12.3 / 0.16.1 after factory firmware inspection. |
| Espressif Network Provisioning | Lists all targets including P4. Uses protocomm provisioning sessions; SoftAP transport alone is not a plain browser captive portal. |
| ESP Captive Portal (nordesems) | Native IDF, but its published target manifest does not list P4. No need to add that compatibility uncertainty. |
| ESP Captive Portal (foxblock) | Depends on Arduino and ESPAsyncWebServer. Inappropriate for the existing IDF project. |
| ESP32 WiFi Manager (tonyp7) | Published requirements focus on ESP32/S2 and IDF 4.x; no verified P4/C6 compatibility. |
| Arduino WiFiManager | Arduino library; would add an unnecessary framework dependency. |
| Official IDF captive portal example | Selected foundation: ESP-IDF HTTP server, DNS redirection, AP/STA netifs, and captive HTTP responses above the verified remote Wi-Fi driver. The DNS parser was bounded and restricted to one question rather than copying the example's unbounded parsing. |

## Component boundaries

- A reusable networking component owns connection state, credential storage, provisioning lifecycle, and SNTP. UI code only queues requests and reads status snapshots; it does not perform Wi-Fi RPCs, DNS, HTTP, or credential writes.
- A separate portal layer registers HTTP handlers on ESP-IDF's server, keeping route ownership explicit for a later authenticated LAN settings/asset interface.
- A bounded setup session uses a password-protected, per-device SoftAP, a phone-friendly network scan/credential form, DNS redirection, and HTTP captive-portal responses. Replacement credentials are saved only after obtaining an IP on the requested SSID; failures retain the last working stored credentials.
- The setup hotspot uses the requested simple password `fastcat1` (eight characters, meeting WPA2's minimum), which is also displayed on the panel. Portal session tokens remain randomly generated.
- Credentials must stay out of logs and URLs, use RAM-only Wi-Fi driver storage, and be persisted only through protected NVS. NVS encryption can use the P4 HMAC peripheral without enabling full flash encryption. Provisioning its hardware key consumes an eFuse slot permanently and must be a separate, explicit step; normal firmware must never silently create that key or fall back to plaintext credential storage.
- Automatic time uses SNTP UTC and the Eastern POSIX TZ rule `EST5EDT,M3.2.0/2,M11.1.0/2` through IDF's libc. Network loss keeps the monotonic clock running. Corrections rebase scheduled chimes without preview/catch-up sounds. Desktop tests cover date and DST transitions using equivalent Windows time-zone APIs.

## Storage provisioning

Normal clock firmware does not burn eFuses. It accepts an existing HMAC_UP key only if the key is read/write protected, derives NVS keys using Espressif's security provider, and initializes only the `clock_wifi` partition with those keys. The general `nvs` partition holds SDK state and ordinary clock preferences (sound, volume, beep schedule, and colors); `WIFI_STORAGE_RAM` prevents credentials from being persisted by the driver or in the C6's flash. There is no plaintext-credential fallback.

`diagnostics/provision_storage` is a **separate, one-time, irreversible P4 application**. Its source is reviewable in `main/provision.c`. When explicitly flashed, it refuses to overwrite an occupied KEY0 slot, generates a 256-bit key with hardware entropy, writes it using `esp_efuse_write_key(... HMAC_UP ...)`, and verifies read/write protection. It never prints or exports the key. It does not enable Secure Boot, full flash encryption, or touch the C6. Once provisioned, that key slot cannot be reused or restored by reflashing; deleting saved Wi-Fi leaves the key available for the next configuration.

Build-only command (does not flash or change eFuses):

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File scripts/build-diagnostic.ps1 -Project provision_storage
```

Flashing this application requires separate explicit approval. Until then, the normal application can connect and synchronize time for the current session, but the portal warns that credentials are not saved. Encrypted NVS protects against raw flash readout; without Secure Boot, it does not prevent someone with physical flashing access from installing firmware that uses the device's keys.

On 2026-12-19, Al explicitly approved provisioning after confirming phone Wi-Fi setup and automatic NTP time worked on the panel. KEY0 was provisioned successfully for HMAC with read/write protection verified; five application key slots remain. No Secure Boot, flash-encryption, or C6 firmware changes were made. The key was generated on the P4 and never exported. Evidence: `.tools/storage-key-provision.log`.

The normal clock firmware was restored and reported `clock_store: Encrypted Wi-Fi storage ready` on boot, confirming successful protected-key derivation and initialization of the encrypted credential partition. Evidence: `.tools/storage-ready-boot.log`. Wi-Fi must be configured once more because the earlier session-only credentials were never persisted.

## Build and validation

- Standard builds use the pinned component manifests and IDF component manager.
- `scripts/prepare-network-dependencies.ps1` extracts verified vendor archives downloaded through a browser (or downloads them itself when allowed). `scripts/build-firmware.ps1 -LocalDependencies` builds without registry access, using these exact archives and the already installed LVGL/display components.
- `scripts/build-diagnostic.ps1 -Project wifi_probe` builds the non-updating SDIO diagnostic.
- `scripts/build-firmware.ps1 -LocalDependencies -NetworkSelfTest` enables a development-only on-device HTTP check. It exercises the actual local portal/status/scan handlers and rejects missing session credentials and malformed connection requests. Normal builds leave this test code disabled.
- Desktop CTest suites cover clock/audio/date/DST behavior, UI/settings/sync handling, credential limits, and malformed DNS packets. The Windows backend is deliberately offline; it never changes the PC's Wi-Fi configuration.
- The on-device HTTP check passed on the actual P4/C6 stack: portal/status/network-list GETs returned 200; invalid session requests returned 403; malformed credentials returned 400; the scan request returned 200 and a C6 scan completed. The test exposed and fixed AP readiness and IPv4-mapped IPv6 socket handling. Evidence: `.tools/network-http-test.log`.
- Al confirmed phone provisioning and real Wi-Fi/NTP synchronization worked. Encrypted credential saving/reconnect after reboot still needs verification after entering Wi-Fi once more with the hardware key now provisioned; earlier session-only credentials were not saved. Unit tests and local HTTP checks alone are not evidence of these results.

## References

- [Elecrow revisions and V1.3 compatibility](https://github.com/Elecrow-RD/CrowPanel-Advanced-10.1inch-ESP32-P4-HMI-AI-Display-1024x600-IPS-Touch-Screen/blob/master/readme.md)
- [Elecrow V1.2 hardware/software guide](https://github.com/Elecrow-RD/CrowPanel-Advanced-10.1inch-ESP32-P4-HMI-AI-Display-1024x600-IPS-Touch-Screen/blob/master/Eagle_SCH%26PCB/1.2/readme.md)
- [ESP-Hosted 2.7.0](https://components.espressif.com/components/espressif/esp_hosted/versions/2.7.0)
- [Matched ESP-Hosted 2.12.3](https://components.espressif.com/components/espressif/esp_hosted/versions/2.12.3)
- [esp_wifi_remote 0.16.1](https://components.espressif.com/components/espressif/esp_wifi_remote/versions/0.16.1)
- [Network Provisioning](https://components.espressif.com/components/espressif/network_provisioning)
- [ESP Captive Portal](https://components.espressif.com/components/nordesems/esp-captive-portal)
- [ESP32 WiFi Manager](https://github.com/tonyp7/esp32-wifi-manager)
- [Arduino WiFiManager](https://github.com/tzapu/WiFiManager)
- [Official captive portal example](https://github.com/espressif/esp-idf/tree/v5.4.2/examples/protocols/http_server/captive_portal)
- [IDF 5.4.2 P4 NVS encryption configuration](https://docs.espressif.com/projects/esp-idf/en/v5.4.2/esp32p4/api-reference/kconfig.html#config-nvs-sec-key-protection-scheme)
