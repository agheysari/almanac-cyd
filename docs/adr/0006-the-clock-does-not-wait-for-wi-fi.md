---
status: accepted
date: 2026-12-23
decision-makers: [project owner]
---

# The clock does not wait for Wi-Fi

## Context and Problem Statement

An alarm clock has to keep working when the router is off. The usual WiFiManager start blocks until there is a connection, and opens a set-up network if there is none.

## Considered Options

1. Connect in the background; open the set-up network only at first start or when asked.
2. WiFiManager's `autoConnect`.

## Decision Outcome

Chosen option: **1**.

* With a saved Wi-Fi, the screens start at once and the connection is tried again every minute.
* Without one, the set-up network opens. **Wi-Fi setup** on the device opens it at any other time, for 5 minutes.

### Consequences

* Good: a router that is off doesn't stop alarms.
* Bad: after a power cut without Wi-Fi the time is unknown, because the board has no clock battery. Home says "Setting the clock".

### Confirmation

On the board: switch the router off, and check that the clock goes on and it reconnects afterwards.
