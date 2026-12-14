# Video Smart Car: Zero to One

A beginner-friendly, picture-by-picture tutorial for a four-wheel video smart car built on an
**Arduino UNO** with a car shield and an **ESP32-S3-CAM** camera board.
No soldering or coding experience needed: in about 3 hours you go from a box of parts to driving
the car from your phone while watching its live camera.

**Start here → [Zero to One tutorial](tutorials/00-zero-to-one/zero-to-one.md)**
(printable version: [PDF](pdf/Video-Smart-Car-Zero-to-One.pdf))

![Car body map](tutorials/media/z/system.png)

## What the car can do

| Feature | Module |
|---|---|
| Live video on your phone, take photos | ESP32-S3-CAM + OV2640 camera |
| Drive from a phone browser, no app needed | ESP32-S3 WiFi hotspot + built-in web page |
| QR code to connect, battery and mode display | 1.28" round screen (GC9A01) |
| Four-wheel drive | 4 TT motors + 2 TB6612 drivers on the shield |
| Obstacle avoidance, hand following, radar sweep | HC-SR04 ultrasonic on an SG90 servo |
| Line following | 4-channel IR line sensor |
| Battery monitoring with low-voltage stop | 2 x 18650 Li-ion cells |

## Repository layout

| Folder | What's inside |
|---|---|
| `tutorials/00-zero-to-one/` | Main tutorial: features and modules, assembly, wiring, tool setup, flashing, first drive, FAQ, safety notes |
| `tutorials/unit4/` | Lesson 4.3: write your own line-following program (`tutorials/code/l4_3_line/`) |
| `tutorials/unit5/` | Lesson 5.2: phone control and first-person driving; lesson 5.3: connect through your home WiFi or a phone hotspot |
| `tutorials/media/` | Tutorial images |
| `pdf/` | Printable PDF of the main tutorial |
| `flasher/` | Web flasher page for the ESP32-S3-CAM and the UNO (works from GitHub Pages) |
| `release/` | Ready-made firmware files: S3-CAM merged .bin, UNO .hex |
| `firmware/car_main/` | Arduino UNO program (motors, servo, sensors, modes) |
| `firmware/esp32s3cam_car/` | ESP32-S3-CAM program (video, WiFi, control page, round screen) |

## Flashing in short

| | UNO | ESP32-S3-CAM |
|---|---|---|
| Sketch | `firmware/car_main/car_main.ino` | `firmware/esp32s3cam_car/esp32s3cam_car.ino` |
| Board | Arduino Uno | ESP32S3 Dev Module (esp32 core 3.3.x) |
| Before flashing | Remove the D0 and D1 jumpers on the shield | Unplug the 4-wire car cable |
| Settings | — | USB CDC On Boot: Enabled; Flash Size: 16MB; Partition: 16M Flash (3MB APP/9.9MB FATFS); PSRAM: OPI PSRAM; USB Mode: Hardware CDC and JTAG |
| Libraries | — | GFX Library for Arduino, U8g2 |

Full step-by-step instructions are in [Chapter 5](tutorials/00-zero-to-one/zero-to-one.md#ch5).

### No compiling: web flasher and ready-made files

- **Web flasher: [https://xiaojchen.github.io/video-smart-car/flasher/](https://xiaojchen.github.io/video-smart-car/flasher/)** — open it in Chrome or Edge on a computer, choose the board and click the button. Works for both the ESP32-S3-CAM (ESP Web Tools) and the Arduino UNO (built-in STK500 flasher). The page is served by GitHub Pages from the `flasher/` folder.
- `release/`: ready-made `esp32s3cam_car.merged.bin` (flash at 0x0), `car_main.hex` and the self-test `car_test.hex`, with command-line instructions in `release/FLASHING.md`.

## Notes

- The car's control web page and round screen show English or Chinese to match your phone (switch in Setup → EN / 中文).
- Spots marked "Photo to come" / "Screenshot to come" will be filled with real photos in later updates.
- Code comments in the main firmware are in Chinese; the lesson examples have English comments.

## License

[MIT](LICENSE) — free to use, modify and share, keeping the copyright notice.
