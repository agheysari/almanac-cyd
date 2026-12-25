# Almanac: a smart desk clock for the Cheap Yellow Display

**A desk clock that also knows the weather, the sun and moon, your alarms and the markets.** Almanac is firmware for the ESP32-2432S028R ("Cheap Yellow Display", 2.8" 320×240 touch screen). It needs Wi-Fi, but no account and no API key.

**[Install it from your browser](https://agheysari.github.io/almanac-cyd/)** with a USB cable. Nothing to build.

<p align="center">
  <img src="docs/images/home.png" width="48%" alt="Home screen: a large clock with a rain warning, and weather, sunrise and a share price below">
  <img src="docs/images/weather.png" width="48%" alt="Weather screen: now, the next 24 hours and five days">
</p>

- **Clock** with the next alarm, the weather, the next sunrise or sunset, and your watchlist in turn. It can beep on the hour.
- **What is coming:** a line on Home warns of rain or snow, counts down to birthdays and holidays, and tells when a price is reached.
- **Weather** for the next 24 hours and five days.
- **Sun and moon:** where the sun is now, sunrise, sunset, twilight, and the moon as it looks tonight.
- **World clock** with up to six cities.
- **Timer** with quick buttons or any time you set, a **stopwatch** with laps, and **five alarms** with weekdays, snooze and a rising sound.
- **Calendar** to look up any month.
- **Markets:** up to eight shares, funds, indexes, currencies or coins, each with a chart of the day.
- **Only what you want:** each of these can be switched off.
- **Six colour themes**, and a dim red clock at night.
- **Settings page** on your phone or PC, with a live picture of the screen.
- **Updates over Wi-Fi.** If a new version doesn't work, the old one comes back by itself.

The pictures were made by the simulator (see [For developers](#for-developers)) with recorded New York data.

**Contents:** [Screens](#screens) · [Modules](#modules) · [Themes](#themes) · [What you need](#what-you-need) · [Install](#install) · [Settings page](#settings-page) · [Data sources](#data-sources) · [Updating](#updating) · [Troubleshooting](#troubleshooting) · [For developers](#for-developers)

## Screens

Tap an icon at the bottom to change screen, or press the board's **BOOT** button for the next one. You can change the order of the icons; Home is always first. Away from Home, the time takes the place of the Home icon; tapping it goes Home. Hold **+**, **−** or an arrow to go faster.

### Home

<img src="docs/images/home.png" width="420" align="right" alt="Home: large clock with seconds, weather, sunrise and a share price">

A large clock with three tiles below. You choose what each one shows: the weather, the next sunrise or sunset, your watchlist, a city of the world clock, or nothing. The watchlist and the cities take turns. The next alarm is at the top. Tap a tile to open its screen, the **date** for the calendar, or the icon at the top right for the settings.

While a timer runs, a bar under the clock shows how much is left. It turns grey when the timer is paused.

When there is something to tell, there is a line above the tiles. Several take turns. Tap it to open the screen it belongs to.

- **Rain, snow or a thunderstorm** in the next 12 hours, with its chance. You choose from which chance.
- **Price alerts:** a symbol is above or below a price you set, or has moved by some percent today. Two soft notes play, except in the night hours, and the line stays until you tap it. A price goes off once; a move comes at most once a day.
- **Dates:** "3 days to Mum's birthday". Weekly ones, like bin days, are shown from the day before.

<br clear="right">

| World clock on a tile | Two tiles |
|:---:|:---:|
| <img src="docs/images/tile-world.png" width="400" alt="Home with the tiles Weather, World clock and Markets"> | <img src="docs/images/tile-two.png" width="400" alt="Home with two wider tiles: World clock, and sun and moon"> |
| **A price alert** | **A date** |
| <img src="docs/images/note-price.png" width="400" alt="Home with the line: SPY above 750.00"> | <img src="docs/images/note-date.png" width="400" alt="Home with the line: 3 days to Mum's birthday"> |

### Weather

<img src="docs/images/weather.png" width="420" align="right" alt="Weather now, the next 24 hours and five days">

The weather now, the temperature and chance of rain for the next 24 hours, and five days ahead. In °C or °F, with wind in km/h, mph, kt or m/s.

<br clear="right">

### Sun and moon

<img src="docs/images/sky.png" width="420" align="right" alt="The sun's path today, and the moon">

Where the sun is now, sunrise, sunset and twilight, and the moon as it looks tonight with the next full and new moon. All of it is worked out on the device from your location.

<br clear="right">

### Calendar

<img src="docs/images/calendar.png" width="420" align="right" alt="A month with dots at some days, the name of the chosen one at the top, and arrows to change the month">

Tap the date on Home. The arrows change the month, and tapping the month's name comes back to this one. Your birthdays, holidays and bin days have a dot: tap one to see its name. Tap any other day to close the calendar.

<br clear="right">

### World clock

<img src="docs/images/world.png" width="420" align="right" alt="New York, London and Tokyo, each with its time, the day and the difference in hours">

Up to six cities, which you choose on the settings page. Each has its time, how far it is ahead or behind, and the day if it is another one there. The sun or moon next to it shows whether it is between 6:00 and 18:00 there. Changes to and from summer time are automatic.

<br clear="right">

### Timer

<img src="docs/images/timer.png" width="420" align="right" alt="Timer with four time buttons">

Pick one of four times (you can choose them), or tap the time to set hours, minutes and seconds with arrows, up to 23:59:59. That also works while the timer runs.

When the time is up, the screen turns to the theme's bright colour and pulses, with sound and the light on the back, and counts how long ago that was. If nobody stops it, a note stays on Home. A running timer is lost if the power is cut.

<br clear="right">

| Setting the time by hand | Time's up |
|:---:|:---:|
| <img src="docs/images/timer-manual.png" width="400" alt="Up and down arrows for hours, minutes and seconds"> | <img src="docs/images/ring-timer.png" width="400" alt="Time's up in large letters on a bright background, with the time since it ended"> |
| **Timer running** | **Home while it runs** |
| <img src="docs/images/timer-run.png" width="400" alt="Timer running with 7:40 left"> | <img src="docs/images/home-timer.png" width="400" alt="Home with a bar under the clock showing how much of the timer is left"> |

### Stopwatch

<img src="docs/images/stopwatch.png" width="420" align="right" alt="Stopwatch at 4:07.6 with the last three laps, and the buttons Lap and Stop">

It counts in tenths of a second, for up to 100 hours. **Lap** notes the time of a lap and the total; the list shows three at a time and holds 99. It runs on when you go to another screen: its time is then at the top of Home, unless a timer is running too. The time is lost if the power is cut.

<br clear="right">

### Alarms

<img src="docs/images/alarms.png" width="420" align="right" alt="List of three alarms with switches">

Up to five, each with its own weekdays and name. An alarm with no days rings once and then switches off. While one rings, tap **Snooze** or **Stop**; the BOOT button snoozes too.

If nobody stops an alarm, it goes quiet after 10 minutes (you can change this) and Home says which one you missed. Alarms need no internet once the clock has been set, and they survive a power cut.

<br clear="right">

| Setting an alarm | Ringing |
|:---:|:---:|
| <img src="docs/images/alarm-edit.png" width="400" alt="Large plus and minus buttons for hour and minute, and a button for each weekday"> | <img src="docs/images/ring-alarm.png" width="400" alt="Alarm with Snooze and Stop buttons"> |

### Markets

<img src="docs/images/markets.png" width="420" align="right" alt="Four symbols with small charts, prices and changes">

Up to eight shares, funds, indexes, currencies or coins. Tap one for a larger chart with the day's and the year's range. Charts cover today's trading, and the dotted line is the last closing price.

<br clear="right">

| One symbol | Settings on the device |
|:---:|:---:|
| <img src="docs/images/quote.png" width="400" alt="Price, chart of the day, and the range of the day and year"> | <img src="docs/images/info.png" width="400" alt="Address of the settings page, brightness, Wi-Fi setup and touch calibration"> |

### Night

<img src="docs/images/night.png" width="420" align="right" alt="Red digits on black">

From 22:00 to 7:00, unless you change it, the screen dims. After 20 seconds only a red clock is left. The first touch wakes it.

<br clear="right">

## Modules

Weather, Sun and moon, World clock, Timer, Stopwatch, Alarms, Calendar and Markets can each be switched off on the settings page. A module that is off disappears from the bar and from Home, and stops working: alarms don't ring, a running timer or stopwatch ends, and no weather or prices are downloaded. Its settings are kept for when you switch it on again.

| Weather, Sun and moon only | Everything off |
|:---:|:---:|
| <img src="docs/images/modules-two.png" width="400" alt="Home with two wide cards and three icons"> | <img src="docs/images/modules-clock.png" width="400" alt="Home with only the date and the clock"> |

## Themes

| Dusk | Graphite | Tide |
|:---:|:---:|:---:|
| <img src="docs/images/home.png" width="260" alt="Dusk theme"> | <img src="docs/images/theme-graphite.png" width="260" alt="Graphite theme"> | <img src="docs/images/theme-tide.png" width="260" alt="Tide theme"> |
| **Plum** | **Forest** | **Paper** |
| <img src="docs/images/theme-plum.png" width="260" alt="Plum theme"> | <img src="docs/images/theme-forest.png" width="260" alt="Forest theme"> | <img src="docs/images/theme-paper.png" width="260" alt="Paper theme"> |

## What you need

- An **ESP32-2432S028R** board. These come with one of two display chips. Almanac was built and tested on a board with the **ST7789**. It also supports the **ILI9341**, but that hasn't been tried on a real board yet.
- A USB **data** cable, for the first install only.
- 2.4 GHz Wi-Fi. The board does not support 5 GHz.
- For sound: a small **8 Ω speaker** (about 1 W) on the 2-pin **SPEAK** connector. The board has none of its own. Without one, an alarm only lights up the screen and flashes the light on the back.

## Install

**From your browser:** open the [installer page](https://agheysari.github.io/almanac-cyd/) in Chrome, Edge or Firefox on a computer, connect the board over USB and follow the steps. Then go on with step 3 below.

**Or build it yourself:**

1. Install [Git](https://git-scm.com/downloads), which the build uses to fetch a library, and [PlatformIO](https://platformio.org/): the VS Code extension, or `pip install platformio`.
2. Download this project (**Code → Download ZIP** at the top of the page, or `git clone`), connect the board over USB, and run this in the project folder:

   ```
   pio run -e cyd -t upload
   ```

   The firmware finds out which display chip you have.

3. The screen shows a Wi-Fi network called `Almanac-XXXX`. Join it on your phone and choose your home Wi-Fi in the page that opens.
4. Open `http://almanac.local` on a phone or PC. Set your **location**, check the **time zone** and save.

**If the board runs SkyRadar now** (my flight radar for the same board), no cable is needed: upload `almanac-….bin` from the [latest release](https://github.com/agheysari/almanac-cyd/releases/latest) on SkyRadar's settings page. Almanac takes over the Wi-Fi, location, time zone, touch calibration and display settings on its first start. SkyRadar's own settings stay on the board, so you can go back by uploading SkyRadar's `firmware.bin` on Almanac's settings page.

## Settings page

Open `http://almanac.local`, or the address behind the icon at the top right of Home. Changes work as soon as you save; only a new address needs a restart.

<p align="center"><img src="docs/images/settings.jpg" width="800" alt="Settings page: live picture of the screen, modules, dates and watchlist"></p>

<img src="docs/images/settings-phone.jpg" width="260" align="right" alt="Settings page on a phone">

- **Screen now:** a live picture. Tap it to press the same spot on the device.
- **Modules:** switch the parts you don't use off.
- **Order on the screen:** choose what each of the three tiles on Home shows, and drag the icons at the bottom into the order you like.
- **Alarms and sound:** time, days, name, snooze length, volume, a beep every hour (off, by day, or day and night), and sound tests.
- **Location:** search or coordinates, and the time zone.
- **Clock and weather:** 12 or 24 hours, seconds on Home, the time on every screen, °C or °F, wind in km/h, mph, kt or m/s, the rain warning, and the four timer buttons.
- **World clock:** up to six cities, their names and their order.
- **Dates:** up to 16, once or every week, two weeks, month or year, and how many days before Home shows them.
- **Markets:** the watchlist and its order, which symbols take turns on Home, and how often prices are updated, and price alerts. With none ticked, Home has no Markets tile.
- **Look:** theme, brightness, colour strength and warmth. The brightness can follow the light in the room, between a setting for a lit room and one for a dark room. The board's sensor is simple: it can't tell a lit room from a sunny one.
- **When nobody touches it:** stay, go to Home, or change screens in turn; night hours.
- **Device:** turn the screen 180°, invert colours, address, page password, touch calibration, restart, firmware update, and a **settings file** to save everything and load it back, or onto a second board. The file has your location in it, but not the password or the Wi-Fi.

<br clear="right">

<p align="center"><img src="docs/images/settings-more.jpg" width="800" alt="Settings page: location with a map, clock and weather, night hours, device settings and the settings file"></p>

The page has no password until you set one, so anyone on your Wi-Fi can change settings and upload firmware. It uses plain HTTP: use it only on a network you trust, and don't open it to the internet.

## Data sources

| What | From | How often |
|---|---|---|
| Weather | [Open-Meteo](https://open-meteo.com/), CC BY 4.0, free for non-commercial use | every 15 minutes |
| Prices | Yahoo Finance | every 2 minutes while a market on your list is open, else every 10 |
| Clock | NTP (pool.ntp.org, Google, Cloudflare) | at the start, then every hour |
| Place search and map (settings page) | [OpenStreetMap](https://www.openstreetmap.org/copyright) contributors | when you search |

- Yahoo has no official free service for this. It has worked for years, but could change or stop without notice. Prices can be delayed. Don't trade on them.
- Without Wi-Fi the clock runs on by itself. Only after a power cut does it need the internet to know the time again. The settings page says when it was last set.
- **What it sends:** your location, rounded to about 1 km, to Open-Meteo; your symbols to Yahoo; and a request for the time to the time servers. A module that is off sends nothing. The map on the settings page is loaded from OpenStreetMap by your browser and shows the coordinates you entered.
- The device doesn't check the security certificates of these servers. It sends them no passwords or keys.
- Symbols are the ones on [Yahoo Finance](https://finance.yahoo.com/lookup): `AAPL`, `VFV.TO` for Toronto, `^GSPC` for an index, `GC=F` for gold, `BTC-USD`, `CAD=X`.

## Updating

Download `almanac-….bin` from the [latest release](https://github.com/agheysari/almanac-cyd/releases/latest), or build with `pio run -e cyd` and take `.pio/build/cyd/firmware.bin`. Upload it under **Device** on the settings page. [CHANGELOG.md](CHANGELOG.md) says what is new.

New firmware runs on trial for about a minute. It is kept once the screen, Wi-Fi and settings page have all worked for 30 seconds. If it crashes, restarts, or isn't working within 5 minutes, the previous version starts again and the settings page says so. Keep the device powered during that minute: a power cut also counts as a failed start.

## Troubleshooting

| Problem | What to do |
|---|---|
| `pio` isn't recognised | Use `python -m platformio run -e cyd -t upload`. |
| No COM port on Windows | Install the **CH340 driver** (CH341SER from wch-ic.com), and check that the cable carries data. |
| "Filename too long" while building on Windows | Use a short build folder: `set PLATFORMIO_WORKSPACE_DIR=C:\pio-almanac`. |
| An alarm makes no sound | Is a speaker on the SPEAK connector? Then use **Test alarm sound** and check the volume. |
| Taps land in the wrong place | **Calibrate touch** on the settings page, then press the two crosses. |
| Colours look like a photo negative | Switch **Invert colours** on or off. |
| Colours look pale or bluish | Raise **Colour strength** or **Warmth**. 50 is the standard for your screen. |
| Colours look very faded, or red and blue are swapped | The display chip may not have been recognised. Use the ST7789 version at the end of the [installer page](https://agheysari.github.io/almanac-cyd/), or build with `-e cyd2usb`. |
| `almanac.local` doesn't open | Use the address behind the icon at the top right of Home. Some phones and networks don't support `.local` names. |
| A symbol says "no price" | Yahoo doesn't know it. Look it up on Yahoo Finance; many need an ending, like `.TO`. |
| It restarts by itself, or reacts without being touched | Open `/api/status`: `reset` says why it last started, and `lastTouches` lists the latest presses (seconds ago, x, y, length in ms). |
| The Wi-Fi has changed | Icon at the top right of Home → **Wi-Fi setup**. |

## For developers

```
src/model.*        settings, alarms, timer, stopwatch, time zones: plain rules, no hardware
src/astro.*        sun and moon
src/feeds.*        weather and price answers -> data
src/config.*       settings <-> JSON
src/gfx.*, fonts   drawing: smooth shapes and text on a strip of the screen
src/screens.*      all screens and what a tap does
src/ui.*           alarms ringing, timer, idle, night, light
src/net.*          background task that fetches
src/web.*          settings page and JSON API
src/panel, touch, sound, light, store, rollback   the board
web/index.html     settings page, built into the firmware
web/install.html   installer page
tools/sim/         runs the code above "the board" on a PC
tools/mock_device.mjs   a pretend device for working on the page
tools/release.py   files for a release and the installer page, see .github/workflows/release.yml
```

**Simulator.** No board is needed to check most changes. After one normal build, with [Node.js](https://nodejs.org/) 22 or later:

```
node tools/sim/run.mjs pictures
```

This compiles the real code with the ESP32 compiler, runs it in a small interpreter, checks the rules (alarms across clock changes, time zones, moon phases, sunrise, feeds, settings, what each tap does) and writes a picture of every screen. It does not cover Wi-Fi, the display chip, real touch or sound.

**Settings page.** `node tools/mock_device.mjs 8099 docs/images/home.png`, then open `http://localhost:8099`.

**JSON API:** `GET` and `POST /api/config`, `GET /api/status`, `GET /api/screen` (a picture of the display), `POST /api/action?do=tap&x=&y=|next|refresh|testsound|testbeep|calibrate|reboot|wifireset|factory`, `POST /update`.

Decisions are recorded in [docs/adr](docs/adr/README.md).

## Contact

Project page: [github.com/agheysari/almanac-cyd](https://github.com/agheysari/almanac-cyd). For problems and ideas, please [open an issue](https://github.com/agheysari/almanac-cyd/issues). For a problem, include your firmware version and the `panel` value from `/api/status`, but leave out your Wi-Fi name and IP address.

## Licence

MIT, see [LICENSE](LICENSE). The letters and digits in `src/fonts.cpp` are drawn from Source Han Sans © Adobe, under the [SIL Open Font License 1.1](docs/licences/source-han-sans-OFL-1.1.txt). The firmware contains Arduino-ESP32 (LGPL 2.1), TFT_eSPI (FreeBSD and MIT), XPT2046_Touchscreen, ArduinoJson and WiFiManager (MIT), all built from source as listed in `platformio.ini`. Weather and prices come from the providers above, under their own terms. Almanac is a hobby project: don't rely on it as your only alarm for something important, or on its prices for trading.
