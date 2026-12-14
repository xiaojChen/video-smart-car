# 免编译烧录 / Flashing without compiling

固件版本 / Firmware version: `2026.12.13`

## ESP32-S3-CAM

**方法一：网页一键烧录（推荐）**：用电脑上的 Chrome / Edge 打开 https://xiaojchen.github.io/video-smart-car/flasher/ ，选板子、点按钮即可。
**Method 1 – web flasher (recommended)**: open https://xiaojchen.github.io/video-smart-car/flasher/ in Chrome or Edge on a computer, choose the board and click the button.

**方法二：esptool 命令行**（Arduino 的 esp32 支持包里自带 esptool）：
**Method 2 – esptool**:

```
esptool --chip esp32s3 --port COM5 --baud 921600 write_flash 0x0 esp32s3cam_car.merged.bin
```

把 `COM5` 换成你的端口（macOS 是 `/dev/cu.usbmodem…`）。烧录前关小车 POWER、拔下 S3-CAM 的 4 芯线。
Replace `COM5` with your port (`/dev/cu.usbmodem…` on macOS). Turn POWER off and unplug the S3-CAM's 4-wire cable first.

## UNO

`car_main.hex` 可以用 avrdude 烧（先拔掉扩展板上的 D0、D1 跳帽）：
Flash `car_main.hex` with avrdude (remove the D0 and D1 jumpers on the shield first):

```
avrdude -p atmega328p -c arduino -P COM4 -b 115200 -U flash:w:car_main.hex:i
```

更简单：网页烧录页里选"Arduino UNO"，点"烧录 UNO"（同样要先拔 D0、D1 跳帽）。`car_test.hex` 是硬件自检程序，用完要再烧回 `car_main.hex`。
Easier: on the web flasher choose "Arduino UNO" and click "Flash UNO" (remove the D0/D1 jumpers first). `car_test.hex` is the hardware self-test; flash `car_main.hex` again afterwards.
