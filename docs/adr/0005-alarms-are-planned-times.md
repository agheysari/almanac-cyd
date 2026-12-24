---
status: accepted
date: 2026-12-23
decision-makers: [project owner]
---

# Alarms are planned times, not a comparison with the clock

## Context and Problem Statement

Comparing "is it 07:00 now?" every second misses an alarm when the loop is busy at that moment, or when the clock jumps, and rings twice when an hour repeats.

## Considered Options

1. Keep each alarm's next time and ring once it has passed.
2. Compare hour and minute with the clock.

## Decision Outcome

Chosen option: **1**.

* `AlarmWatch` keeps the next time of each alarm. It plans again when an alarm, the time zone or the clock changes.
* An alarm up to 5 minutes late still rings; a later one is skipped.
* An alarm in the hour that is skipped in spring still rings that night, once.
* After a restart, only alarms still to come are planned.

### Consequences

* Good: an alarm can't be lost to a slow web request.
* Bad: a restart at the very minute of an alarm misses it.

### Confirmation

The simulator runs alarms across both clock changes, clock jumps, restarts, snooze and missed alarms.
