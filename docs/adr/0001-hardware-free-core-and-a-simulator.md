---
status: accepted
date: 2026-12-23
decision-makers: [project owner]
---

# Screens and rules know no hardware, and are tested in a simulator

## Context and Problem Statement

Most of the firmware is drawing and rules: alarms across clock changes, moon phases, parsing answers, what a tap does. On a board these are slow to check, and some cases (a clock change, a polar winter) can't be waited for. The PC used for building has no C++ compiler of its own.

## Considered Options

1. Files without Arduino headers for everything that isn't the board, run on the PC.
2. Test on the board only, through the settings page.
3. A ready-made ESP32 emulator.

## Decision Outcome

Chosen option: **1**.

* `model`, `astro`, `feeds`, `config`, `gfx`, `fonts` and `screens` include no Arduino header. `ui.cpp` uses a few calls, which `tools/sim/stub` replaces.
* `tools/sim/run.mjs` compiles them with the ESP32 compiler that PlatformIO already installed, and `xtensa.mjs` runs the result: the same machine code as on the board.
* It writes a picture of every screen, and checks that no two touch zones overlap or are too small.

### Consequences

* Good: thousands of checks and all pictures in under 10 seconds, with nothing more to install than Node.js.
* Bad: the interpreter knows only the instructions this code uses. New code can need another one; it stops with the address.
* Bad: Wi-Fi, the display chip, touch and sound are not covered.

### Confirmation

`node tools/sim/run.mjs` ends with "all N checks passed".
