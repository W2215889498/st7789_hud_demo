# AGENTS.md

ESP-IDF project: an LVGL HUD demo on an ESP32-S3 (N16R8) driving a 240x240 ST7789 panel over SPI.

## Environment
- ESP-IDF v6.0.3 at `C:\esp\v6.0.3\esp-idf` (see `.vscode/settings.json`).
- Default target: `esp32s3` (set in `sdkconfig.defaults`).
- Serial port used by the workspace: `COM9` (UART flash).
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
- `main/main.c` — `app_main`: LCD init, `esp_lvgl_port` display registration, button polling task (`hud_task`).
- `main/lcd_st7789.c/.h` — SPI bus + ST7789 panel init. Returns panel IO/panel handles to LVGL port.
- `main/hud_ui.c/.h` — all LVGL UI (4 screens: dashboard, navigation, media, incoming call) and mock data updates. Screen builders are `static`; public entry points `hud_ui_*`.
- `main/hud_config.h` — single source of truth for pins, panel geometry, timing, and theme colors.
- `main/CMakeLists.txt` — registers `main.c`, `lcd_st7789.c`, `hud_ui.c`.
- `partitions.csv` — custom table: nvs + phy_init + 4M `factory` app.
- `sdkconfig.defaults` / `sdkconfig` — target, PSRAM/flash, partition, LVGL fonts. `sdkconfig` is generated; prefer changing `sdkconfig.defaults` and rebuilding clean.
- `main/idf_component.yml` — dependencies: `lvgl/lvgl ^9`, `espressif/esp_lvgl_port ^2`.

## Hardware (from `hud_config.h` / `main.c`)
- Panel: ST7789 240x240, SPI2_HOST @ 24 MHz.
- Pins: SCLK=GPIO18, MOSI=GPIO17, MISO=GPIO16, CS=GPIO5, DC=GPIO6, RST=GPIO15, BL=-1 (unused).
- Buttons: GPIO1 = previous screen, GPIO2 = next screen, active low, internal pull-up, polled every `BTN_POLL_MS` (20 ms).
- Behavior: auto-advance screens every `HUD_AUTO_ADVANCE_MS` (8000 ms, 0 disables), mock data refresh every `HUD_UPDATE_PERIOD_MS` (1000 ms).
- Theme colors are `HUD_COL_*` macros matching the original `st7789-hud-demo.html`.

## Code conventions
- C, ESP-IDF style; headers use `#pragma once` and `extern "C"` guards.
- Keep hardware/timing/theme constants in `hud_config.h`, not scattered in `.c` files.
- Any LVGL API call must run with the LVGL port locked (`lvgl_port_lock(0)` / `lvgl_port_unlock()`); `hud_ui_*` functions assume the caller holds the lock.
- UI task stack and priority are set in `main.c` (`xTaskCreate(hud_task, "hud", 4096, NULL, 4, NULL)`); button polling is polling-based, not interrupt-based.
- UI strings are Chinese (fonts `CONFIG_LV_FONT_SOURCE_HAN_SANS_SC_*_CJK` are enabled in `sdkconfig.defaults`); add needed LVGL fonts there, not only in `sdkconfig`.
- No new comments unless required; match existing `TAG`-based `ESP_LOG*` logging.

## Gotchas
- Changing `sdkconfig.defaults`, `partitions.csv`, or target requires deleting `build/` (or `idf.py fullclean`) before rebuilding.
- Display color/shift issues: tune `LCD_X_GAP`, `LCD_Y_GAP`, `LCD_INVERT_COLOR`, `LCD_SWAP_BYTES` in `hud_config.h`; `LCD_SWAP_BYTES` is passed to LVGL as `.swap_bytes`.
- `managed_components/` and `build/` are generated artifacts; exclude them from diffs/reviews.
- LCD DMA buffer needs `max_transfer_sz` >= `LCD_H_RES * 40 * sizeof(uint16_t)` (LVGL buffer is `LCD_H_RES * 40`); adjust together if changing buffer height.
