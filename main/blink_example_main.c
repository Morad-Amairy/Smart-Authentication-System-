// main.c - smart authentication system
// blue = waiting for pin
// green = access granted (5 sec) then shows mpu6050 data
// red = access denied (2 sec)
// * clears what you typed

#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "i2c_devices.h"
#include "io_hal.h"

// the right code, change it if you want
const char correct_pin[] = "1234";

char pin[5];        // 4 digits + the end of string
int pin_count = 0;  // how many digits typed so far

// so i dont have to write pdMS_TO_TICKS every time
void wait_ms(int ms)
{
    vTaskDelay(pdMS_TO_TICKS(ms));
}

// blue led and the enter code message
void show_idle(void)
{
    rgb_blue();
    lcd_print_line(0, "Enter Key Code:");
    lcd_print_line(1, "");
}

// one * on the lcd for every digit typed
void show_stars(void)
{
    char stars[5];
    for (int i = 0; i < pin_count; i++) {
        stars[i] = '*';
    }
    stars[pin_count] = '\0';
    lcd_print_line(1, stars);
}

// shows accel, then gyro, then temp
// each one stays 3 sec and updates every 1 sec
void show_sensors(void)
{
    char line0[32];
    char line1[32];
    mpu6050_data_t d;

    // screen 0 = accel, 1 = gyro, 2 = temp
    for (int screen = 0; screen < 3; screen++) {
        for (int i = 0; i < 3; i++) {

            if (mpu6050_read(&d) != ESP_OK) {
                lcd_print_line(0, "MPU-6050 error");
                lcd_print_line(1, "Check wiring");
                printf("MPU-6050 read failed\n");
            }
            else {
                if (screen == 0) {
                    sprintf(line0, "AX%+.2f AY%+.2f", d.ax, d.ay);
                    sprintf(line1, "AZ%+.2f g", d.az);
                }
                else if (screen == 1) {
                    sprintf(line0, "GX%+.1f GY%+.1f", d.gx, d.gy);
                    sprintf(line1, "GZ%+.1f dps", d.gz);
                }
                else {
                    sprintf(line0, "Temperature:");
                    sprintf(line1, "%.2f \xDF" "C", d.temp_c);  // \xDF is the degree sign on the lcd
                }
                lcd_print_line(0, line0);
                lcd_print_line(1, line1);

                printf("Accel X=%.2f Y=%.2f Z=%.2f g | Gyro X=%.2f Y=%.2f Z=%.2f dps | Temp=%.2f C\n",
                       d.ax, d.ay, d.az, d.gx, d.gy, d.gz, d.temp_c);
            }

            wait_ms(1000);
        }
    }
}

void access_granted(void)
{
    printf("Access Granted\n");
    rgb_green();
    lcd_print_line(0, "Access Granted!");
    lcd_print_line(1, "");
    wait_ms(5000);
    rgb_off();  // green goes off after 5 sec

    show_sensors();
}

void access_denied(void)
{
    printf("Access Denied\n");
    rgb_red();
    lcd_print_line(0, "Access Denied!");
    lcd_print_line(1, "");
    wait_ms(2000);
}

void clear_entry(void)
{
    printf("PIN entry cleared.\n");
    pin_count = 0;
    lcd_print_line(0, "Cleared!");
    lcd_print_line(1, "");
    wait_ms(1000);
    show_idle();
}

void app_main(void)
{
    // setup
    rgb_init();
    keypad_init();
    rgb_blue();

    ESP_ERROR_CHECK(i2c_bus_init());
    i2c_scan();  // should find 0x68 (mpu) and 0x27 or 0x3F (lcd)

    if (lcd_init() != ESP_OK) {
        printf("WARNING: LCD init failed\n");
    }
    if (mpu6050_init() != ESP_OK) {
        printf("WARNING: MPU-6050 init failed\n");
    }

    show_idle();
    printf("Smart Authentication System ready. Enter 4-digit PIN.\n");

    int loops = 0;  // counts loops for the "system running" message

    while (1) {
        char key = keypad_get_key();

        if (key == '*') {
            clear_entry();
        }
        else if (key >= '0' && key <= '9') {
            // save the digit
            pin[pin_count] = key;
            pin_count++;
            pin[pin_count] = '\0';

            printf("Key pressed (%d/4)\n", pin_count);  // dont print the digit for security
            show_stars();

            // got all 4 digits so check it
            if (pin_count == 4) {
                if (strcmp(pin, correct_pin) == 0) {
                    access_granted();
                }
                else {
                    access_denied();
                }
                pin_count = 0;  // start over
                show_idle();
            }
        }
        // A B C D and # dont do anything

        // loop is 20 ms so 100 loops = 2 sec
        loops++;
        if (loops >= 100) {
            printf("System running...\n");
            loops = 0;
        }

        wait_ms(20);
    }
}