# Video Smart Car: Zero to One

> This tutorial **assumes no experience at all**: you don't need to have soldered a board or written a line of code.
> Follow the pictures step by step. In about 3 hours you will be driving the car from your phone while watching its live camera, and the car will be able to avoid obstacles and follow your hand on its own.
> Every step is written as "**what to do → picture → checkpoint**". If a checkpoint fails, don't go on; jump to the [FAQ](#ch7) at the end.

![Learning path](../media/z/route.png)

| Chapter | What you do | What you'll have at the end |
|---|---|---|
| [Chapter 1](#ch1) | Meet the car: what it does and which module does it | You know what every part is for |
| [Chapter 2](#ch2) | Assemble the car | A fully built car |
| [Chapter 3](#ch3) | Wire it up | Every cable in the right port |
| [Chapter 4](#ch4) | Set up the flashing tools | Your computer recognizes both boards |
| [Chapter 5](#ch5) | Flash the car firmware | A QR code on the rear round screen |
| [Chapter 6](#ch6) | First drive | Live video on your phone, car on the move |
| [Chapter 7](#ch7) / [Chapter 8](#ch8) | FAQ and safety notes | You can troubleshoot on your own |

> About the pictures: images marked **🖼️ Illustration** are computer renders or drawings and may look slightly different from the real parts. Spots marked **📷 Photo to come** will be replaced with real photos later.
>
> Language: the control web page follows your phone's language (English, or Chinese if your phone is set to Chinese). To switch, open **Setup** and tap **EN / 中文** at the top. The round screen follows the page; its first QR-code page shows both languages.

---

<a id="ch1"></a>

## Chapter 1 — Meet the car: features and modules

### 1.1 The car's body map

The big picture first: the car has two "brains".

- **ESP32-S3-CAM** is the "eyes and wireless": it shoots video, runs WiFi and serves the control web page.
- **UNO + shield** is the "hands and feet": it drives the motors and servo and reads the sensors.

The two boards talk over a single 4-wire cable.

![Car body map](../media/z/system.png)

✅ **Checkpoint**: you can say which board a command from your phone passes through before it reaches the motors. (Answer: S3-CAM → 4-wire cable → UNO → motor drivers → motors.)

### 1.2 Features at a glance

| Feature | What you can do | Which module | Details |
|---|---|---|---|
| Live video | See what the car sees on your phone, take photos | ESP32-S3-CAM + OV2640 camera | [1.3](#s1-3) |
| Phone control | Drive with arrow keys in a browser, no app to install | ESP32-S3 WiFi | [1.4](#s1-4) |
| Rear status screen | Shows the connect QR code, battery and mode | 1.28" round color screen | [1.5](#s1-5) |
| Four-wheel drive | Forward, reverse, spin in place, turn while driving | 4 TT motors + 2 TB6612 driver chips | [1.6](#s1-6) |
| Avoid, follow, radar | Steers around obstacles; follows your palm; scans the area | HC-SR04 ultrasonic + SG90 servo | [1.7](#s1-7) |
| Line following | Follows a black line on the floor | 4-channel IR line sensor | [1.8](#s1-8) |
| Command center | Runs the commands, reads every sensor | Arduino UNO + car shield | [1.9](#s1-9) |
| Power | Plays for a long time per charge, warns when low | 2 × 18650 Li-ion cells | [1.10](#s1-10) |
| Horn (optional) | Beep at the press of a button | 3-pin active buzzer module | [1.9](#s1-9) |

---

<a id="s1-3"></a>

### 1.3 Video → the ESP32-S3-CAM camera board

**What it does**: streams the camera picture to your phone in real time. On the web page you can tap **Photo** to save a picture, **HD** to switch resolution, and Flip to turn the picture upside down (useful if the camera is mounted the other way up).

**How it works**:

- The back of the board carries an **ESP32-S3 module**, a chip that does both WiFi and Bluetooth and has 8 MB of extra memory (PSRAM), enough to hold video frames.
- The **OV2640** camera plugs into the socket on the front with a flexible ribbon cable. Each picture is compressed to JPEG and sent to your phone over WiFi, one after another; played in a row, they make video.

![ESP32-S3-CAM front](../media/z/s3cam-top-mark.png)

| # | Name | Purpose |
|---|---|---|
| 1 | Type-C port | Connects to the computer for flashing; can also power the board on its own |
| 2 | Camera ribbon socket | Takes the OV2640 camera, lens facing up (silkscreen CAMERA LENS UP) |
| 3 | RST button | Press once to restart the board |
| 4 | BOOT button | Used to enter flashing mode by hand if flashing fails (see [5.2](#s5-2)) |
| 5 | Car port (5V G TX RX) | 4-wire cable to the shield's ESP32 port |
| 6 | PWR LED | On whenever the board has power |
| 7 | User LED IO21 | Controlled by the Light button on the web page (this board has no high-power flash LED) |
| 8 | Screen header | On the back; the rear round screen plugs in here |
| 9 | Antenna socket (IPEX) | On the module on the back; the external WiFi antenna plugs in here. **The antenna is required**: this board's module has no antenna of its own, and without one the link drops and the video stutters |

![ESP32-S3-CAM back](../media/z/s3cam-bottom-mark.png)

> 📷 **Photo to come Z-01** | The real ESP32-S3-CAM, front and back, camera attached.

✅ **Checkpoint**: on the real board, find the RST and BOOT buttons and the Type-C port.

<a id="s1-4"></a>

### 1.4 Phone control → WiFi and the control page

**What it does**: open one web page in your phone's browser and drive. **No app to install**; iPhone and Android both work.

**How it works**:

- The ESP32-S3 creates its own WiFi hotspot named **UNO-CAR-xxxx** (xxxx differs from car to car). The default password is **12345678**.
- The ESP32-S3 also runs a small website. Once your phone joins the hotspot and opens the page, every arrow key you press is sent to the ESP32-S3, which forwards it to the UNO over the 4-wire cable.

The control page looks like this (phone held upright):

![Control page](../media/z/ui-portrait.png)

| # | Name | Purpose |
|---|---|---|
| 1 | Video box | Live picture; current mode at top left, distance ahead at top right |
| 2 | Arrow pad | Hold to drive, release to stop; while going forward, hold left/right to turn as you drive |
| 3 | **STOP** | Tap at any time and the car stops at once |
| 4 | Modes | Manual / Avoid / Line / Follow / Radar |
| 5 | Functions | Light, **Photo**, Setup (join WiFi, rename the car), Flip, **HD** |
| 6 | Speed | Start around 50% the first time |
| 7 | Radar map | Obstacles found by the ultrasonic sensor; green is far, orange is near |

Turn the phone sideways and the page switches to "racing mode":

![Landscape layout](../media/z/ui-landscape.png)

Get to know the small indicators in the top bar too: **signal strength** (e.g. -52dBm; the closer to 0, the better), the green **UNO** light (the two brains are talking), **battery**, and **chip temperature**.

> 🌐 **Language**: the control page shows English or Chinese to match your phone. To switch, tap **Setup**, then **EN / 中文** at the top right. The rear round screen follows the control page; its start-up QR page shows both languages.

> Besides joining the car's own hotspot, the car and your phone can both join your home WiFi or your phone's hotspot, so your phone stays online while you drive. See the advanced lesson [5.3 One more way to connect](../unit5/5.3-phone-hotspot.md). You can skip it for now.

<a id="s1-5"></a>

### 1.5 Rear status screen → 1.28" round screen

**What it does**: the small round screen at the back shows a QR code. Scan it with your phone to join the car and open the control page, with no password or address to remember. While you drive it shows the battery level and current mode.

**How it works**: the screen's driver chip is a GC9A01, 240×240 pixels. It connects over SPI (SCL, SDA and others, 8 wires in total) to the 8-pin socket on the back of the S3-CAM, and the ESP32-S3 draws the text and QR codes.

| On the screen | When | How to use it |
|---|---|---|
| WiFi QR code + hotspot name | Right after power-on, no phone connected yet | Scan with the phone camera to join the car's hotspot |
| Web address QR code | The car has joined home WiFi or a phone hotspot | Scan again to open the control page |
| Battery, mode | A phone is connected | Glance at it while driving |

![Round screen views](../media/5.3-screens.png)

> 📷 **Photo to come Z-02** | Close-up of the rear round screen showing a QR code.

<a id="s1-6"></a>

### 1.6 Four-wheel drive → TT motors and TB6612 driver chips

**What it does**: each of the four wheels has its own motor. The car can go forward, reverse, spin in place, or turn while driving (like a real car).

**How it works**:

- A **TT motor** is a small geared motor in a yellow plastic case. The gears turn a fast little motor into slow, strong wheel rotation.
- The UNO's pins can only supply a tiny current, far too little for a motor, so a "power amplifier" sits in between: the **TB6612** driver chip. The shield has two of them, each handling two motors.
- Speed comes from **PWM**: the UNO switches the power on and off very quickly; the larger the share of "on" time, the faster the motor. The speed slider on the web page sets this share.
- Turning comes from **differential speed**: left wheels faster than right, and the car turns right; left and right spinning in opposite directions, and the car spins in place.

| Motor | Wheel | Port on the shield |
|---|---|---|
| M1 | Left front | Bottom edge, silkscreen M1 |
| M2 | Left rear | Bottom edge, silkscreen M2 |
| M3 | Right front | Right edge, silkscreen M3 |
| M4 | Right rear | Right edge, silkscreen M4 |

(See the port overview in [1.9](#s1-9) for where the ports are.)

<a id="s1-7"></a>

### 1.7 Avoid, follow, radar → ultrasonic sensor and servo

**What it does**:

| Mode | How to play |
|---|---|
| Avoid | The car drives forward by itself. When something is within 25 cm, it stops, looks left and right, and turns toward the open side |
| Follow | Hold your palm about 20 cm in front of the car and move it slowly; the car keeps its distance and follows |
| Radar | The car stays still while the ultrasonic head sweeps left and right; the web page draws where the obstacles are |

**How it works**:

- The **HC-SR04 ultrasonic module** has two "eyes": one sends out a sound too high for people to hear, the other listens for the echo. From the time the sound takes to go and come back, it works out the distance (sound travels about 340 m per second in air).
- The **SG90 servo** is a small motor that turns to an exact angle. The ultrasonic sensor sits on the servo, so when the servo turns, the sensor "turns its head". The **Servo** slider on the web page turns it by hand.

> 📷 **Photo to come Z-03** | Close-up of the front: ultrasonic module mounted on the servo.

<a id="s1-8"></a>

### 1.8 Line following → 4-channel IR line sensor

**What it does**: stick a black tape line on a white floor and the car follows it on its own, round bends and loops.

**How it works**:

- Under the module are 4 pairs of **IR emitters + receivers**, about 1–2 cm above the floor (check your module's instructions).
- A white floor reflects the IR light back and the receiver sees it; black tape absorbs the light and the receiver sees nothing. So each channel can tell "white or black below me".
- The 4 channels sit in a row. The UNO checks which ones are over the line, so it knows whether the car has drifted left or right, then speeds up the wheels on one side to pull the car back onto the line. This is called **proportional control**: the further off the line, the harder it corrects.

**How to play**: lay a loop track on a white floor or white paper with black electrical tape about 2 cm wide (keep the bends gentle), put the car on the line, and tap **Line** on the web page.

> 📷 **Photo to come Z-04** | Line sensor under the car, showing the 4 IR pairs and the module's indicator LEDs.

<a id="s1-9"></a>

### 1.9 Command center → UNO and the car shield

The **Arduino UNO** is the world's most popular beginner board. It runs the car program: it takes the commands passed on by the S3-CAM, drives the motors and servo, reads the ultrasonic sensor, line sensor and battery voltage, and reports all of that back to the S3-CAM.

The **car shield** plugs on top of the UNO and brings power, motor drivers and every port together on one board. For wiring, this is the only picture you need:

![Shield port overview](../media/z/shield-v2-mark.png)

| # | Silkscreen | What it is / what plugs in |
|---|---|---|
| 1 | POWER | Main power switch. Always turn it off before plugging or unplugging anything |
| 2 | DC 7.4V | Battery jack; the battery box's DC plug goes here |
| 3 | D0 / D1 (OPEN JP1/2 TO UPLOAD) | Upload jumpers: **remove** them when flashing the UNO, keep them on otherwise |
| 4 | RST | Reset button; restarts the UNO |
| 5 | SERVO (G 5V S) | SG90 servo |
| 6 | D2 (G 5V S) | Expansion port; optional active buzzer (horn) |
| 7 | I2C (G 5V SCL SDA) | For future add-ons; leave it empty for now |
| 8 | LINE (5V 1 2 3 4 G) | 4-channel line sensor |
| 9 | SR04 (5V T E G) | HC-SR04 ultrasonic sensor |
| 10 | ESP32 (5V G TX RX) | The ESP32-S3-CAM's car port |
| 11–14 | M1–M4 | The four motors |

> 💡 Component reference numbers (R1, C3 and so on) are not printed on the board. **For wiring, go only by the white silkscreen names** in the table above.

<a id="s1-10"></a>

### 1.10 Power → 18650 cells and the shield's power circuit

- The battery is **2 × 18650 Li-ion cells** in series: about 8.4 V when full.
- Below **6.8 V** the web page and round screen show "Battery low": time to recharge. Below **6.4 V** for 3 seconds the car stops by itself to protect the cells.
- The battery box's DC plug goes into the shield's DC 7.4V jack. The shield input has **reverse-polarity protection** and a **resettable fuse**: if the plug is reversed or something shorts, it cuts off and protects everything behind it.
- Battery voltage goes straight to the motors. A buck converter on the shield steps it down to 5 V for the other modules (servo, S3-CAM, sensors).
- The UNO keeps measuring the battery voltage; you can see it in the web page's top bar and on the rear round screen.

> ⚠️ Use only a battery box or cells **with a protection circuit**. See [Chapter 8](#ch8) for Li-ion safety.

🎉 **Chapter 1 done!** You now know every part of the car.

---

<a id="ch2"></a>

## Chapter 2 — Assemble the car

### 2.1 Check the parts

Tip the parts out on a table and tick them off one by one.

| Part | Qty | Purpose |
|---|---|---|
| Lower and upper chassis plates (3 mm acrylic) | 1 each | Body |
| TT motor + wheel | 4 each | Four-wheel drive |
| Arduino UNO + car shield | 1 each | Command center |
| ESP32-S3-CAM board + OV2640 camera + 1.28" round screen | 1 each | Video, wireless, status screen |
| 2.4 GHz external WiFi antenna (IPEX plug) | 1 | WiFi for the S3-CAM, **required** |
| SG90 servo + HC-SR04 ultrasonic + ultrasonic bracket | 1 each | Obstacle ranging |
| 4-channel IR line sensor | 1 | Line following |
| 2 × 18650 battery box (with DC plug) + 18650 cells | 1 + 2 | Power |
| Cables: motor cable ×4, 6-wire line cable, 4-wire ultrasonic cable, 4-wire S3-CAM cable | 1 set | Connections |
| M3 standoffs, M3 screws and nuts, M2 screws (for the servo), servo-horn screws, motor brackets, cable ties | 1 bag | Fixing |
| USB cables: USB-B for the UNO, Type-C **data** cable for the S3-CAM | 1 each | Flashing |

> Exact quantities follow the packing list in the box.

> 📷 **Photo to come Z-05** | Top-down shot of all parts laid out on a table, each labeled.

✅ **Checkpoint**: every part is there. If something is missing, don't start yet.

### 2.2 Tools

- Small Phillips screwdriver
- Needle-nose pliers or a small wrench (for standoffs and nuts)
- Scissors (for cable ties)

### 2.3 See the finished car first

Study the pictures below and remember where each module goes before you start.

![Assembled car (angled view)](../media/z/assembly-iso.png)

| Where | What goes there |
|---|---|
| Underside of the lower plate | 4 TT motors (one per corner), line sensor (under the front) |
| Top of the lower plate | Front: servo + ultrasonic; middle: battery box |
| Upper plate (on standoffs above the lower plate) | UNO + shield (USB and DC jack facing the rear); front: S3-CAM camera bracket |
| Rear | Round screen, facing backward |

![Assembled car (top view)](../media/z/assembly-top.png)

> 🖼️ Illustration: in these renders both the shield and the camera board are older versions (the shield in [1.9](#s1-9) is the correct one), and motors, battery box and other modules are drawn as simple blocks, not to scale. Go by the actual chassis for hole positions.

### 2.4 Mount the motors

1. Push the motor brackets through the mounting holes at the four corners of the lower plate, put a TT motor against each, and fix it with two long M3 screws through the motor.
2. **Point the motor wires toward the middle of the car** so they reach the shield easily later.
3. When all four motors are on, press the wheels onto the motor shafts (the shaft is flat on two sides; line it up with the flat hole in the wheel).

> 📷 **Photo to come Z-06** | One mounted motor: bracket, two screws, wires facing inward.
> 📷 **Photo to come Z-07** | Lower plate with all four motors and wheels fitted.

✅ **Checkpoint**: spin each wheel by hand. All four turn freely without rubbing the plate.

### 2.5 Mount the line sensor

1. Use standoffs and screws to fix the line sensor to the **underside** of the lower plate at the front, IR tubes facing the floor.
2. Put the car on a table: the module should sit about 1–2 cm above the surface (check your module's instructions). Too high and it misreads; too low and it scrapes.

> 📷 **Photo to come Z-08** | Side view under the car: line sensor height, with a ruler beside it.

### 2.6 Mount the servo and ultrasonic sensor

1. **Center the servo first**: if the servo angle is off, the ultrasonic sensor will end up crooked. The easiest way is to leave the servo horn off until Chapter 5. Once the firmware is flashed, the program turns the servo to 90° (straight ahead) at power-on; fit the horn and the sensor then.
2. Fix the servo to the mounting holes at the front of the lower plate with M2 screws.
3. Fit the ultrasonic module into its bracket and fix the bracket to the servo horn. **The two "eyes" face straight ahead.**

> 📷 **Photo to come Z-09** | Close-up of the mounted servo.
> 📷 **Photo to come Z-10** | Ultrasonic sensor on the servo, facing straight ahead.

### 2.7 Mount the battery box

1. Fix the battery box in the middle of the lower plate with screws or double-sided tape.
2. **Don't put the cells in yet**; that is the very last step.
3. Pass the DC plug cable up through the cable hole in the upper plate.

### 2.8 Fit the upper plate and the UNO

1. Screw M3 standoffs into the four standoff holes of the lower plate.
2. Put the upper plate on and screw it down.
3. Fix the UNO to the upper plate with M3 standoffs and screws, **USB port and DC jack facing the rear**.
4. Line the shield up with the UNO's headers and press it down **evenly**.

> ⚠️ The shield must be aligned: looking from the side, every pin of the shield goes into a UNO socket, none outside.

> 📷 **Photo to come Z-11** | Side close-up of the fitted shield, all pins aligned.

### 2.9 Fit the S3-CAM, camera and round screen

1. **Camera**: lift the small latch on the S3-CAM ribbon socket, push the camera ribbon all the way in (gold contacts toward the board), then press the latch down. Lens facing up (see silkscreen CAMERA LENS UP).
2. **Round screen**: line the screen's 8 pins up with the 8-pin socket on the back of the S3-CAM and push in. **Check the pin order before you push**: both sides start at GND and go GND, VCC, SCL, SDA, RES, DC, CS, BLK, one to one.
3. **Antenna**: line the small round plug on the antenna lead up with the antenna socket on the module on the back of the S3-CAM and press it **straight down** until it clicks softly. Stick the antenna itself to the car body with double-sided tape, **high up and near the edge**, not on the battery, a motor or metal parts, and keep the lead away from the wheels.
4. Fix the S3-CAM to the camera bracket at the front with two M3 screws through its two mounting holes.

> ⚠️ The camera ribbon is thin; never fold it sharply. **Power off** before plugging in the ribbon, the screen or the antenna. The antenna plug is tiny: press it straight on and pull it straight off, never pry it sideways, and don't plug and unplug it again and again.

> ⚠️ **Always fit the antenna.** This board's module (ESP32-S3-WROOM-1U) has no antenna of its own. Without one the signal is much weaker (about 17 dB weaker in our test), so the link drops and the video stutters as soon as the car moves a little further away.

> 📷 **Photo to come Z-12** | Camera ribbon inserted and latch closed.
> 📷 **Photo to come Z-13** | Round screen on the back of the S3-CAM, silkscreen matching pin for pin.
> 📷 **Photo to come Z-14** | S3-CAM fitted on its bracket.
> 📷 **Photo to come Z-14a** | Antenna plug seated on the S3-CAM antenna socket, and where the antenna is stuck on the car body.

✅ **Checkpoint**: shake the car gently; nothing is loose, and the wheels don't touch any cable when they turn.

🎉 **Chapter 2 done!** The car's "body" is built.

---

<a id="ch3"></a>

## Chapter 3 — Wire it up

> ⚠️ Keep the **POWER switch off and the cells out** the whole time you wire.

### 3.1 Two kinds of connector

The white sockets on the shield are all **keyed**: the plug only goes in one way. If it won't go in, flip it over. **Never force it.**

The servo and buzzer use 3-pin headers, which are not keyed; go by wire color and silkscreen.

### 3.2 Wire by the table

| Cable | One end | Other end | Notes |
|---|---|---|---|
| Left-front motor | Motor M1 | Shield **M1** | 2 pins, keyed socket |
| Left-rear motor | Motor M2 | Shield **M2** | |
| Right-front motor | Motor M3 | Shield **M3** | |
| Right-rear motor | Motor M4 | Shield **M4** | |
| 6-wire line cable | Line sensor | Shield **LINE** | Board silkscreen 5V 1 2 3 4 G matches module VCC X1 X2 X3 X4 GND, one to one |
| 4-wire ultrasonic cable | HC-SR04 | Shield **SR04** | Board silkscreen 5V T E G matches module VCC Trig Echo GND |
| Servo cable | SG90 | Shield **SERVO** | **Brown wire to G (GND)**, orange wire to S |
| 4-wire S3-CAM cable | S3-CAM car port | Shield **ESP32** | Order 5V G TX RX; same color order at both ends (straight cable) |
| Battery | Battery box DC plug | Shield **DC 7.4V** jack | Plug in last |
| Buzzer (optional) | 3-pin active buzzer module | Shield **D2** | Match silkscreen G / 5V / S |

![Shield port overview](../media/z/shield-v2-mark.png)

> 📷 **Photo to come Z-15** | Top view of the car fully wired, cables tied down.
> 📷 **Photo to come Z-16** | Servo plug close-up: brown wire on G.

### 3.3 Tidy the cables

Tie the cables to the chassis with cable ties. Check two things:

- No cable can touch a **wheel**;
- No cable blocks the ultrasonic sensor's "eyes" or gets in the way of the servo turning.

### 3.4 First power-on (smoke test)

1. **Lift the car first**: rest it on a box so the wheels are off the ground.
2. Put in the two 18650 cells, matching the + and − marks in the battery box.
3. Turn the POWER switch on.

| Look at | Normal |
|---|---|
| UNO | Power LED on |
| S3-CAM | PWR LED on; antenna fitted |
| Rear round screen | Lights up and shows a QR code (before the firmware is flashed it may be black or show something else; that's fine) |
| Smell, touch | No burning smell, no hot parts |

✅ **Checkpoint**: burning smell, something hot, or no lights at all? **Turn the POWER switch off immediately** and recheck the wiring in 3.2 and the cell orientation.

> 📷 **Photo to come Z-17** | The powered car: UNO LED, S3-CAM LED and round screen all lit.

🎉 **Chapter 3 done!** Turn the POWER switch off and get ready to install the computer software.

---

<a id="ch4"></a>

## Chapter 4 — Set up the flashing tools

"Flashing" means loading a program from your computer into a board. You'll install one program, **Arduino IDE**, and teach it about both boards.

### 4.1 Install Arduino IDE

1. Go to **arduino.cc → Software** and download **Arduino IDE 2.x** for your operating system.
2. Run the installer and accept the defaults. If it asks whether to install drivers, choose **Install** every time.
3. Open Arduino IDE.

> 🖼️ **Screenshot to come Z-18** | Arduino IDE 2 on first launch, with the Boards Manager and Library Manager icons on the left boxed in red.

<a id="s4-2"></a>

### 4.2 UNO driver (only some UNOs need it)

1. Connect the UNO to the computer with the USB-B cable (**the car's POWER switch stays off**).
2. On Windows, right-click Start → **Device Manager** → expand **Ports (COM & LPT)**.
3. If you see **Arduino Uno (COMx)** or **USB-SERIAL CH340 (COMx)**, it's recognized. Note the COM number.
4. If you see an "Unknown device" with a yellow exclamation mark, your UNO uses the CH340 chip and needs a driver: download **CH341SER** from the chip maker WCH's official site, run it, click **Install**, then unplug and replug the USB cable.

![CH340 driver download page](../media/q-wch-download.png)

> 🖼️ **Screenshot to come Z-19** | Device Manager showing the UNO, COM number boxed in red.

✅ **Checkpoint**: Device Manager shows the UNO and its COM number.

### 4.3 Install the ESP32 board package (so the IDE knows the S3-CAM)

1. Click **File → Preferences**, find **Additional boards manager URLs**, paste the line below, and click OK:

```
https://espressif.github.io/arduino-esp32/package_esp32_index.json
```

2. Click the **Boards Manager** icon in the left sidebar and search for `esp32`.
3. Find **esp32 by Espressif Systems** (not "Arduino ESP32 Boards") and click **Install**. This tutorial was tested with version **3.3.12**.
4. The package is several hundred MB; it can take from a few minutes to half an hour.

> 🖼️ **Screenshot to come Z-20** | Preferences window with "Additional boards manager URLs" boxed in red.
> 🖼️ **Screenshot to come Z-21** | Boards Manager search for esp32, with esp32 by Espressif Systems and its Install button boxed.

> Download stuck? Click Install again, or try another network (for example a phone hotspot for the computer).

<a id="s4-4"></a>

### 4.4 Install two libraries

The S3-CAM program uses two ready-made "libraries" to drive the round screen.

1. Click the **Library Manager** icon in the left sidebar.
2. Search for `GFX Library for Arduino`, pick the one by **Moon On Our Nation**, and click **Install** (tested version 1.6.9). When asked about dependencies, choose **Install all**.
3. Search for `U8g2`, pick the one by **oliver**, and click **Install** (tested version 2.36.19).

> The UNO program only uses the Servo library that comes with Arduino; nothing extra to install.

> 🖼️ **Screenshot to come Z-22** | Library Manager search for GFX Library for Arduino, Install button boxed.

### 4.5 The S3-CAM needs no driver

The S3-CAM uses the **built-in USB** of the ESP32-S3 chip; Windows 10/11 recognizes it directly.

1. Connect the S3-CAM to the computer with a **Type-C data cable**.
2. A new **USB Serial Device (COMx)** appears under Ports in Device Manager (some computers show ESP32 Family Device). Note the COM number.

> Nothing happens? Many Type-C cables only charge and can't carry data. Try a **data cable**.

✅ **Checkpoint**: Device Manager shows two COM numbers, one for the UNO and one for the S3-CAM, and they are different.

### 4.6 Using a Mac (macOS)?

Most steps are the same; only finding the port differs:

1. Download the **macOS** version of Arduino IDE from arduino.cc and drag it into Applications.
2. There's no Device Manager: plug in the board and look at the **Port** drop-down in Arduino IDE.
   - Genuine UNO: `/dev/cu.usbmodem…`
   - CH340 UNO: `/dev/cu.wchusbserial…` or `/dev/cu.usbserial-…`. If it doesn't appear, download the **CH34x macOS driver** from the WCH website, install it, allow it under System Settings → Privacy & Security when asked, then replug the board.
   - S3-CAM: `/dev/cu.usbmodem…` (no driver needed)
3. Not sure which is which? Unplug one board and see which port disappears.

🎉 **Chapter 4 done!** Your flashing tools are ready.

---

<a id="ch5"></a>

## Chapter 5 — Flash the car firmware

The car has two brains, so there are two programs to flash:

| Program | Goes into | File |
|---|---|---|
| Car main program | UNO | `firmware/car_main/car_main.ino` |
| Video and web page program | ESP32-S3-CAM | `firmware/esp32s3cam_car/esp32s3cam_car.ino` |

> The programs are in the `firmware` folder of this repository. Keep **each whole folder**: one program is made of several files in the same folder.

> 🌐 **One-click web flashing (no Arduino IDE needed)**: on a computer, open **https://xiaojchen.github.io/video-smart-car/flasher/** in Chrome or Edge, choose a board and click the button. It works for both boards. Scan the code below with your phone to save the address or send it to your computer (a phone can't flash by itself). It's the easiest way to restore or update the factory programs; use the Arduino IDE steps below when you want to change the code.
>
> <img src="../media/z/flasher-qr.svg" alt="Web flasher QR code" width="150">

### 5.1 Flash the UNO

> 💡 **No Arduino IDE?** The web flasher (address and QR code at the start of this chapter) can flash the UNO too: choose "Arduino UNO", follow the on-page steps and click "Flash UNO". You still need to switch POWER off, remove the D0/D1 jumpers, and put them back afterwards, as in the steps below.

1. **Turn the POWER switch off.**
2. **Remove the two jumpers D0 and D1 on the shield** (put them somewhere safe).

   > Why? The UNO uses the same pair of pins (D0/D1) for flashing and for talking to the S3-CAM. With the jumpers on, the S3-CAM interferes with flashing.

   ![Power switch and upload jumpers](../media/z/shield-v2-jumper.png)

3. Connect the UNO to the computer with the USB-B cable.
4. In Arduino IDE click **File → Open** and choose `car_main/car_main.ino`.
5. In the board drop-down at the top choose **Arduino Uno**, and pick the UNO's COM port.
6. Click the **→ (Upload)** button at the top left.
7. When the output area at the bottom says "**Done uploading**", it's flashed.

> 🖼️ **Screenshot to come Z-23** | Top of the IDE: box 1 around the Arduino Uno board and port, box 2 around the Upload button.
> 🖼️ **Screenshot to come Z-24** | Output area showing "Done uploading".

8. Unplug the USB cable and **put the D0 and D1 jumpers back**.

✅ **Checkpoint**: no red text in the output area, it says "Done uploading", and both jumpers are back on.

<a id="s5-2"></a>

### 5.2 Flash the ESP32-S3-CAM

> 💡 **Don't want to compile?** Open the **web flasher** (address and QR code at the start of this chapter) in Chrome or Edge on a computer, choose "ESP32-S3-CAM", plug it in and click "Install firmware". No ESP32 core, no libraries, none of the five settings below. Use the Arduino IDE steps below when you want to change the program yourself.

1. **Turn the POWER switch off** and unplug the 4-wire cable from the S3-CAM's car port.
2. Connect the S3-CAM to the computer with the Type-C data cable.
3. Open `esp32s3cam_car/esp32s3cam_car.ino`. Several tabs appear at the top of the window (`page.h` is the control page, `display.h` is the round screen); you don't need to change any of them.
4. Board drop-down → **Select other board and port**, search for `ESP32S3 Dev`, choose **ESP32S3 Dev Module**, and pick the S3-CAM's COM port.
5. Open the **Tools** menu and set the five items below one by one (**the step people get wrong most often**; check them again afterwards):

| Tools menu item | Set to |
|---|---|
| USB CDC On Boot | **Enabled** |
| Flash Size | **16MB (128Mb)** |
| Partition Scheme | **16M Flash (3MB APP/9.9MB FATFS)** |
| PSRAM | **OPI PSRAM** |
| USB Mode | **Hardware CDC and JTAG** |

> 🖼️ **Screenshot to come Z-25** | Tools menu open, with the five items above boxed in red.

6. Click **→ (Upload)**. **The first compile takes 5–10 minutes.** Don't close the IDE even if the progress bar seems stuck.
7. `Writing at 0x... (xx %)` in the output means it's writing; `Hard resetting via RTS pin...` at the end means success.

> 🖼️ **Screenshot to come Z-26** | Output area showing Writing at 0x... percentages.

8. **Upload fails with "No boards found" / "Failed to connect"?** Enter flashing mode by hand:
   1. **Hold** the BOOT button;
   2. **Press and release** the RST button;
   3. Release BOOT;
   4. Click Upload again. When it succeeds, press RST once and the new program runs.

> 📷 **Photo to come Z-27** | 10-second close-up video: hold BOOT, tap RST, release BOOT.

9. Unplug the Type-C cable and plug the 4-wire cable back into the S3-CAM's car port.

✅ **Checkpoint**: after flashing, while the S3-CAM is still connected to the computer, the rear round screen shows a QR code, and **UNO-CAR-xxxx** appears in your phone's WiFi list.

🎉 **Chapter 5 done!** Both brains have their programs.

---

<a id="ch6"></a>

## Chapter 6 — First drive

### 6.1 Power on

1. Check: D0 and D1 jumpers on; 4-wire cable plugged in; **antenna fitted**; cells in.
2. Turn the POWER switch on and wait about 10 seconds for the camera to start.
3. The rear round screen shows a **WiFi QR code** and the hotspot name UNO-CAR-xxxx.
4. **Fit the servo horn (first power-on only)**: at start-up the program has turned the servo to the middle (90°). If you skipped the horn in step [2.6](#ch2), turn POWER off, push the horn onto the servo shaft with the ultrasonic sensor facing **straight ahead**, tighten the horn screw, and turn POWER back on.

✅ **Checkpoint**: the ultrasonic sensor faces straight ahead; dragging the **Servo** slider on the web page to both ends turns it left and right without hitting the body or any cable.

### 6.2 Connect your phone to the car

**Option 1 (recommended): scan the code**

1. Open your phone's **camera**, point it at the QR code on the round screen, and tap the "Join network" prompt.
2. Most phones **open the control page automatically** once connected.

**Option 2: connect by hand**

1. In your phone's WiFi settings join **UNO-CAR-xxxx**, password **12345678**.
2. If the page doesn't open by itself, open a browser and type **192.168.4.1** in the address bar.
3. If the phone says "This network has no internet access", choose **Stay connected**.

> 🖼️ **Screenshot to come Z-28** | UNO-CAR-xxxx in the phone's WiFi list.

✅ **Checkpoint**: the control page is open, the **UNO** light in the top bar is green, and there's a picture in the video box.

### 6.3 Check directions with the wheels off the ground

Before driving, make sure all four wheels turn the right way:

1. **Lift the car** on a box so the wheels spin freely.
2. Set speed to 50% and hold **▲**: all four wheels should **turn forward**.
3. Hold **◀**: the left wheels turn backward, the right wheels forward.

✅ **Checkpoint**: all directions are right; now put the car on the floor. If a wheel turns the wrong way, see [FAQ 7-5](#faq5).

### 6.4 Drive!

1. **Warm up**: forward, reverse and a spin on open floor. While going forward, hold ◀ or ▶ to turn as you drive.
2. **Safety test**: tap **STOP** while driving and the car stops at once. Turn off your phone's WiFi and the car stops by itself within 1 second.
3. **Bump test**: drive slowly toward a wall. Once it's too close, ▲ won't move the car further forward, but you can still reverse and turn.
4. **Try the automatic modes**:

| Mode | How to play |
|---|---|
| Avoid | Put the car on a floor with chair legs and boxes; it steers around them |
| Follow | Hold your palm 20 cm in front of the car and walk slowly; it follows. Pull your hand back and it reverses |
| Radar | The car stays still and the ultrasonic sensor sweeps; watch the radar map |
| Line | Lay a loop of black tape on a white floor, put the car on the line, tap Line; it follows the line |

Tap any arrow key to return to manual mode at any time.

5. **Photo**: tap **Photo** and the picture is saved to your phone.
6. **Landscape**: turn your phone sideways for racing mode.

> 📷 **Video to come Z-29** | 30 seconds: phone screen recording cut together with shots of the car, including forward, turning and reversing.
> 📷 **Video to come Z-30** | 15 seconds: follow mode, a palm leading the car.
> 📷 **Video to come Z-31** | 15 seconds: avoid mode steering around a box.

🎉🎉 **Congratulations! Your video smart car runs, from zero to one!**

**What next**:

- Have the car and your phone both join home WiFi or a phone hotspot, so your phone stays online while you drive: [5.3 One more way to connect](../unit5/5.3-phone-hotspot.md)
- Understand how phone control works: [5.2 Phone control and first-person driving](../unit5/5.2-phone-control.md)
- Write your own line-following program: [4.3 Line-following car](../unit4/4.3-line.md)
- More lessons (how motors work, an ultrasonic ruler, writing your own obstacle avoidance, coding with AI) are available in Chinese for now; English versions are on the way.

---

<a id="ch7"></a>

## Chapter 7 — FAQ

### Power and hardware

#### 7-1 POWER switch on, but no lights at all

- Cells in backwards? Check the + − marks in the battery box. (The shield has reverse-polarity protection: a reversed battery won't damage it, but nothing will power up.)
- Flat cells? Try a fully charged pair.
- DC plug not pushed all the way in?

#### 7-2 Burning smell, or a part is very hot

**Turn the POWER switch off and take the cells out immediately.** Check for cables in the wrong port, a misaligned shield, or a metal screw lying on a board. If you can't find the cause, don't power it again; contact after-sales support.

#### 7-3 Round screen dark or garbled

- With power off, check that the screen's 8 pins match the socket on the back of the S3-CAM **one to one** (both start at GND).
- Screen not pushed all the way in?
- Firmware not flashed yet? The screen won't show a QR code before flashing.

#### 7-4 The servo jitters or won't reach the end

- Servo plug reversed? The brown wire goes to **G**.
- Low battery? Charge and try again.

<a id="faq5"></a>

#### 7-5 Pressing forward, some wheels turn backward

That motor's wires are reversed at the motor. Two fixes:
- Power off and swap that motor's two wires at the motor end (if the motor wires are removable);
- Or find `MOTOR_INVERT` near the top of `car_main.ino`. The default is `{false, false, true, true}` (order M1, M2, M3, M4). **Flip** the value for the motor that turns the wrong way: `false` becomes `true`, `true` becomes `false`. Then reflash the UNO; **remove the jumpers** before flashing.

#### 7-6 Pressing left turns the car right

Forward and back are right, only left and right are swapped: the left and right motors are swapped. Two fixes:
- Power off and swap the left and right motor cables (left pair in M1 and M2, right pair in M3 and M4);
- Or find `MOTOR_SIDES_SWAPPED` near the top of `car_main.ino` and flip it (`true` to `false`, or `false` to `true`), then reflash the UNO (remove the jumpers first).

### Flashing

#### 7-7 UNO upload fails (avrdude: stk500_recv / not in sync)

- **D0 and D1 jumpers still on?** This is the most common cause.
- Wrong port? Unplug the UNO and see which COM number disappears; that's the one.
- Driver missing? See [4.2](#s4-2).

#### 7-8 S3-CAM upload fails (No boards found / Failed to connect)

- Using a **charge-only cable**? Switch to a data cable.
- Enter flashing mode by hand: hold BOOT → tap RST → release BOOT → upload again.
- Weak USB port power? Try another USB port and avoid USB hubs.

#### 7-9 S3-CAM compile errors

- "**Sketch too big**": wrong Partition Scheme; see the table in [5.2](#s5-2).
- "**Arduino_GFX_Library.h: No such file**": GFX library not installed; see [4.4](#s4-4).
- "**U8g2lib.h: No such file**": U8g2 library not installed.
- Anything else: copy the **last few lines** of the output and ask a teacher or an AI assistant.

#### 7-10 Compiling takes ages

The first S3-CAM compile takes 5–10 minutes; that's normal. After small changes it compiles faster.

### Connecting and driving

#### 7-11 My phone can't find UNO-CAR-xxxx

- **Is the antenna fitted?** Without it the signal is very weak and the hotspot disappears a short distance away.
- Is the S3-CAM firmware flashed? Does the round screen show a QR code?
- Press the S3-CAM's RST button, wait 10 seconds and search again.
- Move closer to the car.

#### 7-12 Connected, but the page won't open

- Type **192.168.4.1** in the browser's address bar (not the search box).
- When the phone says "no internet access", choose **Stay connected**, or the phone will switch back to another WiFi.
- Turn off the phone's "WLAN assistant / smart network switch" feature.

#### 7-13 The UNO light on the page is grey or red

The S3-CAM and the UNO can't talk:
- **Are the D0 and D1 jumpers back on?** (Easiest thing to forget after flashing the UNO.)
- Is the 4-wire cable plugged in at both ends?
- Is the UNO firmware flashed?

#### 7-14 The page loads, but no video

- Camera ribbon not fully inserted, or upside down: power off and reinsert it, lens facing up.
- Tap **HD** once to switch resolution.
- Reload the page.

#### 7-15 Choppy video

- **Is the antenna fitted?** Press the plug fully home, and keep the antenna off the battery, motors and metal parts.
- Move closer to the car; avoid walls in between.
- Turn **HD** off.
- Too many WiFi networks nearby: in Settings, try having both car and phone join your home router.

#### 7-16 The car suddenly stops while driving

- **Low battery**: the page warns you, and when the battery gets too low the car stops to protect the cells. Charge and carry on.
- Lost signal: if the car gets no command for 1 second it stops by itself. That's a safety feature.

#### 7-17 Avoid or follow mode is inaccurate

- The ultrasonic sensor must face **straight ahead** and must not be blocked by cables.
- Soft things (curtains, clothes) and very thin things (the edge of a table leg) absorb or scatter sound and read badly.
- Very close range (a few centimeters) also reads badly.

#### 7-18 I want to change the hotspot name or password

Control page → **Setup** → **Car**; make the change and save. Remember a new password: if you forget it you'll have to reflash the firmware to restore the default.

<a id="faq19"></a>

#### 7-19 In line mode the car runs off the line or wobbles from side to side

- Line sensor too high or too low: set it to about 1–2 cm (check your module's instructions).
- Floor too shiny or too dark: use white paper or a light floor; the line must be black enough and wide enough.
- Bends too sharp: make the bends gentler, or lower the speed.
- Overshoots bends: increase `LINE_KP` in `car_main.ino`; if it wobbles a lot, decrease it. Reflash the UNO afterwards (remove the jumpers first).
- First check that the line sensor reads correctly: on white paper each channel's indicator LED should be on; over the black line it should go off (the program reads white as 1 and black as 0). The 4 small boxes under the video show which channels are on the line. If the module has a blue **sensitivity knob**, turn it slowly with a small screwdriver until the LED is on over white and off over black.

#### 7-20 The S3-CAM module feels hot

- While the car streams video, the ESP32-S3 module runs at 40–55 °C (clearly warm to the touch). This is **normal**. The chip temperature is shown at the right of the web page's top bar; it turns yellow at 65 °C and red at 75 °C.
- If it keeps climbing or is too hot to touch: power off and check for a short or a loose screw near the module; leave ventilation around the module in any enclosure; switch POWER off when you're not playing.

---

<a id="ch8"></a>

## Chapter 8 — Safety notes

### ⚠️ Electrical safety (must read)

1. **Turn the POWER switch off before plugging or unplugging anything**, including motor cables, sensor cables, the screen and the camera ribbon.
2. **Use only 18650 cells or battery boxes with a protection circuit.** Never use cells that are torn, swollen or have been dropped. Buy flat-top or button-top cells to suit the battery box; the two cells must be the **same brand, same batch and equally charged**. Never mix old and new cells.
3. **Charge with a dedicated Li-ion charger** (a single-cell 18650 charger that stops at 4.2 V) and **stay nearby while charging.** Unplug when full; never charge overnight or on a bed or sofa.
4. If you won't play for a while, take the cells out of the car.
5. Don't let metal screws, standoffs or wire ends fall onto a powered board.
6. Children should power the car for the first time with an adult present. This kit is recommended for **ages 10 and up** with adult supervision (follow the age marking on the package).
7. The kit contains small parts such as screws and nuts. **Keep them away from children under 3**: choking hazard.

### ⚠️ Flashing

8. **Remove the D0 and D1 jumpers before flashing the UNO, and put them back afterwards.** This is the step people forget most.
9. When flashing the S3-CAM, turn the POWER switch off, unplug the 4-wire cable from the S3-CAM, and power it from the Type-C cable only.
10. Don't unplug anything in the middle of flashing.

### ⚠️ Driving

11. Lift the car off the ground for the first power-on and the first motor test.
12. Set the speed to about 50% for your first drive; raise it once you're used to it.
13. Don't drive near stairs, table edges or water; don't hit people or pets.
14. If the car gets stuck and the wheels can't turn, stop right away: stalled motors heat up.
15. The motors and servo have plastic gears inside; don't force the wheels or the servo by hand.

### ⚠️ Care

16. Wipe a dirty camera lens gently with a glasses cloth.
17. The line sensor misreads if its height changes; once it's set, leave it alone.
18. When taking things apart, remember where each cable goes; if unsure, check the table in Chapter 3.
19. Always drive with the WiFi antenna fitted. Don't plug and unplug the antenna again and again; to remove it, pinch the plug and pull it straight up, never by the lead.

---

## Appendix A — Port quick reference

| Silkscreen | Name | Silkscreen pin order | Module pins |
|---|---|---|---|
| DC 7.4V | Battery jack | — | DC 5.5×2.1, center positive |
| M1 / M2 / M3 / M4 | Motors: left front / left rear / right front / right rear | 2 pins | — |
| LINE | Line sensor | 5V 1 2 3 4 G | VCC X1 X2 X3 X4 GND |
| ESP32 | Camera (S3-CAM) | 5V G TX RX | S3-CAM car port 5V G TX RX |
| SR04 | Ultrasonic | 5V T E G | VCC Trig Echo GND |
| SERVO | Servo | G 5V S | brown red orange |
| I2C | I2C expansion | G 5V SCL SDA | GND VCC SCL SDA |
| D2 | Expansion (buzzer) | G 5V S | GND VCC SIG |
| D0 / D1 | Upload jumpers | — | Remove when flashing the UNO |
| POWER | Power switch | — | — |
| RST | UNO reset button | — | — |
| S3-CAM screen header | Round screen | GND VCC SCL SDA RES DC CS BLK | Same-name pins on the screen |
| S3-CAM antenna socket | WiFi antenna | IPEX | 2.4 GHz external antenna, required |

## Appendix B — Flashing settings quick reference

| | UNO | ESP32-S3-CAM |
|---|---|---|
| Program | `car_main/car_main.ino` | `esp32s3cam_car/esp32s3cam_car.ino` |
| Board | Arduino Uno | ESP32S3 Dev Module |
| Cable | USB-B | Type-C data cable |
| Driver | Needed for CH340 versions | Not needed |
| Before flashing | POWER switch off, **remove D0 and D1 jumpers** | POWER switch off, unplug the 4-wire cable |
| Special settings | None | USB CDC On Boot: Enabled; Flash Size: 16MB; Partition: 16M Flash (3MB APP/9.9MB FATFS); PSRAM: OPI PSRAM; USB Mode: Hardware CDC and JTAG |
| Libraries | None (Servo is built in) | GFX Library for Arduino, U8g2 |
| Won't flash | Check jumpers and port | Hold BOOT → tap RST → release BOOT |
