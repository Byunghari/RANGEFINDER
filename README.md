# RangeFinder

A handheld rangefinder for hiking and birding, built on an ESP32. Point it at something and it tells you how far away it is, which direction you're facing and how steeply you're aiming. With a GPS added, it will also work out the target's coordinates and elevation.

It's being built one step at a time. Each step is small enough to understand completely before moving on, and the git history records each one.

## Hardware

| Part | What it does | Status |
|------|--------------|--------|
| ESP32 dev board | Runs everything | In use |
| BNO085 IMU (I2C, address `0x4A`) | Heading and tilt | In use |
| LiDAR distance sensor | Distance to the target | Planned |
| GPS module (e.g. NEO-6M / NEO-M8N) | Your own position and altitude | Planned |
| Barometer (e.g. BMP388), optional | Steadier altitude than GPS | Maybe |

### Wiring (BNO085 → ESP32)

| BNO085 | ESP32 |
|--------|-------|
| VIN | 3V3 |
| GND | GND |
| SDA | GPIO 21 |
| SCL | GPIO 22 |

The I2C bus runs at 100 kHz with the ESP32's internal pull-ups turned on.

## Building and flashing

You need [ESP-IDF](https://docs.espressif.com/projects/esp-idf/) v5.5.2, targeting the `esp32` chip.

```bash
idf.py build
```

```bash
idf.py -p /dev/cu.usbserial-XXXX flash monitor
```

Replace the port with your board's. Press `Ctrl+]` to leave the monitor.

## How it works

### Talking to the BNO085

The BNO085 talks in **SHTP packets**. Every packet starts with a 4-byte header:

| Byte | Meaning |
|------|---------|
| 0–1 | Packet length, low byte first (top bit is a flag, masked off) |
| 2 | Channel (2 = commands to the sensor hub, 3 = sensor reports) |
| 3 | Sequence number |

To turn a sensor on, [main/main.c](main/main.c) sends a 21-byte *Set Feature* command (`0xFD`) on channel 2, asking for a report every 100 ms (`A0 86 01 00` = 100,000 µs). The loop reads the 4-byte header to learn the length, then reads the whole packet.

Sensor reports on channel 3 share this layout:

| Byte | Meaning |
|------|---------|
| 9 | Report ID (`0x01` accel, `0x02` gyro, `0x03` mag, `0x05` rotation vector) |
| 11 | Accuracy, lowest 2 bits (0 = unreliable … 3 = high) |
| 13–18 | X, Y, Z as signed 16-bit values, low byte first |
| 19–20 | Rotation vector only: the 4th (real) value |

The raw numbers are fixed-point, so each is divided to get real units:

| Report | Divide by | Units |
|--------|-----------|-------|
| Accelerometer | 256 | m/s² |
| Gyroscope | 512 | rad/s |
| Magnetometer | 16 | µT |
| Rotation vector | 16384 | unitless (−1 … 1) |

### Rotation vector → heading

The program currently turns on only the **rotation vector** (`0x05`). It's the BNO085's own fusion of the accelerometer, gyro and magnetometer, delivered as a quaternion (i, j, k, real). Lying flat and pointing at magnetic north, it reads about `0, 0, 0, 1`.

The heading is the rotation around the vertical axis:

```c
yaw     = atan2(2(real·k + i·j), 1 − 2(j² + k²))   // degrees, anticlockwise
heading = −yaw + heading_offset                    // flipped to compass direction, wrapped to 0–360
```

Output:

```
heading  14.3 deg  acc 3
```

### Calibration and accuracy

- **`acc` starts at 0 on every power-up.** Slowly move the board in a figure-8 for about 30 seconds, away from laptops and metal, until it reads 3.
- **Magnetic vs true north.** The sensor uses magnetic north. In Seoul that's about 9° west of true north, so set `heading_offset = -9.0` for map headings. Tested against an iPhone compass (True North off), the reading was within 2°.
- **Why it matters.** Every degree of heading error moves a target sideways by about 1.7 m per 100 m of distance.

### The maths module

[main/calc.c](main/calc.c) and [main/calc.h](main/calc.h) hold the maths, so `main.c` can stay about reading the sensor:

| Function | What it does |
|----------|--------------|
| `quat_to_heading` | Quaternion → compass heading, 0–360° |
| `quat_to_pitch` | Quaternion → tilt up/down in degrees, aiming along the board's X arrow |
| `x_coord`, `y_coord` | Move from your position by a distance along a heading |
| `elevation` | Your elevation + distance × sin(pitch) |

Target position and elevation come from combining these:

```
horizontal distance = distance × cos(pitch)
north offset        = horizontal × cos(heading)
east offset         = horizontal × sin(heading)
height difference   = distance × sin(pitch)
```

These give the target's position *relative to you*. Turning that into latitude and longitude needs your own position from the GPS.

### Known issues

- `main.c` still does the heading maths inline instead of calling `quat_to_heading`.
- `x_coord` uses `cos` and `y_coord` uses `sin`. With x = east and y = north, they should be the other way round.
- `elevation` passes degrees to `sinf`, which expects radians.
- `quat_to_pitch` isn't called or tested on the board yet.

## Progress

- [x] **1. Talk to the BNO085.** Scan the I2C bus, find the sensor at `0x4A` and dump its start-up packets.
- [x] **2. Pull the values out.** Read the header, then the full packet, and pick out the report ID, accuracy and X/Y/Z.
- [x] **3. Accelerometer, magnetometer and gyroscope.** Print each in real units.
- [x] **4. Rotation vector.** Read the quaternion and turn it into a compass heading.
- [x] **5. Calibration.** Reach `acc 3` with a figure-8, check against a phone compass and add a declination offset.
- [ ] **6. Maths module.** Move heading, pitch, coordinates and elevation into `calc.c` *(in progress)*.
- [ ] **7. Pitch.** Print the tilt angle and check its sign on the board.
- [ ] **8. Distance.** Wire up the LiDAR and read distance.
- [ ] **9. Position.** Add a GPS module and turn relative offsets into target coordinates and elevation.
- [ ] **10. Put it together.** Trigger button, display and an `acc 3` check before taking a reading.

## Project layout

```
RangeFinder/
├── CMakeLists.txt        ESP-IDF project file
├── sdkconfig             ESP-IDF settings
└── main/
    ├── CMakeLists.txt    Component file (builds main.c and calc.c)
    ├── main.c            I2C setup, reading BNO085 packets, printing
    ├── calc.c            Heading, pitch, coordinate and elevation maths
    └── calc.h            Declarations for calc.c
```
