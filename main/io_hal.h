// io_hal.h - 4x4 keypad and rgb led

#pragma once  // makes sure this file only gets included once

#include <stdbool.h>

// keypad pins (rows are outputs, cols are inputs with pullup)
#define KP_ROW1_GPIO  41
#define KP_ROW2_GPIO  40
#define KP_ROW3_GPIO  39
#define KP_ROW4_GPIO  38
#define KP_COL1_GPIO  37
#define KP_COL2_GPIO  36
#define KP_COL3_GPIO  35
#define KP_COL4_GPIO  0

// rgb led pins (each one has its own 220-330 ohm resistor)
// my led is common cathode so high = on (io_hal.c writes the levels straight to the pins)
#define RGB_RED_GPIO    5
#define RGB_GREEN_GPIO  6
#define RGB_BLUE_GPIO   15

// keypad
void keypad_init(void);
char keypad_get_key(void);  // gives the key once per press, or 0 if nothing

// rgb led (1 = on, 0 = off)
void rgb_init(void);
void rgb_set(bool red, bool green, bool blue);
void rgb_blue(void);
void rgb_green(void);
void rgb_red(void);
void rgb_off(void);