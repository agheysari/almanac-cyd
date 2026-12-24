---
status: accepted
date: 2026-12-24
decision-makers: [project owner]
---

# Brightness from the board's light sensor

## Context and Problem Statement

The board has a light-dependent resistor on GPIO34. It is known as unreliable: the resistors next to it are large, so the reading soon comes to its end as the room gets lighter.

## Measurements

On an ST7789 board, in a very dim room, with the screen at different brightness (0 to 255):

| Screen | 5 | 60 | 130 | 255 |
|---|---|---|---|---|
| Reading | 1241 mV | 1152 mV | 1041 mV | 869 mV |
| As conductance | 0.66 µS | 0.86 µS | 1.17 µS | 1.80 µS |

The screen's own light changes the reading a lot. As conductance it is a straight line, about 0.005 µS per step, and nearly the same for a dark and a light theme.

## Considered Options

1. Subtract the screen's own light, and tell only dark from lit.
2. Use the reading as it is. The screen would react to itself.
3. Leave it out.

## Decision Outcome

Chosen option: **1**, off by default. `roomLight()` turns the reading into 0 (dark, 0.3 µS) to 1 (lit, 10 µS) on a logarithmic scale. `roomBrightness()` moves slowly between two settings and ignores small changes. Night hours and ringing go first.

### Consequences

* Good: it can't swing up and down, also on boards that see more or less of their own light.
* Bad: a lit room and a sunny one look the same. The settings page says so, and shows what the sensor says now.

### Confirmation

`sim_light` runs it with the screen's light falling on a pretended sensor, in seven rooms and with four strengths of that light. `/api/status` has `light` (mV) and `room` (%).
