---
status: accepted
date: 2026-12-25
decision-makers: [project owner]
---

# The world clock works out time zones itself, and new modules say they are new

## Context and Problem Statement

The C library knows one time zone at a time, the one of the clock. The world clock needs up to six more. Two new modules also have to fit into settings saved by older versions, in which each module is a bit (ADR-0008).

## Considered Options

For the zones:

1. Work out the offset from each city's POSIX rule in our own code.
2. Switch the C library's zone for each city and back.
3. Fetch offsets from a web service.

For the modules:

1. New numbers after the old ones, and a `modulesKnown` key next to `modules`.
2. Renumber the screens and convert old settings.

## Decision Outcome

Chosen for the zones: **1**. The zone belongs to the whole program: while it is switched, the web server or the fetch task could read a wrong time, and each switch leaks some memory in this C library. A service would be one more thing that can fail.

Chosen for the modules: **1**.

* `tzOffset()` in model.cpp reads rules with `M` dates only. The settings page makes them from the browser's zone data, and config.cpp refuses a rule it can't read, so a city is missing rather than wrong.
* The calendar keeps number 6 between the screens, although it has no icon. Loops over the bar use `BAR_ICONS` and `icon()`.
* `modulesKnown` has a bit for each module the sender knows. The others stay as they are. Settings without it come from version 1.8 or older. So an update or an old settings file doesn't switch off what is new.
* Icons missing from a saved order go to the end.
* `cardOrder` has a screen number for each tile on Home, or 0 for an empty one. It is taken as a whole or not at all, so every saved value from before is still right.

### Consequences

* Good: the rules are tested on a PC.
* Bad: when a country changes its rules, the city has to be picked again on the settings page, in a browser that knows about it. The same was already true for the clock's own zone.
* Bad: eight icons make the bar full, at the smallest width that is easy to hit (40 pixels). Another screen needs another way in.

### Confirmation

`sim_zones` compares the rules with the C library over four years, to the second around each change. `sim_cities` compares them with what a browser says for all of its zones (`fixtures/zones.json`). `sim_modules` reads settings from 1.8.
