# Alien Radar 24G

**A small radar for your desk**

**English** · [Español](README.es.md)

Point it at a door: it tells you when something moves on the other side, and how far away. It is a Freenove board with a screen plus a small 24 GHz radar module. Nothing to place on the other side.

![The radar in front of a closed door, reading 1.5 m, moving](docs/img/alien-radar-24g.jpg)

**Watch the video:** [how I built it and tested it](https://youtu.be/NaYDv_piKj8).

**Install it from the browser:** [adriancubasalvarez.github.io/alien-radar-24g](https://adriancubasalvarez.github.io/alien-radar-24g/) (Chrome or Edge on a computer).

**How does it work?** [The physics, in plain words](PHYSICS.md).

> **Status: built and working.** Tested with two indoor doors: one has a wooden frame with a plastic-like panel, the other is wood. Behind the wooden one, closed, it caught the three passes I timed, and over the whole test the tablet counted 6 of 7: too few to promise anything. With that door half-open, at an angle, it missed me for about 17 seconds. I have not tried plasterboard or brick yet. Metal stops it.

It is the step between [Fresnel Guard](https://github.com/adriancubasalvarez/fresnel-guard), which needs a board on each side, and the 360° radar I am planning.

## What you need

| Part | Notes |
|---|---|
| Freenove FNK0104, "2.8 Inch IPS Touch" version | The speaker and the 4-wire cable come in the kit |
| Hi-Link HLK-LD2410C | With the pins already soldered. The letter C matters. [Amazon US](https://link.amazon/B01Q9lWr2) (pack of 4, you only need one) · [Amazon Spain](https://link.amazon/B0f01hLg4) |
| USB-C data cable | |
| 3D-printed case | [Files, screws and tripod insert](carcasa_ld2410c/README.md) · [Print profile on MakerWorld](https://makerworld.com/en/models/3999253) |

The Amazon links are affiliate links. As an Amazon Associate I earn from qualifying purchases.

## Wiring

Unplug the USB cable first. Use the connector marked **UART**, not I2C: that one does not give the 5 V the radar needs.

![Wiring](docs/img/cables-en.svg)

## Optional: a small horn (still being tested)

It plugs over the radar to focus the waves. **It improves the response, not the range:** in a park, without it the radar followed me steadily to about 5 m; with it, up to 6 m, the limit of the module. One day, reading the screen, without checking that the sensitivity was the same. The legal limit for transmitted power is still to be checked: short tests only. [How to build it](https://adriancubasalvarez.github.io/alien-radar-24g/install/) · [Aluminum template](docs/plantilla/aluminum-template.pdf) · [Files](carcasa_ld2410c/README.md)

![The horn plugs over the radar](docs/img/esquema-bocina.jpg)

## Screens

| Classic | Alien |
|---|---|
| ![Classic look](docs/img/clasico-acerca-en.png) | ![Alien look](docs/img/alien-acerca-en.png) |

- **Tap the middle:** changes the look.
- **Stealth:** no sound and a dimmed screen.
- **Last movement:** when everything stops, it stays dim for a minute, with the distance and how long ago it was.
- **Settings:** language (English by default, or Spanish), sound, steady tone when very close, start alert, colour light, filter, brightness and the radar module's own Bluetooth.
- **See on phone:** the Freenove makes its own Wi-Fi, with a password. Scan the two codes to see the distance live, count passes, change the sensitivity and range, and download the data. Always off when it starts. Tested with an Android tablet.
- **Radar module Bluetooth:** it is separate from the Freenove and comes turned on. Anyone nearby with the manufacturer's app, HLKRadarTool ([Android](https://play.google.com/store/apps/details?id=com.hlk.hlkradartool) · [iPhone](https://apps.apple.com/app/hlkradartool/id1638651152)), can connect and change its settings. You do not need it: I recommend turning it off in Settings. I have not tried the app with this device.
- **Filter:** hides what keeps moving in the same spot, such as a fan.
- **Sensitivity and range:** Low, Normal or High, and 2, 3, 4 or 6 m. The module remembers them. Normal and 6 m are the factory values.
- **Last session and longest:** how long it stayed on. Handy to find out how long a power bank lasts.

## What it cannot do

It gives a distance: not a direction, not how many people, and not who. It only shows movement: if someone freezes, it goes quiet, so quiet does not mean nobody is there. A pet, a curtain or a fan can trigger it. If the waves bounce back, it can pick up your own movement. It is a notice, **not a security alarm**. Use it in your own home and tell the people you live with.

Its own Wi-Fi is off unless you turn it on. It never joins your network, and it records no sound or video.

## Build it with PlatformIO

    cd prototipo_24ghz
    pio run -e freenove -t upload    builds and uploads
    pio run -e pc -t exec            tests the radar reader on the computer
    pio run -e pc_pasillo -t exec    tests and draws the screens on the computer

The source code comments are in Spanish.

## Support the project

It is free. If you find it useful, you can [☕ buy me a coffee](https://buymeacoffee.com/adriancubas).

More projects on my YouTube channel: [@AdrianCubas1980](https://www.youtube.com/@AdrianCubas1980).

## Licenses

- **Code:** GPL-3.0, see [`LICENSE`](LICENSE).
- **Content** (texts, drawings, photos, sounds and case): CC BY-NC-SA 4.0, see [`LICENSE-CONTENIDO.md`](LICENSE-CONTENIDO.md).

Display library: [LovyanGFX](https://github.com/lovyan03/LovyanGFX). Installer: [ESP Web Tools](https://esphome.github.io/esp-web-tools/). ES8311 driver: Espressif (Apache-2.0).
