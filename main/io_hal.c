// io_hal.c - keypad and rgb led

#include "driver/gpio.h"
#include "esp_rom_sys.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "io_hal.h"

// keypad pins
int rows[4] = { 41, 40, 39, 38 };
int cols[4] = { 37, 36, 35, 0 };

// what key is at each row and column
char keys[4][4] = {
    { '1', '2', '3', 'A' },
    { '4', '5', '6', 'B' },
    { '7', '8', '9', 'C' },
    { '*', '0', '#', 'D' },
};

char last_key = 0;  // the key being held down right now (0 = nothing)

// ---------------- keypad ----------------

void keypad_init(void)
{
    for (int i = 0; i < 4; i++) {
        // rows are outputs, start high
        gpio_reset_pin(rows[i]);
        gpio_set_direction(rows[i], GPIO_MODE_OUTPUT);
        gpio_set_level(rows[i], 1);

        // cols are inputs with pullup so they read high until a key is pressed
        gpio_reset_pin(cols[i]);
        gpio_set_direction(cols[i], GPIO_MODE_INPUT);
        gpio_set_pull_mode(cols[i], GPIO_PULLUP_ONLY);
    }
}

// puts one row low at a time and checks if any column goes low
// if a column is low, the key at that row and column is pressed
// returns 0 if nothing is pressed
char keypad_scan(void)
{
    for (int r = 0; r < 4; r++) {
        gpio_set_level(rows[r], 0);
        esp_rom_delay_us(10);  // give the pin a moment to settle

        for (int c = 0; c < 4; c++) {
            if (gpio_get_level(cols[c]) == 0) {
                gpio_set_level(rows[r], 1);
                return keys[r][c];
            }
        }

        gpio_set_level(rows[r], 1);
    }
    return 0;
}

// gives back a key only once per press
char keypad_get_key(void)
{
    char key = keypad_scan();

    // nothing pressed
    if (key == 0) {
        last_key = 0;
        return 0;
    }

    // still holding the same key, dont send it again
    if (key == last_key) {
        return 0;
    }

    // new key, wait 20 ms and check again to make sure its a real press (debounce)
    vTaskDelay(pdMS_TO_TICKS(20));
    if (keypad_scan() == key) {
        last_key = key;
        return key;
    }
    return 0;
}

// ---------------- rgb led ----------------
// my led is common cathode (common pin to GND)
// pin high = color on, pin low = color off
// rgb_set takes 1 = on and 0 = off and writes it straight to the pins

void rgb_init(void)
{
    gpio_reset_pin(RGB_RED_GPIO);
    gpio_reset_pin(RGB_GREEN_GPIO);
    gpio_reset_pin(RGB_BLUE_GPIO);
    gpio_set_direction(RGB_RED_GPIO, GPIO_MODE_OUTPUT);
    gpio_set_direction(RGB_GREEN_GPIO, GPIO_MODE_OUTPUT);
    gpio_set_direction(RGB_BLUE_GPIO, GPIO_MODE_OUTPUT);
    rgb_off();
}

void rgb_set(bool red, bool green, bool blue)
{
    gpio_set_level(RGB_RED_GPIO, red);
    gpio_set_level(RGB_GREEN_GPIO, green);
    gpio_set_level(RGB_BLUE_GPIO, blue);
}

void rgb_red(void)   { rgb_set(1, 0, 0); }
void rgb_green(void) { rgb_set(0, 1, 0); }
void rgb_blue(void)  { rgb_set(0, 0, 1); }
void rgb_off(void)   { rgb_set(0, 0, 0); }