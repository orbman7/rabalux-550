// Rabalux 550 remote: 433.92 MHz OOK, Princeton 24 bit, fixed code.
// Code = 16 bit remote address + 8 bit button number (1-21, row by row).
// The lamp ignores the address, so the one of the original remote is always sent.
// Plain C without Flipper dependencies, so it can be tested on a computer.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#define RABALUX_FREQUENCY 433920000UL
#define RABALUX_ADDRESS   0x02B3
#define RABALUX_TE        401 // Length of a short pulse in us

#define RABALUX_COLS         3
#define RABALUX_ROWS         7
#define RABALUX_BUTTON_COUNT (RABALUX_COLS * RABALUX_ROWS)

// Indexes of the buttons, in the order of the original remote
typedef enum {
    RabaluxButtonOn,
    RabaluxButtonMusic,
    RabaluxButtonOff,
    RabaluxButtonDimDown,
    RabaluxButtonModeUp,
    RabaluxButtonDimUp,
    RabaluxButtonSpeedUp,
    RabaluxButtonAuto,
    RabaluxButtonSpeedDown,
    RabaluxButtonPink,
    RabaluxButtonModeDown,
    RabaluxButtonPurple,
    RabaluxButtonRed,
    RabaluxButtonGreen,
    RabaluxButtonDarkBlue,
    RabaluxButtonOrange,
    RabaluxButtonLightGreen,
    RabaluxButtonBlue,
    RabaluxButtonWhite,
    RabaluxButtonYellow,
    RabaluxButtonLightBlue,
} RabaluxButton;

#define RABALUX_MODES             19
#define RABALUX_BRIGHTNESS_LEVELS 5
#define RABALUX_SPEED_LEVELS      6

// Full name of a button, index 0-20
const char* rabalux_button_name(uint8_t index);

// Code of a button, index 0-20
uint32_t rabalux_button_code(uint8_t index);

// One frame is 24 bits + sync, each a high and a low pulse. Returns the pulse length in us.
#define RABALUX_FRAME_STEPS 50
uint32_t rabalux_encode_step(uint32_t code, uint8_t step, bool* level);
