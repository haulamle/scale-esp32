# QCM local RGB driver patch

Upstream: Espressif ESP-IDF commit `9bb7aa84`, used by Arduino ESP32 **3.3.5** (`idf-release_v5.5-9bb7aa84-v2`, ESP32-S3, IDF 5.5.1).

Files `esp_lcd_panel_rgb.c`, `esp_lcd_common.h`, `rgb_lcd_rotation_sw.h` originate from `components/esp_lcd/` in that commit. Original copyright/SPDX notices are retained; see LICENSE (Apache-2.0).

Source: https://github.com/espressif/esp-idf/tree/9bb7aa84/components/esp_lcd

Local changes in the C source:

1. Allocate a separate restart DMA link for every framebuffer in direct EDMA mode. Each link skips the same ESP32-S3 FIFO prefix and continues at node 1 of its own framebuffer. Select the link using `cur_fb_index` at VSYNC. Bounce mode retains link 0. Free all allocated restart links during cleanup, including partial initialization failures.
2. Publish `cur_fb_index` only after cache writeback. With CONFIG_LCD_RGB_RESTART_IN_VSYNC, an interrupt during writeback must keep scanning the previous complete buffer.
3. Reject targets/IDF versions outside the audited configuration, and export `qcm_rgb_driver_revision`. Board initialization references this marker so the local translation unit is required at link time.

The sketch provides the RGB symbols before the stock archive; the original RGB object must not be linked. Check the build map for `sketch/src/board/idf_rgb/esp_lcd_panel_rgb.c.o` and absence of `libesp_lcd.a(esp_lcd_panel_rgb.c.obj)`.

No installed SDK archive or sdkconfig is modified. Keep direct double buffering, full-frame cache range, two fresh VSYNC waits, 12 MHz PCLK, bounce=0 and existing pin routing. On an Arduino/IDF upgrade, re-audit this patch against the new source rather than bypassing the guard.

Regression tests: `tools/TestRgbDriver.ps1` extracts the actual allocation/restart/draw functions from this source and compiles them with simulated DMA/cache/IRQ. `-Upstream` uses the unmodified function excerpts in tests/fixtures/idf_rgb_9bb7aa84.c and requires the original wrong-buffer failure to reproduce. These tests verify software ownership and ordering; they do not model electrical timing, PSRAM bandwidth or the physical panel.