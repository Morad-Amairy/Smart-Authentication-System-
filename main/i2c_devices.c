// i2c_devices.c - i2c bus, mpu6050 and lcd1602 (with the pcf8574 backpack)
// uses the new esp-idf i2c master driver (idf 5.2 or newer)

#include <stdio.h>
#include "driver/i2c_master.h"
#include "esp_rom_sys.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "i2c_devices.h"

// handles for the bus and the 2 devices on it
i2c_master_bus_handle_t bus = NULL;
i2c_master_dev_handle_t mpu = NULL;
i2c_master_dev_handle_t lcd = NULL;

// ---------------- i2c bus ----------------

esp_err_t i2c_bus_init(void)
{
    i2c_master_bus_config_t cfg = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = I2C_SDA_GPIO,
        .scl_io_num = I2C_SCL_GPIO,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,  // the external 10k pullups do the real work, this is just backup
    };

    esp_err_t err = i2c_new_master_bus(&cfg, &bus);
    if (err == ESP_OK) {
        printf("I2C ready on SDA=GPIO%d SCL=GPIO%d\n", I2C_SDA_GPIO, I2C_SCL_GPIO);
    }
    return err;
}

// tries every address and prints the ones that answer
void i2c_scan(void)
{
    printf("I2C scan on GPIO %d/%d:\n", I2C_SDA_GPIO, I2C_SCL_GPIO);
    int found = 0;

    for (int addr = 0x08; addr < 0x78; addr++) {
        if (i2c_master_probe(bus, addr, 50) == ESP_OK) {
            printf("  -> device found at 0x%02X\n", addr);
            found++;
        }
    }
    printf("I2C scan done: %d device(s)\n", found);
}

// puts a device on the bus so we can talk to it
esp_err_t add_device(int addr, i2c_master_dev_handle_t *handle)
{
    i2c_device_config_t dev = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = addr,
        .scl_speed_hz = I2C_FREQ_HZ,
    };
    return i2c_master_bus_add_device(bus, &dev, handle);
}

// ---------------- mpu6050 ----------------

esp_err_t mpu6050_init(void)
{
    esp_err_t err = add_device(MPU6050_ADDR, &mpu);
    if (err != ESP_OK) {
        return err;
    }

    // the chip starts asleep, writing 0 to register 0x6B (power management) wakes it up
    uint8_t wake[2] = { 0x6B, 0x00 };
    err = i2c_master_transmit(mpu, wake, 2, 100);
    if (err != ESP_OK) {
        printf("MPU-6050 not responding at 0x%02X\n", MPU6050_ADDR);
        return err;
    }
    vTaskDelay(pdMS_TO_TICKS(100));

    // register 0x75 is who_am_i, should say 0x68
    uint8_t reg = 0x75;
    uint8_t who = 0;
    if (i2c_master_transmit_receive(mpu, &reg, 1, &who, 1, 100) == ESP_OK) {
        printf("MPU-6050 awake, WHO_AM_I = 0x%02X\n", who);
    }
    return ESP_OK;
}

// joins a high byte and a low byte into one signed number
int16_t join_bytes(uint8_t high, uint8_t low)
{
    return (int16_t)((high << 8) | low);
}

esp_err_t mpu6050_read(mpu6050_data_t *out)
{
    // start at register 0x3B and read 14 bytes in a row
    // order is: accel x y z (6 bytes), temp (2 bytes), gyro x y z (6 bytes)
    uint8_t reg = 0x3B;
    uint8_t raw[14];

    esp_err_t err = i2c_master_transmit_receive(mpu, &reg, 1, raw, 14, 100);
    if (err != ESP_OK) {
        return err;
    }

    // accel: 16384 = 1 g (default +-2g range)
    out->ax = join_bytes(raw[0], raw[1]) / 16384.0;
    out->ay = join_bytes(raw[2], raw[3]) / 16384.0;
    out->az = join_bytes(raw[4], raw[5]) / 16384.0;

    // temp formula from the datasheet
    out->temp_c = join_bytes(raw[6], raw[7]) / 340.0 + 36.53;

    // gyro: 131 = 1 degree per sec (default +-250 range)
    out->gx = join_bytes(raw[8], raw[9]) / 131.0;
    out->gy = join_bytes(raw[10], raw[11]) / 131.0;
    out->gz = join_bytes(raw[12], raw[13]) / 131.0;

    return ESP_OK;
}

