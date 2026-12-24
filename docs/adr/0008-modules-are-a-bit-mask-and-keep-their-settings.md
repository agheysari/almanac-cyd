---
status: accepted
date: 2026-12-23
decision-makers: [project owner]
---

# Modules are a bit mask, and keep their settings when off

## Context and Problem Statement

The owner wants to switch weather, sun and moon, timer, alarms, calendar and markets on and off one by one.

## Considered Options

1. One bit mask, `modules`, checked where screens are drawn, data is fetched and alarms are watched.
2. Build flags that leave the code out.
3. Only hide the icons.

## Decision Outcome

Chosen option: **1**. Build flags need a new installation for every change, and a hidden alarm that still rings would be a surprise.

* A screen uses the bit of its `ScreenId`; the calendar has the next one. Home is always on.
* Off means off: nothing is fetched, no alarm rings, a running timer or a snooze ends. The module's settings stay stored.
* Switched on again, alarms start from the next planned time. Nothing is made up for.
* `checkModules()` in ui.cpp runs before everything else in the loop, so a module can be switched off while it is on show or ringing.
* The cards on Home share the width: three, two wider ones, or one in the middle.

### Consequences

* Good: settings from older versions have no `modules` key and get everything.
* Bad: a new screen needs a check in more places. `Settings::has()` and `screens()` keep them short.

### Confirmation

The simulator draws Home with every set of cards and switches modules off while they ring, run or are open (`sim_modules`, `sim_off`).
