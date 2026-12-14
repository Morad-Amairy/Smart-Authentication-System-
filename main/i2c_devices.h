// i2c_devices.h - i2c bus + mpu6050 + lcd1602
// both are on the same i2c bus:
//   mpu6050 on the 3.3v side (address 0x68)
//   lcd1602 on the 5v side through the 2n7000 level shifter (0x27 or 0x3F)

#pragma once  // makes sure this file only gets included once

#include <stdint.h>
#include "esp_err.h"

// i2c pins (set by the course)
#define I2C_SDA_GPIO      16
#define I2C_SCL_GPIO      17
#define I2C_FREQ_HZ       100000  // 100 khz

// device addresses
#define MPU6050_ADDR      0x68  // ad0 pin to gnd
#define LCD_ADDR_PRIMARY  0x27  // most backpacks
#define LCD_ADDR_ALT      0x3F  // the other kind of backpack

// one reading from the mpu6050, already in real units
typedef struct {
    float ax, ay, az;  // acceleration in g
    float gx, gy, gz;  // rotation in degrees per sec
    float temp_c;      // temperature in c
} mpu6050_data_t;

// bus
esp_err_t i2c_bus_init(void);
void i2c_scan(void);  // prints every device it finds

// mpu6050
esp_err_t mpu6050_init(void);
esp_err_t mpu6050_read(mpu6050_data_t *out);

// lcd
esp_err_t lcd_init(void);
void lcd_clear(void);
void lcd_set_cursor(uint8_t col, uint8_t row);
void lcd_print(const char *str);
void lcd_print_line(uint8_t row, const char *str);  // writes a full line, fills the rest with spaces