# Almanac CYD

A desk clock with weather, sun and moon, world clock, timer, stopwatch, alarms and markets for the ESP32-2432S028R ("Cheap Yellow Display"). README.md describes the screens and settings. Decisions are in [docs/adr](docs/adr/README.md): read the index before you change drawing, alarms, the feeds or start-up.

## Build, test, flash

```
python -m platformio run -e cyd
node tools/sim/run.mjs <folder for pictures>
```

- `pio` is not on PATH here; use `python -m platformio`. Set `PLATFORMIO_WORKSPACE_DIR` to a short folder with no spaces, for both commands.
- **Run the simulator after every change** to anything it covers, and look at the pictures (`sheet0.png` and on show twelve screens each).
- Over Wi-Fi: `curl -H "Expect:" -F "firmware=@<workspace>/build/cyd/firmware.bin" http://almanac.local/update`. The new version is on trial for about a minute: `update` in `/api/status` goes from `checking` to `ok`. Until then uploads are refused.
- An upload restarts the board and ends a running timer or stopwatch: look for `timer` and `stopwatch` in `/api/status` first.
- The owner's board is shared with SkyRadar. Ask before replacing what runs on it.
- `src/web_page.h` is made from `web/index.html` at build time. Never edit it.
- **Release:** raise `FW_VERSION`, add its part to `CHANGELOG.md`, push, then `gh workflow run release.yml` (ADR-0011). Only when the owner asks: it is public at once.

## The device

- `GET /api/screen` is a picture of the display with the Wi-Fi name and address hidden. `POST /api/action?do=tap&x=&y=` taps the screen.
- Restore any setting you change for a test. Never call `do=factory` or `do=wifireset` on the owner's device without asking: they wipe settings.

## Conventions

- **The page and firmware go together.** A new setting needs: a field in `Settings` (model.h), a default, JSON read and write with range checks (config.cpp), a control in `web/index.html` (`fill()` and `changes()`), the simulator's round-trip test, and a README line.
- **Themes are mirrored:** `THEMES` in screens.cpp and in index.html, same order, same colours.
- **Modules can be off.** Check `Settings::has()` before anything draws, fetches or rings for one (ADR-0008). The bar is full with eight icons (ADR-0012).
- **`drawFrame()` changes nothing.** It runs once per strip.
- **No flashing or moving large areas.** The panel can't be synchronised, so they tear at a slant. Use the backlight (`lights()` in ui.cpp).
- **Buttons are drawn and registered together** with `zone()`: at least 40×28 pixels, no overlap. The simulator checks this.
- **Secrets are write-only.** `GET /api/config` returns only `webPassSet`.
- **Check the page in a browser** with `tools/mock_device.mjs`, at desktop and 375 px widths, before flashing.
- **Describe a design before building it**, then build without waiting unless the owner asks to wait.
- Plain wording in the README and on the settings page. README pictures come from the simulator, never from the owner's location.
