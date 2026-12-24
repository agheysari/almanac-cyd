---
status: accepted
date: 2026-12-24
decision-makers: [project owner]
---

# Releases and the installer page come from one workflow

## Context and Problem Statement

Without ready-made files, everybody has to install PlatformIO and build Almanac to try it.

## Considered Options

1. A GitHub workflow, started by hand, that builds, tests, makes the release and publishes the installer page.
2. The same, started by a tag.
3. Build on the owner's PC and upload by hand.

## Decision Outcome

Chosen option: **1**. GitHub Pages accepts only the default branch unless told otherwise, so a run for a tag would be refused. Files built on GitHub come from the public source and nothing else.

* The version is the one in `src/model.h`, the text its part of `CHANGELOG.md`. A version that is already out stops the run.
* `tools/release.py` collects the files, on a PC too. `dist/` is not in the repository.
* The installer is ESP Web Tools at a fixed version. It gets four separate parts, not one merged file: a merged one also covers 0x9000, where the settings and the Wi-Fi are.
* The boot loader is taken out of esptool's merged image, because esptool sets the flash speed and size in it.

### Confirmation

`tools/release.py`, then open `dist/site` through a local web server. The workflow runs the simulator before anything is published.
