# AGENTS.md

ESP-IDF project (branch `waveshare-lcd-1.85`): an LVGL navigation HUD on the Waveshare ESP32-S3-LCD-1.85 board driving a 360x360 ST77916 panel over QSPI.

## Environment
- ESP-IDF v6.0.3 at `C:\esp\v6.0.3\esp-idf` (see `.vscode/settings.json`).
- Default target: `esp32s3` (set in `sdkconfig.defaults`).
- Serial port used by the workspace: `COM9` (may enumerate as another COM port, e.g. `COM6`).
- Build system: CMake + `idf.py`. Build output goes to `build/`.
- Managed components live in `managed_components/` (pulled by the IDF Component Manager from `main/idf_component.yml`); do not edit or commit them. `dependencies.lock` pins versions.

## Build / Flash / Monitor
This machine's ESP-IDF was installed by EIM, so activate it with the EIM profile script (not `export.ps1`, which expects tools under `~/.espressif`):

```powershell
. "C:\Espressif\tools\Microsoft.v6.0.3.PowerShell_profile.ps1"
idf.py build
idf.py -p COM9 flash monitor
idf.py fullclean          # after sdkconfig.defaults / partition changes
idf.py menuconfig
```

Tools live in `C:\Espressif\tools`; the Python venv is `C:\Espressif\tools\python\v6.0.3\venv`.

There is no host test suite; validation is a firmware build plus on-device check.

## Project layout
- `main/main.c` — `app_main`: NVS init, LCD init, `esp_lvgl_port` display registration, BLE nav init, 1 Hz update task (`hud_task`).
- `main/lcd_st77916.c/.h` — TCA9554 IO-expander init/reset (I2C), QSPI bus + ST77916 panel init. Returns panel IO/panel handles to LVGL port.
- `main/esp_lcd_st77916.c/.h` — esp_lcd panel driver for ST77916 (from Waveshare demo, Apache-2.0), with QSPI support.
- `main/lcd_st77916_init_cmds.inc` — vendor init sequence table used by `lcd_st77916.c`.
- `main/hud_ui.c/.h` — navigation screen only (disconnected state + nav state), Apple-style dark palette, 360x360 layout.
- `main/hud_state.c/.h` — BLE navigation data model and parsers (JSON + text bitmap packets).
- `main/ble_navi.c/.h` — NimBLE peripheral GATT server (service `0xFFE0`, JSON `0xFFE1`, text `0xFFE2`).
- `main/fonts/` — generated LVGL CJK fonts (`lv_font_hud_cjk_14/16`, large generated C files).
- `main/hud_config.h` — single source of truth for pins, panel geometry, timing, BLE UUIDs, and theme colors.
- `main/CMakeLists.txt` — registers app sources, drivers, BLE/state and fonts.
- `partitions.csv` — custom table: nvs + phy_init + 4M `factory` app.
- `sdkconfig.defaults` / `sdkconfig` — target, PSRAM/flash, partition, LVGL fonts, NimBLE, USB-Serial/JTAG console. `sdkconfig` is generated; prefer changing `sdkconfig.defaults` and rebuilding clean.
- `main/idf_component.yml` — dependencies: `lvgl/lvgl ^9`, `espressif/esp_lvgl_port ^2`.

## Hardware (Waveshare ESP32-S3-LCD-1.85, from `hud_config.h`)
- Board: ESP32-S3R8, 16MB flash, 8MB octal PSRAM, V1/V2/V2.1 share one firmware.
- Panel: ST77916 360x360, QSPI `SPI2_HOST` @ 80 MHz.
- QSPI pins: SCK=GPIO40, D0=GPIO46, D1=GPIO45, D2=GPIO42, D3=GPIO41, CS=GPIO21, TE=GPIO18 (unused).
- Panel reset: TCA9554 IO expander `EXIO2` over I2C (SCL=GPIO10, SDA=GPIO11, addr `0x20`); `LCD_PIN_RST` is `-1`.
- Backlight: GPIO5 (simple GPIO high).
- Console: primary USB-Serial/JTAG (USB Type-C); UART header is GPIO43/44.
- Behavior: single navigation screen; data comes from BLE (`NaviRelay-HUD`), refreshed every `HUD_UPDATE_PERIOD_MS` (1000 ms); stale data falls back to disconnected/idle UI.
- Theme colors are `HUD_COL_*` macros matching the original `st7789-hud-demo.html`.

## Code conventions
- C, ESP-IDF style; headers use `#pragma once` and `extern "C"` guards.
- Keep hardware/timing/theme constants in `hud_config.h`, not scattered in `.c` files.
- Any LVGL API call must run with the LVGL port locked (`lvgl_port_lock(0)` / `lvgl_port_unlock()`); `hud_ui_*` functions assume the caller holds the lock.
- UI task stack and priority are set in `main.c` (`xTaskCreate(hud_task, "hud", 4096, NULL, 4, NULL)`).
- UI strings are Chinese; custom fonts live in `main/fonts/` (declared with `LV_FONT_DECLARE`).
- No new comments unless required; match existing `TAG`-based `ESP_LOG*` logging.

## Gotchas
- Changing `sdkconfig.defaults`, `partitions.csv`, or target requires deleting `build/` (and `sdkconfig` if regenerating from defaults) before rebuilding.
- The ST77916 driver probes register `0x04` at 3 MHz first, then re-creates panel IO at 80 MHz; the vendor init sequence is only applied for the matching batch (`00 02 7F 7F`), otherwise the driver default sequence is used.
- Display color/orientation issues: tune `LCD_X_GAP`, `LCD_Y_GAP`, `LCD_INVERT_COLOR`, `LCD_SWAP_BYTES` in `hud_config.h`; `LCD_SWAP_BYTES` is passed to LVGL as `.swap_bytes`.
- `managed_components/`, `build/`, and `sdkconfig` are generated artifacts; exclude them from diffs/reviews.
- QSPI `max_transfer_sz` is `LCD_SPI_MAX_TRANSFER_SZ` (`LCD_H_RES * 40 * sizeof(uint16_t)`), matching the LVGL buffer height (`LCD_H_RES * 40`); adjust together if changing buffer height.
- `main/fonts/*.c` are multi-MB generated font bitmaps; avoid manual edits.
