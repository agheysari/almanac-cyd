# Changes

## 1.8.0

The first version with ready-made files. Earlier ones had to be built.

**To install:** open the [installer page](https://agheysari.github.io/almanac-cyd/) in Chrome, Edge or Firefox on a computer, with the board on a USB cable.
**To update over Wi-Fi:** download `almanac-1.8.0.bin` below and upload it on the clock's settings page, under **Device**.

New since 1.7.0:

- **Rain warning** on Home, such as "Rain at 15:00, 70%", also for snow and storms. You choose from which chance.
- **Price alerts:** above or below a price, or a move in one day.
- **Dates:** birthdays, holidays and bin days get a dot in the calendar and are announced on Home.
- **Settings file:** save everything and load it back, or onto a second board.
- **Brightness that follows the light in the room**, if you switch it on.

Files:

- `almanac-1.8.0.bin`: update over Wi-Fi
- `almanac-1.8.0-usb.bin`: everything in one file, for `esptool write_flash 0x0`. It also erases the settings.
- The same with `-st7789`: only if the colours are very faded, or red and blue are swapped