// ---------------- lcd1602 ----------------
// the backpack pins: P0 = rs, P1 = rw, P2 = en, P3 = backlight, P4-P7 = data d4-d7
// the lcd runs in 4 bit mode so every byte gets sent in 2 halves

// sends the top 4 bits of "half" to the lcd
// rs = 0 for a command, rs = 1 for a letter
void lcd_send_half(uint8_t half, int rs)
{
    uint8_t out = (half & 0xF0) | 0x08;  // 0x08 keeps the backlight on
    if (rs) {
        out = out | 0x01;
    }

    // pulse en high then low so the lcd reads it
    uint8_t with_en = out | 0x04;
    i2c_master_transmit(lcd, &with_en, 1, 100);
    esp_rom_delay_us(1);
    i2c_master_transmit(lcd, &out, 1, 100);
    esp_rom_delay_us(50);
}

// sends a full byte, top half first then bottom half
void lcd_send(uint8_t value, int rs)
{
    lcd_send_half(value, rs);
    lcd_send_half(value << 4, rs);
}

esp_err_t lcd_init(void)
{
    // the backpack can be at 0x27 or 0x3F so check both
    int addr;
    if (i2c_master_probe(bus, LCD_ADDR_PRIMARY, 50) == ESP_OK) {
        addr = LCD_ADDR_PRIMARY;
    }
    else if (i2c_master_probe(bus, LCD_ADDR_ALT, 50) == ESP_OK) {
        addr = LCD_ADDR_ALT;
    }
    else {
        printf("LCD not found at 0x27 or 0x3F (check level shifter wiring)\n");
        return ESP_ERR_NOT_FOUND;
    }

    esp_err_t err = add_device(addr, &lcd);
    if (err != ESP_OK) {
        return err;
    }
    printf("LCD1602 found at 0x%02X\n", addr);

    // startup steps from the datasheet to get it into 4 bit mode
    vTaskDelay(pdMS_TO_TICKS(50));
    lcd_send_half(0x30, 0); esp_rom_delay_us(4500);
    lcd_send_half(0x30, 0); esp_rom_delay_us(4500);
    lcd_send_half(0x30, 0); esp_rom_delay_us(150);
    lcd_send_half(0x20, 0);  // now in 4 bit mode

    lcd_send(0x28, 0);  // 4 bit, 2 lines, 5x8 font
    lcd_send(0x0C, 0);  // display on, cursor off
    lcd_send(0x06, 0);  // cursor moves right
    lcd_clear();
    return ESP_OK;
}

void lcd_clear(void)
{
    lcd_send(0x01, 0);
    esp_rom_delay_us(2000);  // clear takes about 1.5 ms
}

// row 0 starts at 0x00, row 1 starts at 0x40
void lcd_set_cursor(uint8_t col, uint8_t row)
{
    if (row == 0) {
        lcd_send(0x80 + col, 0);
    }
    else {
        lcd_send(0xC0 + col, 0);  // 0x80 + 0x40
    }
}

void lcd_print(const char *str)
{
    for (int i = 0; str[i] != '\0'; i++) {
        lcd_send(str[i], 1);
    }
}

// prints a line and fills the rest with spaces so old text gets erased
// (no lcd_clear so it doesnt flicker)
void lcd_print_line(uint8_t row, const char *str)
{
    lcd_set_cursor(0, row);

    int i = 0;
    while (i < 16 && str[i] != '\0') {
        lcd_send(str[i], 1);
        i++;
    }
    while (i < 16) {
        lcd_send(' ', 1);
        i++;
    }
}
