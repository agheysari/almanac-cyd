---
status: accepted
date: 2026-12-23
decision-makers: [project owner]
---

# Weather from Open-Meteo, prices from Yahoo's chart feed

## Context and Problem Statement

The device should work without accounts or keys. The watchlist has Canadian and US shares, gold and Bitcoin.

## Considered Options

1. Open-Meteo, and Yahoo's `v7/finance/spark`.
2. A price service with a free key (Finnhub, Twelve Data, Alpha Vantage).
3. OpenWeather, which needs a key.

## Decision Outcome

Chosen option: **1**.

* Yahoo's spark feed answers for all symbols in one request, with points for the chart and each market's opening hours. Free keys elsewhere don't cover Toronto, or allow too few requests.
* Requests use HTTP/1.0, so answers come unchunked and are read straight from the connection through a filter.
* One request at a time: two TLS connections don't fit in memory.
* With all markets closed, prices are fetched every 10 minutes.

### Consequences

* Good: no keys, and opening hours and holidays come from the exchange data.
* Bad: Yahoo's feed is unofficial and can change or stop. All of it is in `quotesUrl`, `quotesFilter` and `quotesParse`.
* Neutral: Open-Meteo is free for non-commercial use and asks for a credit, which is on the settings page.

### Confirmation

The simulator parses recorded answers (`tools/sim/fixtures`). `weather.status` and `quoteStatus` in `/api/status`.
