# Winter Worlds

**Four snow globes on one tiny round screen. Shake it for a snowstorm and a New Year message.**

*A personal, non-commercial fan project by [alirahmaniq](https://alirahmaniq.github.io).*

![Platform](https://img.shields.io/badge/platform-ESP32--S3-blue)
![Framework](https://img.shields.io/badge/framework-Arduino-00979D)
![Display](https://img.shields.io/badge/display-1.75%E2%80%B3%20AMOLED%20466%C3%97466-black)
![Copyright](https://img.shields.io/badge/%C2%A9-all%20rights%20reserved-lightgrey)

<table align="center">
  <tr>
    <td align="center"><a href="https://alirahmaniq.github.io/assets/winter-worlds/demo.mp4"><img src="docs/demo.gif" alt="Winter Worlds, animated preview" width="300"></a></td>
    <td align="center"><a href="https://youtube.com/shorts/ZfuR6EhSKlw"><img src="docs/device.jpg" alt="Winter Worlds on the real device, watch on YouTube" width="190"></a></td>
  </tr>
  <tr>
    <td align="center"><sub>Animated preview · <a href="https://alirahmaniq.github.io/assets/winter-worlds/demo.mp4">MP4 with music</a></sub></td>
    <td align="center"><sub>On the real device · <a href="https://youtube.com/shorts/ZfuR6EhSKlw">watch on YouTube</a></sub></td>
  </tr>
</table>

<p align="center"><sub>The preview is made with the firmware's own drawing code. It is not a screen recording.</sub></p>

Winter Worlds is firmware for a palm-sized round AMOLED board. Each of its four winter scenes has an
animated character, falling snow, its own piece of classical music and its own New Year greeting. It
works offline: no app, no account, no internet.

> **The character artwork is not in this repository.** The videos show my own version, with characters
> from Disney's *Frozen* rendered from 3D models I am not entitled to pass on. A script draws simple
> snowmen instead, so you can build and run everything. See [Credits](#credits-and-references).

---

## What it does

| Scene | Music | Greeting | Effect |
|---|---|---|---|
| 1. Ice palace | Beethoven, *Für Elise* | Happy New Year / 2027 | handwriting and snow crystals |
| 2. Village | Johann Strauss II, *The Blue Danube* | Cheers to 2027 / Happy New Year | letters open from the center, fireworks |
| 3. Forest | Mozart, *Rondo alla Turca* | Hello 2027! / Happy New Year | bouncing letters, confetti |
| 4. Mountains | Beethoven, *Ode to Joy* | Peace and Joy / Happy New Year 2027 | golden sparkles, shooting stars |

- **Swipe** to change scenes, **tap** for an action, **double-tap** for a storm, **hold** for a special.
- **Shake** for a storm and a greeting. Shake again for the next greeting style.
- **Tap ♪** to stop or start a scene's music. The choice is remembered.
- Snow always falls down the screen, however you hold the device.

More in [HOW_TO_USE.md](HOW_TO_USE.md).

## The device

[Waveshare ESP32-S3-Touch-AMOLED-1.75C](https://www.waveshare.com/esp32-s3-touch-amoled-1.75c.htm)

| Part | Details |
|------|---------|
| Processor | ESP32-S3R8, dual-core up to 240 MHz, 8 MB PSRAM, 32 MB flash |
| Screen | 1.75″ round AMOLED, 466 × 466, CO5300 driver over QSPI |
| Touch | CST9217 |
| Motion | QMI8658 accelerometer, used for the shake |
| Audio | ES8311 codec and speaker |
| Power | AXP2101, battery connector, USB-C |

## Under the hood

- **Two cores, one pipeline.** One core draws the scene while the other unpacks the next character frame
  and sends the finished picture to the screen. This took the app from about 4-5 to usually 18-20 frames per
  second. Storms with a greeting can drop to about 13-16.
- **Characters from flash.** 1,760 JPEG frames with exact outlines are read one at a time from flash.
- **840 snowflakes**, each with its own depth and speed. A storm swirls them, then they settle in 6-8 seconds.
- **Shake detection.** Three jolts above 1.2 g within one second, so table knocks and lifting are ignored.
- **Music.** `tools/classics.cjs` plays the scores with synthesized piano, strings, horn and bells, then
  compresses nearly four minutes of music to 1.8 MB (IMA ADPCM, 16 kHz).

## Build and flash

You need the board, a USB-C cable, [arduino-cli](https://arduino.github.io/arduino-cli/),
[Node.js](https://nodejs.org), [ffmpeg](https://ffmpeg.org) and
[esptool](https://docs.espressif.com/projects/esptool/) 5.

1. Install the ESP32 Arduino core (built with 3.3.12):
   ```bash
   arduino-cli config add board_manager.additional_urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
   arduino-cli core update-index
   arduino-cli core install esp32:esp32
   ```
2. From Waveshare's [board repository](https://github.com/waveshareteam/ESP32-S3-Touch-AMOLED-1.75C)
   (`examples/arduino/libraries`), copy **GFX Library for Arduino**, **SensorLib**, **XPowersLib** and
   **Mylibrary** into your Arduino `libraries` folder.
3. Prepare the artwork, music and lettering:
   ```bash
   node tools/make_pack.cjs
   ```
4. Compile and upload the app (replace `COM4` with your port):
   ```bash
   arduino-cli compile -b esp32:esp32:esp32s3:CDCOnBoot=cdc,FlashSize=32M,PartitionScheme=app5M_fat24M_32MB,PSRAM=opi WinterWorlds
   arduino-cli upload -b esp32:esp32:esp32s3:CDCOnBoot=cdc,FlashSize=32M,PartitionScheme=app5M_fat24M_32MB,PSRAM=opi -p COM4 WinterWorlds
   ```
5. Write the character frames once. This replaces whatever is in the board's data partition:
   ```bash
   esptool --chip esp32s3 --port COM4 --baud 921600 write-flash 0x910000 pack/Globe.bin
   ```

The sketch with the snowmen compiles and runs in my PC preview. I have only run my own artwork on the real board.

**Without touching it:** open the serial monitor at 115200 baud and send `1`-`4` (scene), `k` (shake),
`s` (storm), `t` (tap), `l` (hold), `m` (music) or `h` (greeting).

## Use your own artwork

Put your files in `pack/`, then run `node tools/make_pack.cjs` again. It keeps files that already exist.

- `bg0.bin` to `bg3.bin`: 466 × 466 pixels, RGB565, little-endian.
- `Globe.bin`: all character frames, 320 for the first scene and 480 for each of the others, at 20 per second.
  - `WW20`, the file size, 8 unused bytes, then 1,761 offsets (32-bit).
  - Each frame: outline run count and JPEG size (16-bit each), the runs, a 432 × 384 JPEG, padding to 4 bytes.
  - Each run is `y << 18 | x << 9 | end`. Only pixels inside runs are drawn. A frame is at most 20,480 bytes.
- `node tools/validate.cjs` checks the file.

The lettering is in `pack/message0.raw` to `message3.raw`: 400 × 124 8-bit letters, then their shadow.

## Project layout

```
WinterWorlds/       the sketch
  WinterWorlds.ino  scenes, gestures, timing, screen pipeline
  weather.cpp       snow, lights, smoke and aurora
  greeting.cpp      the four greetings and their effects
  decoder.cpp       unpacks character frames on the second core
  audio.cpp         music player (adpcm.h: decompression)
  ui.cpp, shake.h   page dots and music note, shake detection
  es8311.*          codec driver (Espressif, Apache-2.0)
pack/               music and lettering; your artwork goes here
tools/              artwork, music and checking scripts
docs/               preview video and GIF
licenses/           font licences
```

## Credits and references

This is a non-commercial fan project. *Frozen* and its characters are © Disney. *Kingdom Hearts III* is by
Square Enix and Disney. The project is not affiliated with, sponsored by or endorsed by either company.

The videos show characters rendered from these 3D models. None of the models, textures or rendered frame
data is included here, and the licence named on a page may not cover the game's or Disney's own rights.

| Character | Model | Licence stated by the source |
|---|---|---|
| Elsa | From *Kingdom Hearts III*. I do not know who prepared the file. | none stated |
| Anna | [KH3 Anna (Frozen)](https://sketchfab.com/3d-models/kh3-anna-frozen-9590ef898b364f408da7182cb18a7cd8), uploaded by [Guilherme Navarro](https://sketchfab.com/guinavarro.al), who credits houstpen. From *Kingdom Hearts III*. | [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) |
| Olaf | [Frozen Olaf Rigged Model](https://www.deviantart.com/939163156/art/3D-Model-Frozen-Olaf-Rigged-Model-Download-856941377) by GD Studio (2020) | [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/) |
| Kristoff | [Kristoff](https://sketchfab.com/3d-models/kristoff-124daff90e8e4440b0426ecc1a4e07ad), uploaded by [The Evening Star (dokidisneydangan)](https://sketchfab.com/dokidisneydangan). From *Kingdom Hearts*. | [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) |

I posed, animated and rendered the models for a small round screen. The Olaf animation in the videos is an
adaptation of GD Studio's model and is shared under CC BY-SA 4.0.

- **Music:** the compositions are in the public domain. The shortened arrangements and recordings were made for this project.
- **Fonts:** Sacramento and Lora, SIL Open Font License 1.1 (see `licenses/`).
- **ES8311 driver:** © Espressif Systems, Apache-2.0, via Waveshare's examples.
- **Libraries used at build time:** GFX Library for Arduino (BSD), SensorLib and XPowersLib (MIT), Waveshare board files (Apache-2.0).

If you own rights in something shown here and would like it changed or removed, please open an issue.

## If you use this project

Please refer to it. If you use Winter Worlds, show it, or build on its code or ideas, name the project and its author
and link back to it, for example:

> Winter Worlds by alirahmaniq, https://github.com/alirahmaniq/winter-worlds

The terms under [Copyright](#copyright) apply as well. Winter Worlds is also one of the six apps in
[Pocket Orbit](https://github.com/alirahmaniq/pocket-orbit).

## Copyright

© 2026 alirahmaniq. All rights reserved for the code, music arrangements, stand-in artwork and design, except
the third-party material listed above.

You're welcome to look at this project, learn from it and try it on your own device for personal use. For
anything else, please [get in touch](https://alirahmaniq.github.io) first. See [LICENSE](LICENSE).

---

Made with care by [alirahmaniq](https://alirahmaniq.github.io). See also
[Hello, shake me](https://github.com/alirahmaniq/hello-shake-me).
