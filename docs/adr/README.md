# Architecture Decision Records

Decisions use the [MADR](https://adr.github.io/madr/) template, version 4, with the same conventions as SkyRadar.

* **Filename:** `NNNN-kebab-case-title.md`, numbered in sequence. A number is never reused.
* **Status:** `proposed` → `accepted` → `deprecated` or `superseded by ADR-NNNN`, or `rejected`.
* **Superseding:** add a new record and set the old one's status. Accepted records are not rewritten.
* **Confirmation:** every record says how the decision is checked.

## Index

| ADR | Title | Status |
|---|---|---|
| [0001](0001-hardware-free-core-and-a-simulator.md) | Screens and rules know no hardware, and are tested in a simulator | accepted |
| [0002](0002-own-drawing-layer-on-strips.md) | Own drawing layer with smooth shapes, on strips sent by DMA | accepted |
| [0003](0003-weather-from-open-meteo-prices-from-yahoo.md) | Weather from Open-Meteo, prices from Yahoo's chart feed | accepted |
| [0004](0004-sun-and-moon-are-computed-on-the-device.md) | Sun and moon are computed on the device | accepted |
| [0005](0005-alarms-are-planned-times.md) | Alarms are planned times, not a comparison with the clock | accepted |
| [0006](0006-the-clock-does-not-wait-for-wi-fi.md) | The clock does not wait for Wi-Fi | accepted |
| [0007](0007-carried-over-from-skyradar.md) | Parts carried over from SkyRadar | accepted |
| [0008](0008-modules-are-a-bit-mask-and-keep-their-settings.md) | Modules are a bit mask, and keep their settings when off | accepted |
| [0009](0009-one-line-on-home-tells-what-is-coming.md) | One line on Home tells what is coming | accepted |
| [0010](0010-brightness-from-the-boards-light-sensor.md) | Brightness from the board's light sensor | accepted |
| [0011](0011-releases-and-the-installer-come-from-one-workflow.md) | Releases and the installer page come from one workflow | accepted |
| [0012](0012-the-world-clock-works-out-time-zones-itself.md) | The world clock works out time zones itself, and new modules say they are new | accepted |
