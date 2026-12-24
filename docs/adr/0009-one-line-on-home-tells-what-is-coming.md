---
status: accepted
date: 2026-12-24
decision-makers: [project owner]
---

# One line on Home tells what is coming

## Context and Problem Statement

Home should warn of rain, tell about price alerts and announce dates. It is full: clock, timer bar, three cards.

## Considered Options

1. One line above the cards, there only when it has something to say. Several notes take turns.
2. A card of its own.
3. A message over the whole screen, like an alarm.

## Decision Outcome

Chosen option: **1**. A card would be empty most days, and none of this is worth an interruption.

* `notesUpdate()` makes the list once per frame, before drawing. Every note can be tapped and leads to its screen.
* The clock moves up by 8 pixels. With a timer's bar as well, the cards move down by 4.
* Rain: Open-Meteo's chance belongs to the hour **before** its time, so 70% at 16:00 is "Rain at 15:00". It looks 12 hours ahead, so no time is ambiguous, and says nothing while it is already wet.
* A price goes off once and is then removed from the settings, like an alarm without days. So a restart can't repeat it, and a price that hovers around the limit can't either.
* A daily move counts only once the day's first trades are in the data. Before that, the service still reports yesterday's. It comes once per trading day, unless a larger move is set.
* A price note stays until it is tapped. The sound obeys the night hours.
* Weekly and two-weekly dates are announced from the day before at the earliest, or they would be there all the time.

### Consequences

* Good: Home looks as before on a day with nothing to tell.
* Bad: which moves were already told is not stored. After a restart, today's can come once more.

### Confirmation

`sim_notes` and `sim_prices` in the simulator.
