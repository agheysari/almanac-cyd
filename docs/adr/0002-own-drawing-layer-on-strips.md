---
status: accepted
date: 2026-12-23
decision-makers: [project owner]
---

# Own drawing layer with smooth shapes, on strips sent by DMA

## Context and Problem Statement

A full 320×240 16-bit frame needs 150 KB, too much next to Wi-Fi and TLS. The library's fonts and shapes have hard edges, which shows on large digits, a moon and small icons.

## Considered Options

1. Own small drawing layer (`Canvas`) into 30-row strips; TFT_eSPI only starts the panel and sends pixels.
2. TFT_eSPI sprites and its smooth fonts.
3. LVGL.

## Decision Outcome

Chosen option: **1**.

* `drawFrame()` is called once per strip and draws the whole screen; `Canvas` leaves out what is outside the strip.
* Two strip buffers: one is drawn while DMA sends the other.
* Shapes and fonts have smooth edges. Icons, the sun and the moon are shapes, not pictures, so they follow the theme.

### Consequences

* Good: no flicker, 38 KB for buffers, and the code runs in the simulator (ADR-0001).
* Bad: `drawFrame()` must not change anything, because it runs eight times per picture.
* Neutral: the screen is drawn once a second, and eight times a second while something rings or the Timer screen shows a running timer.
* Bad: the panel gives no signal when it starts a new picture, so a sudden change of a large area shows a slanted edge. Large effects use the backlight instead, like the pulse when a timer ends.

### Confirmation

The simulator compares a picture drawn in strips with one drawn whole. `frameMs` in `/api/status` on the board.
