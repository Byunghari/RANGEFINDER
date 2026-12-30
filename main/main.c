// Read the accelerometer and magnetometer from a BNO085 and print them.
#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/i2c_master.h"
#include <math.h>
#include "calc.h"

// Added to every heading. Seoul: magnetic north is about 9 degrees west of true.
// Set to 0 to compare against a phone compass with True North off.
float heading_offset = 0.0;


// Ask for accelerometer readings every 100 ms.
// The first 4 bytes are the header: length 21, channel 2, sequence 0.
// The rest is the "Set Feature" command: FD = set feature, 01 = accelerometer,
// A0 86 01 00 = 100000 microseconds (100 ms). The zeros are options we don't use.
uint8_t enable_rot[21]   = { 21, 0, 2, 3,
                             0xFD, 0x05, 0, 0, 0, 0xA0, 0x86, 0x01, 0x00,
                             0, 0, 0, 0, 0, 0, 0, 0 };

uint8_t packet[512];

void app_main(void)
{
    // ---- Set up I2C on pins 21 (SDA) and 22 (SCL) ----
    i2c_master_bus_config_t bus_cfg = {
        .i2c_port   = I2C_NUM_0,
        .sda_io_num = 21,
        .scl_io_num = 22,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    i2c_master_bus_handle_t bus;
    i2c_new_master_bus(&bus_cfg, &bus);

    i2c_device_config_t bno_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address  = 0x4A,
        .scl_speed_hz    = 100000,
    };
    i2c_master_dev_handle_t bno;
    i2c_master_bus_add_device(bus, &bno_cfg, &bno);

    // ---- Turn the three sensors on ----
    i2c_master_transmit(bno, enable_rot, 21, 100);

    // ---- Read forever ----
    while (1) {
        vTaskDelay(pdMS_TO_TICKS(10));

        // 1. Read the 4-byte header to find out how long the packet is.
        uint8_t header[4];
        i2c_master_receive(bno, header, 4, 100);
        int length = (header[0] | (header[1] << 8)) & 0x7FFF;
        int channel = header[2];

        if (length <= 4 || length > 512) continue;   // nothing waiting

        // 2. Read the whole packet (header again + data).
        i2c_master_receive(bno, packet, length, 100);

        // 3. Sensor data comes on channel 3, laid out like this:
        //    packet[0..3]   header
        //    packet[4..8]   timestamp (we skip it)
        //    packet[9]      which sensor: 01 = accel, 03 = mag
        //    packet[11]     accuracy in the lowest 2 bits (0 bad .. 3 good)
        //    packet[13..18] X, Y, Z: 2 bytes each, low byte first, can be negative
        if (channel != 3) continue;

        int sensor   = packet[9];
        int accuracy = packet[11] & 0x03;
        int16_t x = packet[13] | (packet[14] << 8);
        int16_t y = packet[15] | (packet[16] << 8);
        int16_t z = packet[17] | (packet[18] << 8);

        // The sensor sends whole numbers. Divide to get real units:
        // accelerometer / 256 = m/s^2, magnetometer / 16 = microtesla.
        if (sensor == 0x05) {
    int16_t real = packet[19] | (packet[20] << 8);
    float qi = x / 16384.0, qj = y / 16384.0, qk = z / 16384.0, qr = real / 16384.0;

    // Turn the quaternion into a rotation around the vertical axis (radians -> degrees)
    float yaw = atan2(2 * (qr * qk + qi * qj), 1 - 2 * (qj * qj + qk * qk)) * 180.0 / M_PI;

    // Sensor counts anticlockwise, a compass counts clockwise, so flip it, then add the offset
    float heading = -yaw + heading_offset;
    if (heading < 0)    heading += 360;
    if (heading >= 360) heading -= 360;

    printf("heading %6.1f deg  acc %d\n", heading, accuracy);
} 
    }
}
