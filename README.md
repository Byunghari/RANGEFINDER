# RangeFinder

A handheld rangefinder for hiking and birding, built on an ESP32. Point it at something and it tells you how far away it is, which direction you're facing and how steeply you're aiming.

It's being built one step at a time. Each step is small enough to understand completely before moving on, and the git history records each one.

## Hardware

| Part | What it does |
|------|--------------|
| ESP32 dev board | Runs everything |
| BNO085 IMU (I2C, address `0x4A`) | Accelerometer, gyroscope and magnetometer. Used for heading and tilt |
| LiDAR distance sensor *(not yet added)* | Measures the distance |

### Wiring (BNO085 → ESP32)

| BNO085 | ESP32 |
|--------|-------|
| VIN | 3V3 |
| GND | GND |
| SDA | GPIO 21 |
| SCL | GPIO 22 |

The I2C bus runs at 100 kHz with the ESP32's internal pull-ups turned on.

## Building and flashing

You need [ESP-IDF](https://docs.espressif.com/projects/esp-idf/) (the project was set up with v5.5.2), targeting the `esp32` chip.

```bash
idf.py build
```

```bash
idf.py -p /dev/cu.usbserial-XXXX flash monitor
```

Replace the port with your board's. Press `Ctrl+]` to leave the monitor.

## How the BNO085 code works

Everything is in [main/main.c](main/main.c), written as plain straight-line code in `app_main`.

The BNO085 talks in **SHTP packets**. Every packet starts with a 4-byte header:

| Byte | Meaning |
|------|---------|
| 0–1 | Packet length, low byte first (top bit is a flag, masked off) |
| 2 | Channel (2 = commands to the sensor hub, 3 = sensor reports) |
| 3 | Sequence number |

**Turning a sensor on:** the program sends a 21-byte *Set Feature* command (`0xFD`) on channel 2 for each sensor, asking for a report every 100 ms (`A0 86 01 00` = 100,000 µs).

**Reading:** the loop reads the 4-byte header to learn the length, then reads the whole packet. On channel 3:

| Byte | Meaning |
|------|---------|
| 9 | Which sensor (`0x01` accel, `0x02` gyro, `0x03` mag) |
| 11 | Accuracy, lowest 2 bits (0 = unreliable … 3 = high) |
| 13–18 | X, Y, Z as signed 16-bit values, low byte first |

The raw numbers are fixed-point, so each is divided to get real units:

| Sensor | Divide by | Units |
|--------|-----------|-------|
| Accelerometer | 256 | m/s² |
| Gyroscope | 512 | rad/s |
| Magnetometer | 16 | µT |

What the output looks like with the board lying flat (your numbers will differ):

```
accel  x   0.12  y  -0.05  z   9.79  m/s^2  acc 3
gyro   x   0.00  y   0.01  z  -0.00  Rad/s     acc 3
mag    x  21.4  y  -8.9  z -40.2  uT     acc 1
```

## Progress

- [x] **1. Talk to the BNO085.** Scan the I2C bus, find the sensor at `0x4A` and dump its start-up packets.
- [x] **2. Pull the values out.** Read the header, then the full packet, and pick out the sensor ID, accuracy and X/Y/Z.
- [x] **3. Accelerometer, magnetometer and gyroscope.** Turn on all three sensors and print each in real units.
- [ ] **4. Orientation.** Use the BNO085's built-in fusion (rotation vector) to get heading and pitch directly.
- [ ] **5. Calibration.** Watch the accuracy bits and get the magnetometer to a reliable heading.
- [ ] **6. Distance.** Wire up the LiDAR and read distance.
- [ ] **7. Put it together.** Combine distance with pitch for horizontal distance and height difference, then add a trigger button and a display.

## Project layout

```
RangeFinder/
├── CMakeLists.txt        ESP-IDF project file
├── sdkconfig             ESP-IDF settings
└── main/
    ├── CMakeLists.txt    Component file (needs freertos, esp_driver_i2c)
    └── main.c            The program
```
