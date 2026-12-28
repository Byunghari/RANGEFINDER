// Step 1: is the BNO085 there, and what does it say when it wakes up?
//
// 1. Scan the I2C bus and print every address that answers.
// 2. Read whatever packets the BNO085 sends on its own after power-up
//    and print them as raw bytes.
#include <stdio.h>
#include <stdbool.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/i2c_master.h"

#define SDA_PIN   21
#define SCL_PIN   22
#define BNO_ADDR  0x4A     // change to 0x4B if the scan finds it there

static uint8_t buf[512];

// ---- What one packet is made of ----
// Raw bytes:  [len lo] [len hi] [channel] [seq] [payload ............]
//             \_____________ header ________/   \_ the actual message _/
typedef struct {
    uint16_t length;        // whole packet, header included (bytes 0-1, low 15 bits)
    bool     continuation;  // bit 15 of the length: "this is the rest of a bigger packet"
    uint8_t  channel;       // byte 2: which kind of conversation this is
    uint8_t  seq;           // byte 3: counts up per channel, so you can spot lost packets
} shtp_header_t;

typedef struct {
    shtp_header_t header;
    const uint8_t *payload;     // points into buf, just past the 4 header bytes
    uint16_t       payload_len; // header.length - 4
    uint8_t        report_id;   // first payload byte: says what the message is
} shtp_packet_t;

// Turn the 4 raw header bytes into named fields.
static shtp_header_t parse_header(const uint8_t raw[4])
{
    shtp_header_t h;
    uint16_t len_field = raw[0] | (raw[1] << 8);  // little-endian: low byte first
    h.length       = len_field & 0x7FFF;          // keep bits 0-14
    h.continuation = (len_field & 0x8000) != 0;   // bit 15 on its own
    h.channel      = raw[2];
    h.seq          = raw[3];
    return h;
}

// The 6 channels the BNO085 uses.
static const char *channel_name(uint8_t ch)
{
    switch (ch) {
    case 0:  return "command (SHTP itself)";
    case 1:  return "executable (reset / on / sleep)";
    case 2:  return "control (sensor hub settings)";
    case 3:  return "input reports (sensor data)";
    case 4:  return "wake input reports";
    case 5:  return "gyro rotation vector";
    default: return "unknown";
    }
}

static void print_packet(const shtp_packet_t *p)
{
    printf("\npacket\n");
    printf("  length       %u bytes (payload %u)\n", p->header.length, p->payload_len);
    printf("  continuation %s\n", p->header.continuation ? "yes" : "no");
    printf("  channel      %u = %s\n", p->header.channel, channel_name(p->header.channel));
    printf("  seq          %u\n", p->header.seq);
    printf("  report id    0x%02X\n", p->report_id);
    printf("  payload      ");
    for (int i = 0; i < p->payload_len; i++) {
        printf("%02X ", p->payload[i]);
        if (i % 16 == 15) printf("\n               ");
    }
    printf("\n");
}

void app_main(void)
{
    // ---- Set up the I2C bus ----
    i2c_master_bus_config_t bus_cfg = {
        .i2c_port          = I2C_NUM_0,
        .sda_io_num        = SDA_PIN,
        .scl_io_num        = SCL_PIN,
        .clk_source        = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    i2c_master_bus_handle_t bus;
    ESP_ERROR_CHECK(i2c_new_master_bus(&bus_cfg, &bus));

    // ---- 1. Who's on the bus? ----
    printf("\nScanning I2C...\n");
    for (uint8_t addr = 0x08; addr < 0x78; addr++) {
        if (i2c_master_probe(bus, addr, 50) == ESP_OK) {
            printf("  found device at 0x%02X\n", addr);
        }
    }

    // ---- 2. Listen to the BNO085 ----
    i2c_device_config_t dev_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address  = BNO_ADDR,
        .scl_speed_hz    = 100000,
    };
    i2c_master_dev_handle_t bno;
    ESP_ERROR_CHECK(i2c_master_bus_add_device(bus, &dev_cfg, &bno));

    printf("\nReading packets from 0x%02X...\n", BNO_ADDR);
    for (int tries = 0; tries < 20; tries++) {
        // Every packet starts with a 4-byte header. Read just that first.
        uint8_t hdr[4];
        if (i2c_master_receive(bno, hdr, 4, 100) != ESP_OK) {
            printf("  read failed\n");
            vTaskDelay(pdMS_TO_TICKS(100));
            continue;
        }

        shtp_header_t h = parse_header(hdr);
        if (h.length <= 4) {          // 0 = nothing waiting right now
            vTaskDelay(pdMS_TO_TICKS(100));
            continue;
        }

        // Now read the whole packet (it starts with the header again).
        uint16_t length = h.length > sizeof(buf) ? sizeof(buf) : h.length;
        if (i2c_master_receive(bno, buf, length, 100) != ESP_OK) {
            printf("  read failed\n");
            continue;
        }

        shtp_packet_t p = {
            .header      = parse_header(buf),   // the copy of the header in front of the payload
            .payload     = &buf[4],
            .payload_len = length - 4,
            .report_id   = buf[4],
        };
        print_packet(&p);
    }
    printf("\nDone.\n");
}
