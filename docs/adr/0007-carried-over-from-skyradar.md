---
status: accepted
date: 2026-12-23
decision-makers: [project owner]
---

# Parts carried over from SkyRadar

## Context and Problem Statement

Almanac runs on the same board as the owner's SkyRadar project, which has already solved some of its problems.

## Considered Options

1. Take over the tested parts and keep the same habits.
2. Write everything again.

## Decision Outcome

Chosen option: **1**.

* Taken over: display chip detection and ST7789 set-up, colour sliders centred on a standard, trial period for new firmware, settings as one JSON text in NVS with write-only secrets, one HTML file as settings page, time zone rules written by the browser, and the pinned library versions.
* The reasons are in SkyRadar's ADRs 0001, 0002, 0004, 0008, 0011, 0014 and 0015.
* On its first start Almanac copies location, time zone, touch calibration and display settings from SkyRadar's storage, and leaves that storage as it is.

### Consequences

* Good: a board can go from one to the other over Wi-Fi and back.
* Bad: a fix in one project has to be copied to the other by hand.

### Confirmation

On the board: install over Wi-Fi from SkyRadar, check the settings, and go back.
