---
status: accepted
date: 2026-12-23
decision-makers: [project owner]
---

# Sun and moon are computed on the device

## Context and Problem Statement

The Sky screen needs the sun's path through the day, twilight, and the moon's phase and next dates. The weather answer has only sunrise and sunset.

## Considered Options

1. Compute them from date and location.
2. Ask a web service.

## Decision Outcome

Chosen option: **1**.

* `astro.cpp` uses the short formulas from Meeus, *Astronomical Algorithms*.
* Results are kept until the day or the location changes.

### Consequences

* Good: works offline, for any place, also where the sun doesn't rise or set.
* Neutral: sunrise is good to about a minute; hills and weather matter more.

### Confirmation

The simulator compares moon phases with published times (15 minutes) and sunrise with Open-Meteo (90 seconds).
